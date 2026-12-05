"""Automat kalendarza: sklada kalendarz.json z listy terminow (pipeline/kalendarz_terminy.yaml), iCal i wartosci zrodel.

Wywoluje go `python -m pipeline` po zlozeniu dane.json (pipeline/__main__.py); plik trafia obok dane.json.
Blad jednego zrodla nigdy nie psuje pliku: pozycja dostaje B/D (brak POP albo WYN), a w raporcie jest uwaga
"kalendarz: ...". Bez FRED_API_KEY pozycje z FRED maja B/D i jedno ostrzezenie (to nie awaria). Uszkodzony albo
brakujacy YAML zostawia poprzedni plik (z gałęzi dane) i daje ostrzezenie.

Pole `wartosc` pozycji YAML: "zrodlo:seria:tryb:format[:param]".
  zrodlo  fred (seria = id FRED), eurostat (hicp, pkb, bezrobocie), ons (cpi, pkb), gus (id zmiennej BDL, tylko roczne),
          stopy (tylko tryb bank; seria = kod kraju z plan_zrodel.KRAJE: stopa z tego samego mechanizmu, ktory zasila
          `stopy` w dane.json, czyli stan["ostatnie"]["stopa_KOD"])
  tryb    poziom (WYN = wartosc okresu, POP = poprzedniego), roznica, mm (zmiana % m/m), rr (zmiana % r/r),
          rewizja (POP = wartosc tego samego okresu przed publikacja, WYN po niej: PKB US i EZ),
          bank (decyzja banku centralnego, tylko zrodlo stopy; POP = stopa sprzed decyzji zamrozona w stan.json,
          WYN = stopa z mechanizmu stop, gdy jej data odczytu dochodzi do dnia decyzji, patrz `oblicz_bank`)
  format  K (+100K), pct (+0.3%), pctb (3.0%, bez znaku), st (3.50)
  param   okres M (domyslnie: miesiac przed miesiacem zdarzenia) albo Q (kwartal przed kwartalem zdarzenia);
          dla trybu bank liczba dni od decyzji do wejscia nowej stopy w zycie (Fed 1, EBC 6, reszta 0): do tego dnia
          stopa rowna POP nie dowodzi braku zmiany, wiec WYN czeka (zmieniona stopa pojawia sie od razu)
WYN pojawia sie dopiero po terminie publikacji i po tym, jak zrodlo ma wartosc dla okresu (rewizja: po aktualizacji
zrodla). POP jest zamrazany w pamieci automatu przed publikacja ("ostatnia opublikowana wartosc"), bo po niej zrodla
podaja juz skorygowane dane. Pole `termin` ("bea:fragment opisu") bierze date i godzine z iCal.
"""
import json
import re
from collections import namedtuple
from datetime import date, datetime, timedelta, timezone
from functools import lru_cache
from pathlib import Path

from . import kalendarz as kal
from . import kalendarz_zrodla as zr
from .pobieracz import Zrodlo
from .serie import wartosc_przed
from .siec import BladZrodla

KATALOG = Path(__file__).resolve().parent
PLIK_YAML = KATALOG / "kalendarz_terminy.yaml"
BUDZET_B = 8000  # docs/03_dane.md: plik kalendarza ponizej 8 KB
OKNO_WSTECZ_DNI = 31
OKNO_NAPRZOD_DNI = 62
ZAMROZONE_DNI = 60
PRZYPOMNIENIE_DNI = 30
ODSWIEZ_PO_TERMINIE_H = 12  # w tym czasie po terminie publikacji zrodla sa pobierane od nowa przy kazdym przebiegu
TOLERANCJA_AKTUALIZACJI = timedelta(minutes=5)
MAX_ZNAKOW = 7  # kCalValueMax w core/calendar_data.h

Spec = namedtuple("Spec", "zrodlo seria tryb format param")
TRYBY = ("poziom", "roznica", "mm", "rr", "rewizja", "bank")
FORMATY = ("K", "pct", "pctb", "st")
# Kontrola wsteczna decyzji bankow: seria FRED dla kraju (tylko ostrzezenie w raporcie, nie zmienia WYN).
KONTROLA_FRED = {"US": "DFEDTARU", "DE": "ECBDFR"}
OSTRZEZ_PO_H = 24  # tyle godzin po decyzji bez WYN daje ostrzezenie w raporcie
OSTRZEZ_DO_DNI = 14
TOLERANCJA_STOPY = 0.005
# Komunikat banku (pipeline/zrodla/komunikaty.py): stopa z niego musi mieszcic sie w tylu pp od biezacej (POP), inaczej odrzucona.
ZAKRES_KOMUNIKATU_PP = 1.0
KOMUNIKAT_INNY_DZIEN_PO_H = 1  # tyle godzin po terminie komunikat z innego dnia daje ostrzezenie (wczesniej: jeszcze nie wyszedl)
CZAS = zr.CZAS
BRAK_WYN_PO_MIN = 30  # tyle minut po decyzji bez WYN daje ostrzezenie "BRAK WYN" w przebiegu


def parsuj_spec(tekst):
    czesci = str(tekst).split(":")
    if len(czesci) not in (4, 5):
        raise ValueError("oczekiwano zrodlo:seria:tryb:format[:param]")
    zrodlo, seria, tryb, fmt = czesci[:4]
    param = czesci[4] if len(czesci) == 5 else None
    if zrodlo not in ("fred", "eurostat", "ons", "gus", "stopy") or tryb not in TRYBY or fmt not in FORMATY:
        raise ValueError(f"nieznane zrodlo, tryb albo format w {tekst!r}")
    if (tryb == "bank") != (zrodlo == "stopy"):
        raise ValueError("tryb bank dziala tylko ze zrodlem stopy (i odwrotnie)")
    if tryb == "bank":
        from .plan_zrodel import KRAJE
        if seria not in KRAJE:
            raise ValueError(f"nieznany kraj {seria!r} w stopach")
        param = int(param) if param else 0
    elif param not in (None, "M", "Q"):
        raise ValueError("param to M albo Q")
    return Spec(zrodlo, seria, tryb, fmt, param if tryb == "bank" else (param or "M"))


def czestotliwosc(spec):
    return "D" if spec.tryb == "bank" else spec.param


# ---------- okresy i obliczenia ----------

def przesun(klucz, n):
    """Klucz okresu przesuniety o n okresow (ujemne: wstecz). Miesiac RRRR-MM albo kwartal RRRR-Qn."""
    if "Q" in klucz:
        rok, kw = int(klucz[:4]), int(klucz[6])
        i = rok * 4 + kw - 1 + n
        return f"{i // 4}-Q{i % 4 + 1}"
    rok, mies = int(klucz[:4]), int(klucz[5:7])
    i = rok * 12 + mies - 1 + n
    return f"{i // 12}-{i % 12 + 1:02d}"


def okres_docelowy(dzien, param):
    """Okres, ktorego dotyczy publikacja w dniu `dzien`: miesiac albo kwartal przed biezacym."""
    if param == "Q":
        return przesun(zr.klucz_okresu(dzien, "Q"), -1)
    return przesun(zr.klucz_okresu(dzien, "M"), -1)


def _proc(a, b):
    if a is None or b is None or b == 0:
        return None
    return (a / b - 1) * 100


def _roznica(a, b):
    return None if a is None or b is None else a - b


def wartosci_surowe(spec, punkty, okres, dzien):
    """(pop, wyn) jako liczby albo None (tryby poza bank; bank liczy `oblicz_bank`)."""
    def v(n):
        return punkty.get(przesun(okres, n))

    skok = 12 if spec.param != "Q" else 4
    if spec.tryb == "poziom":
        return v(-1), v(0)
    if spec.tryb == "roznica":
        return _roznica(v(-1), v(-2)), _roznica(v(0), v(-1))
    if spec.tryb == "mm":
        return _proc(v(-1), v(-2)), _proc(v(0), v(-1))
    if spec.tryb == "rr":
        return _proc(v(-1), v(-1 - skok)), _proc(v(0), v(-skok))
    if spec.tryb == "rewizja":
        return v(0), v(0)  # POP przed publikacja i WYN po niej to ta sama komorka; rozdziela je zamrozenie
    raise ValueError("tryb bank liczy oblicz_bank")


def formatuj(x, fmt):
    """Tekst wartosci do 7 znakow albo None (B/D)."""
    if x is None:
        return None
    if fmt == "K":
        tekst = f"{round(x):+d}K"
    elif fmt == "pct":
        tekst = f"{round(x, 1):+.1f}%"
    elif fmt == "pctb":
        tekst = f"{round(x, 1):.1f}%"
    else:
        tekst = f"{round(x, 2):.2f}"
    tekst = tekst.replace("-0.0%", "0.0%").replace("+0.0%", "0.0%") if fmt == "pct" else tekst
    return tekst if len(tekst) <= MAX_ZNAKOW else None


def _czas(tekst):
    return datetime.strptime(tekst, CZAS).replace(tzinfo=timezone.utc) if tekst else None


# ---------- zrodla ----------

def zrodlo_wartosci(spec, teraz):
    """Zrodlo (Zrodlo z pipeline/pobieracz.py) szeregu dla specyfikacji. Nazwa jest wspolna dla pozycji o tym samym szeregu."""
    cz = czestotliwosc(spec)
    z_akt = spec.tryb == "rewizja"
    dni = 70 if cz == "D" else (900 if cz == "M" else 1500)
    nazwa = f"kal_{spec.zrodlo}_{spec.seria}_{cz}" + ("_akt" if z_akt else "")
    if spec.zrodlo == "fred":
        return Zrodlo(nazwa, "FRED", lambda siec, dzis: zr.fred_serie(siec, spec.seria, cz, dzis - timedelta(days=dni), z_akt), co_ile_h=3)
    if spec.zrodlo == "eurostat":
        return Zrodlo(nazwa, "EUROSTAT", lambda siec, dzis: zr.eurostat_serie(siec, spec.seria, cz, dzis - timedelta(days=dni)), co_ile_h=3)
    if spec.zrodlo == "ons":
        return Zrodlo(nazwa, "ONS", lambda siec, dzis: zr.ons_serie(siec, spec.seria), co_ile_h=3)
    return Zrodlo(nazwa, "GUS", lambda siec, dzis: zr.gus_serie(siec, spec.seria, dzis - timedelta(days=dni)), co_ile_h=3)


def _opublikowane(spec, seria, okres, utc, dzien, teraz):
    """Czy wartosc okresu jest juz opublikowana: po terminie i zrodlo ma ten okres (rewizja: zrodlo zaktualizowane po terminie)."""
    if utc is not None and teraz < utc:
        return False
    if utc is None and teraz.date() < dzien:
        return False
    if spec.tryb == "rewizja":
        akt = _czas(seria.get("aktualizacje", {}).get(okres) or seria.get("aktualizacja"))
        return utc is not None and akt is not None and akt >= utc - TOLERANCJA_AKTUALIZACJI
    return True


def oblicz_pozycje(spec, seria, p, utc, dzien, teraz, zamrozone):
    """{"pop": tekst, "wyn": tekst} (klucze tylko dla znanych wartosci). `zamrozone` to stan["kalendarz"]["pop"] (zmieniany)."""
    punkty = seria["punkty"]
    okres = okres_docelowy(dzien, spec.param)
    pop, wyn = wartosci_surowe(spec, punkty, okres, dzien)
    publ = _opublikowane(spec, seria, okres, utc, dzien, teraz)
    if spec.tryb == "rewizja":
        wyn = wyn if publ else None
    else:
        publ = publ and (okres in punkty)
        wyn = wyn if publ else None
    # POP: przed publikacja liczymy i zamrazamy, po niej bierzemy zamrozony (zrodla podaja juz skorygowane dane).
    wpis = zamrozone.get(p["id"])
    if not publ:
        if pop is not None:
            zamrozone[p["id"]] = {"okres": okres, "pop": pop, "utc": utc.strftime(CZAS) if utc else None}
    else:
        if wpis and wpis.get("okres") == okres:
            pop = wpis["pop"]
        elif spec.tryb == "rewizja":
            pop = None  # nie widzielismy odczytu sprzed publikacji
    wynik = {}
    if formatuj(pop, spec.format):
        wynik["pop"] = formatuj(pop, spec.format)
    if publ and formatuj(wyn, spec.format):
        wynik["wyn"] = formatuj(wyn, spec.format)
    return wynik


def oblicz_bank(spec, p, utc, dzien, teraz, stan, zamrozone):
    """Decyzja banku centralnego: {"pop", "wyn"} (klucze tylko dla znanych wartosci) ze stop tablicy.

    Zrodlo to `stan["ostatnie"]["stopa_KOD"]`, czyli dokladnie wartosc, ktora tablica pokazuje w `stopy` (ten sam lancuch
    zrodel, brany od nowa po terminie decyzji, patrz zrodla_stop_w_oknie). POP: stopa sprzed decyzji, zamrazana przy kazdym
    przebiegu przed terminem (po decyzji zostaje zamrozona; bez niej ostatni zapis historii sprzed dnia decyzji).
    WYN tylko po terminie i tylko gdy data odczytu stopy dochodzi do dnia decyzji (inaczej to jeszcze stan sprzed decyzji:
    brak WYN, nigdy stara wartosc). Gdy stopa rowna sie POP, zmiany nie wykluczymy do dnia wejscia w zycie (`param` dni
    po decyzji, np. Fed 1, EBC 6): zrodlo moglo jeszcze nie odnotowac zmiany, wiec WYN czeka na odczyt z tego dnia."""
    klucz = "stopa_" + spec.seria
    wpis = stan.dane["ostatnie"].get(klucz)
    termin = utc if utc is not None else datetime(dzien.year, dzien.month, dzien.day, tzinfo=timezone.utc)
    przed = teraz < utc if utc is not None else teraz.date() < dzien
    wynik = {}
    if przed:
        if wpis is not None:
            zamrozone[p["id"]] = {"okres": "bank", "pop": wpis["wartosc"], "utc": termin.strftime(CZAS)}
            if formatuj(wpis["wartosc"], spec.format):
                wynik["pop"] = formatuj(wpis["wartosc"], spec.format)
        return wynik
    zapis = zamrozone.get(p["id"])
    if zapis and zapis.get("okres") == "bank":
        pop = zapis["pop"]
    else:
        pop = wartosc_przed(stan.dane["historia"].get(klucz, []), dzien - timedelta(days=1))
    if pop is not None and formatuj(pop, spec.format):
        wynik["pop"] = formatuj(pop, spec.format)
    if wpis is not None and wpis["data"] >= dzien:
        zmieniona = pop is not None and abs(wpis["wartosc"] - pop) > TOLERANCJA_STOPY
        if zmieniona or wpis["data"] >= dzien + timedelta(days=spec.param):
            if formatuj(wpis["wartosc"], spec.format):
                wynik["wyn"] = formatuj(wpis["wartosc"], spec.format)
    return wynik


def odniesienie_stopy(spec, p, dzien, stan, zamrozone):
    """Biezaca stopa sprzed decyzji (do sprawdzenia komunikatu): POP zamrozony, bez niego ostatni zapis historii sprzed dnia
    decyzji, bez niego odczyt stop starszy niz dzien decyzji. None, gdy stopy nie znamy."""
    zapis = zamrozone.get(p["id"])
    if zapis and zapis.get("okres") == "bank" and zapis.get("pop") is not None:
        return zapis["pop"]
    klucz = "stopa_" + spec.seria
    pop = wartosc_przed(stan.dane["historia"].get(klucz, []), dzien - timedelta(days=1))
    if pop is not None:
        return pop
    wpis = stan.dane["ostatnie"].get(klucz)
    return wpis["wartosc"] if wpis is not None and wpis["data"] < dzien else None


def sprawdz_komunikat(odczyt, dzien_decyzji, odniesienie):
    """(stopa, powod): stopa z komunikatu, gdy ma date dnia decyzji i miesci sie w +-1 pp od biezacej; inaczej (None, powod)
    z powodem "inny dzien", "brak stopy odniesienia" albo "stopa poza zakresem" (bez liczb)."""
    if odczyt.get("data") != dzien_decyzji.isoformat():
        return None, "inny dzien"
    if odniesienie is None:
        return None, "brak stopy odniesienia"
    if abs(odczyt["stopa"] - odniesienie) > ZAKRES_KOMUNIKATU_PP + 1e-9:
        return None, "stopa poza zakresem"
    return float(odczyt["stopa"]), None


def zastosuj_komunikat(spec, p, utc, dzien, teraz, w, stan, zamrozone, pobierz, uwagi):
    """Komunikat prasowy banku (Fed, EBC, BoE) jako zrodlo WYN w minucie decyzji; `w` to wynik `oblicz_bank`.
    Zrodlo jest brane od nowa przy kazdym przebiegu od terminu do ODSWIEZ_PO_TERMINIE_H, dopoki komunikat nie zostanie
    przyjety (przyjety WYN jest zapamietany w stan["kalendarz"]["komunikat"]). Brak zrodla, brak dopasowania, zly dzien albo
    stopa poza +-1 pp: bez zmian (WYN ze stop jak dotad), przy odrzuceniu ostrzezenie bez liczb."""
    from .plan_zrodel import KOMUNIKATY
    zrodlo = KOMUNIKATY.get(spec.seria)
    if zrodlo is None or utc is None or teraz < utc:
        return w
    kom = stan.dane.setdefault("kalendarz", {}).setdefault("komunikat", {})
    przyjeta = kom.get(p["id"], {}).get("stopa")
    if przyjeta is None:
        if teraz >= utc + timedelta(hours=ODSWIEZ_PO_TERMINIE_H):
            return w
        odczyt = pobierz(zrodlo, True)
        zapisz_probe(stan, p, utc, teraz, getattr(pobierz, "opis", lambda nazwa: None)(zrodlo.nazwa), odczyt)
        if odczyt is None:
            return w
        przyjeta, powod = sprawdz_komunikat(odczyt, date.fromisoformat(str(p["data"])),
                                            odniesienie_stopy(spec, p, dzien, stan, zamrozone))
        if przyjeta is None:
            if powod != "inny dzien" or teraz >= utc + timedelta(hours=KOMUNIKAT_INNY_DZIEN_PO_H):
                uwagi.append(f"kalendarz: {p['id']}: komunikat banku odrzucony ({powod}), zostaje mechanizm stop")
            return w
        kom[p["id"]] = {"stopa": przyjeta, "utc": utc.strftime(CZAS)}
    ze_stop = w.get("wyn")
    if ze_stop is not None and abs(float(ze_stop) - przyjeta) > TOLERANCJA_STOPY:
        uwagi.append(f"kalendarz: {p['id']}: stopa ze stop rozni sie od komunikatu banku, sprawdz zrodlo stop")
    tekst = formatuj(przyjeta, spec.format)
    return dict(w, wyn=tekst) if tekst else w


# ---------- dziennik decyzji bankow (stan["kalendarz"]["dziennik"], docs/16_zywe_sprawdziany_decyzji.md) ----------

def _wpis_dziennika(stan, p, utc):
    """Wpis dziennika decyzji (tylko minuty i liczniki odpowiedzi zrodla, bez wartosci stop; stan.json bywa publiczny)."""
    dz = stan.dane.setdefault("kalendarz", {}).setdefault("dziennik", {})
    return dz.setdefault(p["id"], {"decyzja": utc.strftime(CZAS), "proby": {"ok": 0, "blokada": 0, "blad": 0}})


def klasa_pobrania(opis):
    """Wynik pobrania zrodla komunikatu wg opisu z Pobieracza (`pob.dziennik`): "ok" (serwer odpowiedzial, 200), "blokada"
    (403, 429, timeout albo wstrzymanie po nich), "blad" (inny blad sieci lub HTTP) albo None (bez proby: z pamieci, brak opisu)."""
    if not opis or opis.startswith("z pamięci"):
        return None
    if opis == "pobrane":
        return "ok"
    tekst = re.sub(r"^BŁĄD(, użyta odpowiedź sprzed [\d.]+ h)?: ", "", opis)
    if re.match(r"HTTP (403|429)\b|\w*Timeout\b|wstrzymane do|pominięty", tekst):
        return "blokada"
    if re.match(r"HTTP \d+|\w*(Error|Exception)\b", tekst):
        return "blad"
    return "ok"  # serwer odpowiedzial, ale uklad odpowiedzi nie pasuje (to nie blokada)


def zapisz_probe(stan, p, utc, teraz, opis, odczyt):
    """Dziennik: wynik jednej proby pobrania komunikatu i chwila, gdy komunikat z dnia decyzji pierwszy raz byl widoczny w kanale
    (pierwszy przebieg, ktory go zobaczyl, wiec gorna granica z rozdzielczoscia okna)."""
    wpis = _wpis_dziennika(stan, p, utc)
    klasa = klasa_pobrania(opis)
    if klasa:
        wpis["proby"][klasa] += 1
    if odczyt is not None and "rss" not in wpis and odczyt.get("data") == str(p["data"]):
        wpis["rss"] = teraz.strftime(CZAS)


def zapisz_wyn(stan, p, utc, teraz, w, uwagi):
    """Dziennik: chwila przyjecia WYN (przebieg, ktory go wpisal) i jego zrodlo (komunikat albo stopy). Bez WYN dluzej niz
    BRAK_WYN_PO_MIN minut po decyzji (do konca okna odswiezania) dodaje uwage "BRAK WYN po 30 min" (ostrzezenie przebiegu)."""
    if utc is None or teraz < utc:
        return
    wpis = _wpis_dziennika(stan, p, utc)
    if "wyn" in w:
        if "wyn" not in wpis:
            wpis["wyn"] = teraz.strftime(CZAS)
            wpis["wyn_zrodlo"] = "komunikat" if p["id"] in stan.dane["kalendarz"].get("komunikat", {}) else "stopy"
    elif timedelta(minutes=BRAK_WYN_PO_MIN) < teraz - utc < timedelta(hours=ODSWIEZ_PO_TERMINIE_H):
        uwagi.append(f"kalendarz: BRAK WYN po {BRAK_WYN_PO_MIN} min: {p['id']}: {_opis_wpisu(wpis, utc)}")


def werdykt_zrodla(proby):
    if proby.get("blokada"):
        return "BLOKADA"
    if proby.get("ok"):
        return "OK"
    return "BLAD" if proby.get("blad") else "bez prob"


def _minuty(chwila, utc):
    return int((_czas(chwila) - utc).total_seconds() // 60)


def _opis_wpisu(wpis, utc):
    def punkt(klucz, nazwa):
        if klucz not in wpis:
            return f"{nazwa} brak"
        return f"{nazwa} {_czas(wpis[klucz]):%H:%M}Z (+{_minuty(wpis[klucz], utc)} min)"
    return f"decyzja {utc:%H:%M}Z, {punkt('rss', 'RSS')}, {punkt('wyn', 'WYN')}, zrodlo {werdykt_zrodla(wpis['proby'])}"


def linie_decyzji(stan_dane, teraz):
    """Linie "DECYZJA id: ..." dla decyzji, ktorych WYN przyjal ten przebieg (po jednej na decyzje, bez liczb stop)."""
    wynik = []
    for id_, wpis in sorted(stan_dane.get("kalendarz", {}).get("dziennik", {}).items()):
        if wpis.get("wyn") == teraz.strftime(CZAS):
            wynik.append(f"DECYZJA {id_}: {_opis_wpisu(wpis, _czas(wpis['decyzja']))}")
    return wynik


def zrodla_stop_w_oknie(teraz, plik_yaml=PLIK_YAML):
    """Nazwy zrodel stop dla decyzji bankow, ktorych termin minal nie dawniej niz ODSWIEZ_PO_TERMINIE_H godzin temu:
    pipeline/__main__.py bierze je od nowa (nie z pamieci), zanim zlozy `stopy` w dane.json. Blad listy daje pusta liste."""
    try:
        from .plan_zrodel import lancuch_stopy
        dane = kal.czytaj_yaml(Path(plik_yaml).read_text(encoding="utf-8"))
        nazwy = []
        for p in dane.get("zdarzenia", []):
            if not p.get("wartosc"):
                continue
            spec = parsuj_spec(p["wartosc"])
            utc = kal.czas_utc_pozycji(p)
            if spec.tryb == "bank" and utc is not None and utc <= teraz < utc + timedelta(hours=ODSWIEZ_PO_TERMINIE_H):
                nazwy += [o.zrodlo.nazwa for o in lancuch_stopy(spec.seria) if o.zrodlo.nazwa not in nazwy]
        return nazwy
    except Exception:
        return []


def kontrola_fred(pob, spec, p, dzien, wyn, uwagi):
    """Kontrola wsteczna WYN banku: gdy FRED ma juz odczyt z dnia wejscia nowej stopy w zycie i rozni sie od WYN ze stop,
    ostrzezenie w raporcie (bez liczb, raport bywa publiczny). WYN sie nie zmienia. Bez klucza albo serii: bez kontroli."""
    seria_id = KONTROLA_FRED.get(spec.seria)
    if not seria_id or wyn is None or not zr.klucz_fred():
        return
    fred_spec = Spec("fred", seria_id, "bank", spec.format, spec.param)
    try:
        punkty = pob.wez(zrodlo_wartosci(fred_spec, pob.teraz))["punkty"]
    except BladZrodla:
        return
    od = (dzien + timedelta(days=spec.param)).isoformat()
    daty = [k for k in punkty if k >= od]
    if daty and abs(punkty[max(daty)] - float(wyn)) > TOLERANCJA_STOPY:
        uwagi.append(f"kalendarz: {p['id']}: FRED {seria_id} (odczyt {max(daty)}) rozni sie od WYN ze stop, sprawdz zrodlo stop")


# ---------- iCal ----------

def _nadpisz_termin(p, zdarzenia, teraz, uwagi):
    """Date i godzine pozycji z iCal (pole `termin` "zrodlo:fragment opisu"): najblizsze zdarzenie do +-10 dni od daty YAML."""
    from zoneinfo import ZoneInfo
    _, _, fragment = p["termin"].partition(":")
    if p.get("data") is None:
        return p
    yaml_utc = kal.czas_utc_pozycji(p)
    cel = date.fromisoformat(str(p["data"]))
    kandydaci = []
    for z in zdarzenia:
        if z["utc"] is None or fragment.lower() not in z["opis"].lower():
            continue
        d = datetime.strptime(z["utc"], CZAS).replace(tzinfo=timezone.utc).astimezone(ZoneInfo(p["strefa"]))
        if abs((d.date() - cel).days) <= 10:
            kandydaci.append((abs((d.date() - cel).days), d))
    if not kandydaci:
        uwagi.append(f"kalendarz: {p['id']}: w iCal brak terminu {fragment!r} blisko {cel}, zostaje data z YAML")
        return p
    d = min(kandydaci, key=lambda x: x[0])[1]
    nowy = dict(p, data=d.date().isoformat(), godzina=d.strftime("%H:%M"), godzina_status="potwierdzona")
    if yaml_utc is None or kal.czas_utc_pozycji(nowy) != yaml_utc:
        uwagi.append(f"kalendarz: {p['id']}: iCal podaje {d:%d.%m.%Y %H:%M} ({p['strefa']}), YAML mial {p['data']} {p['godzina']}; "
                     "uzyty termin z iCal, popraw YAML")
    return nowy


# ---------- skladanie ----------

def czytaj_terminy(tekst):
    return kal.czytaj_yaml(tekst)


@lru_cache(maxsize=4)
def _terminy_z_pliku(sciezka, mtime):
    return kal.czytaj_yaml(Path(sciezka).read_text(encoding="utf-8"))


def terminy_publikacji(sciezka=PLIK_YAML):
    """[(id, chwila UTC, zrodlo)] pozycji z polem `wartosc` i godzina (do okien odswiezania, pipeline/okna_otwarcia.py).
    Brak albo uszkodzony plik daje pusta liste (okna nie moga psuc reszty)."""
    try:
        sciezka = Path(sciezka)
        dane = _terminy_z_pliku(str(sciezka), sciezka.stat().st_mtime)
        wynik = []
        for p in dane.get("zdarzenia", []):
            if p.get("wartosc") and kal.czas_utc_pozycji(p) is not None:
                wynik.append((p["id"], kal.czas_utc_pozycji(p), parsuj_spec(p["wartosc"]).zrodlo))
        return wynik
    except Exception:
        return []


def serie_fred(plik_yaml=PLIK_YAML):
    """Identyfikatory serii FRED z listy terminow (pole `wartosc` i kontrola decyzji bankow), bez powtorzen."""
    dane = kal.czytaj_yaml(Path(plik_yaml).read_text(encoding="utf-8"))
    wynik = []
    for p in dane.get("zdarzenia", []):
        if p.get("wartosc"):
            spec = parsuj_spec(p["wartosc"])
            seria = KONTROLA_FRED.get(spec.seria) if spec.zrodlo == "stopy" else (spec.seria if spec.zrodlo == "fred" else None)
            if seria and seria not in wynik:
                wynik.append(seria)
    return wynik


def _powod(e):
    """Krotki powod bledu bez adresu i bez klucza: tekst do pierwszego dwukropka (np. "HTTP 400")."""
    tekst = str(e).split(":")[0].strip() if isinstance(e, BladZrodla) else type(e).__name__
    klucz = zr.klucz_fred()
    if klucz:
        tekst = tekst.replace(klucz, "X")
    return tekst[:60] or "blad"


def sprawdz_fred(siec, plik_yaml=PLIK_YAML):
    """Tryb diagnostyczny (`python -m pipeline --sprawdz-fred`): dla kazdej serii FRED z listy terminow jedna linia
    "SERIA: <id>, ostatnia data: <RRRR-MM-DD>, OK" albo "SERIA: <id>, BLAD: <powod>". Bez wartosci obserwacji i bez klucza.
    Zwraca (linie, ile_bledow)."""
    try:
        serie = serie_fred(plik_yaml)
    except (OSError, kal.BladYaml, ValueError, KeyError) as e:
        return [f"SERIA: lista terminow, BLAD: {type(e).__name__}"], 1
    klucz = zr.klucz_fred()
    linie, bledy = [], 0
    for seria in serie:
        try:
            if not klucz:
                raise BladZrodla("brak klucza FRED_API_KEY")
            tekst = siec.tekst(zr.FRED_API, {"series_id": seria, "file_type": "json", "api_key": klucz,
                                             "sort_order": "desc", "limit": 5})
            try:
                daty = [o["date"] for o in json.loads(tekst)["observations"] if zr._liczba(o["value"]) is not None]
                ostatnia = date.fromisoformat(max(daty)).isoformat()
            except (ValueError, KeyError, TypeError, AttributeError) as e:
                raise BladZrodla("zla odpowiedz") from e
            linie.append(f"SERIA: {seria}, ostatnia data: {ostatnia}, OK")
        except Exception as e:  # jeden blad nie przerywa sprawdzania pozostalych serii
            bledy += 1
            linie.append(f"SERIA: {seria}, BLAD: {_powod(e)}")
    return linie, bledy


def przypomnienia(pozycje, dzis):
    """Pozycje bez daty, ktorych data orientacyjna (`oczekiwana`) wypada w ciagu 30 dni albo juz minela.
    Pozycje bez pola `oczekiwana` nie maja okna, wiec nie dostaja przypomnienia (zostaja tylko w `bez_daty`)."""
    wynik = []
    for p in pozycje:
        if p.get("data") is None and p.get("oczekiwana"):
            if date.fromisoformat(str(p["oczekiwana"])) - dzis <= timedelta(days=PRZYPOMNIENIE_DNI):
                wynik.append(f"{p['kraj']} {p['etykieta']} (oczekiwana {p['oczekiwana']})")
    return wynik


def przytnij_do_budzetu(dane, dzis, budzet=BUDZET_B):
    """Zdarzenia najmniej wazne i najdalsze od dzis odpadaja pierwsze, az plik miesci sie w budzecie. Zwraca ile ucieto."""
    ucieto = 0
    while len(kal.na_tekst(dane).encode("utf-8")) > budzet and dane["zdarzenia"]:
        def klucz(z):
            return (z["waznosc"], -abs((date.fromisoformat(z["dzien"]) - dzis).days))
        dane["zdarzenia"].remove(min(dane["zdarzenia"], key=klucz))
        ucieto += 1
    return ucieto


def uruchom(pob, wynik, katalog=None, wymus=False, plik_yaml=PLIK_YAML):
    """Sklada kalendarz.json. Uwagi dopisuje do `wynik.uwagi` (prefiks "kalendarz:"). Zwraca slownik albo None."""
    uwagi = wynik.uwagi
    teraz, dzis = pob.teraz, pob.teraz.date()
    try:
        yaml_dane = kal.czytaj_yaml(Path(plik_yaml).read_text(encoding="utf-8"))
        for p in yaml_dane.get("zdarzenia", []):
            kal._sprawdz_pozycje(p)
        kal.zbuduj(yaml_dane, teraz=teraz)  # sprawdzenie calosci przed pobieraniem
    except (OSError, kal.BladYaml, ValueError, KeyError) as e:
        uwagi.append(f"kalendarz: lista terminow niedostepna ({type(e).__name__}: {e}); zostaje poprzedni plik"[:300])
        return None

    pozycje = [dict(p) for p in yaml_dane["zdarzenia"]]
    stan = pob.stan.dane.setdefault("kalendarz", {})
    zamrozone = stan.setdefault("pop", {})

    def pobierz(z, swieze):
        if swieze:
            pob.swieze.add(z.nazwa)
        try:
            return pob.wez(z)
        except BladZrodla as e:
            uwagi.append(f"kalendarz: {z.etykieta} {z.nazwa}: {str(e)[:150]}")
            return None

    pobierz.opis = pob.dziennik.get  # wynik pobrania zrodla wg Pobieracza (dziennik decyzji, `zapisz_probe`)

    # Terminy z iCal (BEA; BLS tylko jesli pozycja ma `termin: "bls:..."`, patrz docs/03_dane.md).
    ical = {}
    for i, p in enumerate(pozycje):
        if not p.get("termin"):
            continue
        zrodlo = p["termin"].partition(":")[0]
        if zrodlo not in ical:
            ical[zrodlo] = pobierz(Zrodlo(f"kal_ical_{zrodlo}", zrodlo.upper(), lambda siec, dzis, s=zrodlo: zr.ical_zdarzenia(siec, s), co_ile_h=12), wymus)
        if ical[zrodlo] is not None:
            pozycje[i] = _nadpisz_termin(p, ical[zrodlo], teraz, uwagi)

    # Wartosci POP i WYN.
    wartosci = {}
    brak_klucza = False
    for p in pozycje:
        if not p.get("wartosc") or p.get("data") is None:
            continue
        try:
            spec = parsuj_spec(p["wartosc"])
        except ValueError as e:
            uwagi.append(f"kalendarz: {p['id']}: zle pole wartosc ({e})")
            continue
        utc = kal.czas_utc_pozycji(p)
        dzien = (utc.astimezone(kal.WARSZAWA).date() if utc else date.fromisoformat(str(p["data"])))
        if not (dzis - timedelta(days=OKNO_WSTECZ_DNI) <= dzien <= dzis + timedelta(days=35)):
            continue
        if spec.zrodlo == "stopy":
            w = oblicz_bank(spec, p, utc, dzien, teraz, pob.stan, zamrozone)
            w = zastosuj_komunikat(spec, p, utc, dzien, teraz, w, pob.stan, zamrozone, pobierz, uwagi)
            zapisz_wyn(pob.stan, p, utc, teraz, w, uwagi)
            if "wyn" in w:
                kontrola_fred(pob, spec, p, dzien, float(w["wyn"]), uwagi)
            else:
                termin = utc or datetime(dzien.year, dzien.month, dzien.day, tzinfo=timezone.utc)
                if timedelta(hours=OSTRZEZ_PO_H) < teraz - termin and (teraz.date() - dzien).days <= OSTRZEZ_DO_DNI:
                    wpis = pob.stan.dane["ostatnie"].get("stopa_" + spec.seria)
                    uwagi.append(f"kalendarz: {p['id']}: po decyzji brak swiezej stopy w stopach (odczyt "
                                 f"{wpis['data'] if wpis else 'brak'}, zrodlo {wpis['zrodlo'] if wpis else 'brak'}), WYN = B/D")
            if p.get("pop"):
                w.pop("pop", None)  # stala z YAML wygrywa
            if w:
                wartosci[p["id"]] = w
            continue
        if spec.zrodlo == "fred" and not zr.klucz_fred():
            brak_klucza = True
            continue
        w_oknie = utc is not None and utc <= teraz < utc + timedelta(hours=ODSWIEZ_PO_TERMINIE_H)
        seria = pobierz(zrodlo_wartosci(spec, teraz), wymus or w_oknie)
        if seria is None:
            continue
        try:
            w = oblicz_pozycje(spec, seria, p, utc, dzien, teraz, zamrozone)
        except (ValueError, KeyError, TypeError) as e:
            uwagi.append(f"kalendarz: {p['id']}: obliczenie nie powiodlo sie ({type(e).__name__})")
            continue
        if p.get("pop"):
            w.pop("pop", None)  # stala z YAML (np. "B/D*") wygrywa
        if w:
            wartosci[p["id"]] = w
    if brak_klucza:
        uwagi.append("kalendarz: brak FRED_API_KEY, wartosci z FRED (POP i WYN) maja B/D")
    for k in [k for k, v in zamrozone.items() if v.get("utc") and (teraz - _czas(v["utc"])).days > ZAMROZONE_DNI]:
        del zamrozone[k]
    for k in [k for k, v in stan.get("dziennik", {}).items() if (teraz - _czas(v["decyzja"])).days > ZAMROZONE_DNI]:
        del stan["dziennik"][k]
    przyjete = stan.get("komunikat", {})
    for k in [k for k, v in przyjete.items() if v.get("utc") and (teraz - _czas(v["utc"])).days > ZAMROZONE_DNI]:
        del przyjete[k]

    dane = kal.zbuduj(dict(yaml_dane, zdarzenia=pozycje), wartosci, teraz)
    od, do = dzis - timedelta(days=OKNO_WSTECZ_DNI), dzis + timedelta(days=OKNO_NAPRZOD_DNI)
    dane["zdarzenia"] = [z for z in dane["zdarzenia"] if od <= date.fromisoformat(z["dzien"]) <= do]
    dane["sesje"] = [s for s in dane["sesje"] if od <= date.fromisoformat(s["dzien"]) <= do]
    ucieto = przytnij_do_budzetu(dane, dzis)
    if ucieto:
        uwagi.append(f"kalendarz: plik przekraczal {BUDZET_B} B, ucieto {ucieto} najdalszych i najmniej waznych zdarzen")
    przyp = przypomnienia(pozycje, dzis)
    if przyp:
        uwagi.append("kalendarz: do uzupelnienia na najblizsze 30 dni: " + ", ".join(przyp))
    if katalog is not None:
        Path(katalog).mkdir(parents=True, exist_ok=True)
        Path(katalog, "kalendarz.json").write_text(kal.na_tekst(dane), encoding="utf-8", newline="\n")
    return dane
