"""Składa dane.json: wybiera wartości, sprawdza zakresy, pilnuje ostatnich dobrych i pisze ostrzeżenia."""
import json
import math
from functools import lru_cache
from datetime import date, datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

import jsonschema

from . import plan_zrodel as plan
from .pobieracz import CZAS, Pobieracz, Zrodlo
from .serie import data_iso, miesiac_wstecz, wartosc_przed, zmiana_miesieczna, zmiana_proc_od
from .siec import BladZrodla
from .zrodla import niebo
from . import swiezosc, zamrozenie
from .zrodla.kalendarze import GIELDY, kalendarz, ostatnia_sesja, zapis

KATALOG = Path(__file__).resolve().parent
WARSZAWA = ZoneInfo("Europe/Warsaw")
GODZIN_KALENDARZA = 48

ZAKRES_STOPY = (-2, 60)
ZAKRES_10Y = (-2, 40)
MAX_WIEK_DNI = {"stopa": 60, "dzienne": 10, "miesieczne": 125, "pasek": 10}
# Więcej komunikatów w pasku nikt nie przeczyta (schemat pliku dopuszcza 32).
MAX_KOMUNIKATOW = 20
# Po tylu dniach ostatnia dobra wartość przestaje być pokazywana.
WYGASA_DNI = 125


# Kwarantanna pojedynczej pozycji (audyt 12.2026, B1, B2, B4). Wartość, która względem poprzedniej zmieniła się
# bardziej niż dopuszcza limit typu, nie trafia do pliku: zostaje ostatnia dobra wartość z ostrzeżeniem. Gdy ta sama
# (w granicach limitu) wartość utrzymuje się dłużej niż KWARANTANNA, uznajemy zmianę za prawdziwą. Limity to
# propozycja, do poprawienia po obserwacji ostrzeżeń: ("proc", x) zmiana względna w procentach, ("pp", x) bezwzględna
# w punktach procentowych. Stopa 10 pp (decyzja właściciela 5.12.2026): Turcja +6,5 i +7,5 pp w 2023, Rosja +10,5 pp
# w 2022 to prawdziwe decyzje, a 2,5 pp by je wstrzymywało.
LIMITY_SKOKU = {
    "stopa": ("pp", 10),
    "10y": ("pp", 1.5),
    "indeks": ("proc", 25),
    "krypto": ("proc", 40),
    "waluta": ("proc", 10),
    "kontrakt": ("proc", 30),
}
KWARANTANNA = timedelta(hours=24)
# Rentowności MIESIĘCZNE (8.12.2026, przypadek 10Y LT: EBC poprawił wstecz czerwiec-październik, 2,88 -> 4,57, wartość
# prawdziwa, a limit 1,5 pp ją wstrzymał): próg wynika z historii samej serii, czyli MNOZNIK_HISTORII x największa zmiana
# między kolejnymi obserwacjami (bez najnowszej), nie mniej niż limit "10y" i nie więcej niż SUFIT_MIESIECZNY_PP.
MNOZNIK_HISTORII = 2
SUFIT_MIESIECZNY_PP = 5.0
# Stopy zmieniają się skokiem i nie wracają (decyzja właściciela 5.12.2026): kwarantanna kończy się wcześniej, gdy ta sama
# wartość przyjdzie w ODCZYTACH_STOPY kolejnych świeżych odczytach w odstępie co najmniej ODSTEP_ODCZYTOW. Odczyt z pamięci
# automatu (źródło nie pobrane w tym przebiegu) się nie liczy. "Ta sama" to różnica do TOLERANCJA_STOPY pp.
ODCZYTOW_STOPY = 3
ODSTEP_ODCZYTOW = timedelta(minutes=30)
TOLERANCJA_STOPY = 0.05
# Poprzednia wartość starsza niż tyle dni nie jest już punktem odniesienia.
MAX_ODNIESIENIE_DNI = 45
# Rolowanie kontraktów (audyt 12.2026, A1, wariant tani): po wykryciu skoku między kontraktami zmiany M i W
# pozycji są ukryte (B/D) przez tyle dni kalendarzowych (7 dni to okno W, ok. 5 sesji).
ROLOWANIE_UKRYJ_DNI = 7
# Różnica między zmianą dzienną z naszego szeregu a zmianą z Yahoo (punkty procentowe), od której uznajemy,
# że poprzednia świeca pochodzi z innego kontraktu. Złoto: kontango ok. 0,8 pp, a zaokrąglenia dają poniżej 0,05 pp.
ROLOWANIE_PROG_PP = 0.3


@lru_cache(maxsize=1)
def _walidator(nazwa):
    schemat = json.loads((KATALOG / "schemat.json").read_text(encoding="utf-8"))
    return jsonschema.Draft202012Validator({"$ref": f"#/$defs/{nazwa}", "$defs": schemat["$defs"]})


def _blad_schematu(nazwa, pozycja):
    """Opis pierwszego błędu pozycji względem definicji `$defs/<nazwa>` w schemacie albo None."""
    bledy = list(_walidator(nazwa).iter_errors(pozycja))
    return f"{'/'.join(map(str, bledy[0].absolute_path))}: {bledy[0].message}"[:120] if bledy else None


def limit_miesieczny(szereg):
    """Próg skoku w pp dla miesięcznej serii rentowności [(data, wartość), ...] z ostatnią obserwacją jako sprawdzaną."""
    historia = [v for _, v in szereg[:-1]]
    najwieksza = max((abs(b - a) for a, b in zip(historia, historia[1:])), default=0.0)
    return min(max(MNOZNIK_HISTORII * najwieksza, LIMITY_SKOKU["10y"][1]), SUFIT_MIESIECZNY_PP)


def _poza_limitem(typ, stara, nowa, limit_pp=None):
    rodzaj, limit = LIMITY_SKOKU[typ]
    if limit_pp is not None:
        limit = limit_pp
    if rodzaj == "pp":
        return abs(nowa - stara) > limit
    return nowa <= 0 or stara <= 0 or abs(nowa / stara - 1) * 100 > limit


def _kontrola_skoku(pob, klucz, typ, dzien, wartosc, swiezy=True, limit_pp=None):
    """BladZrodla, gdy wartość skoczyła ponad limit typu względem ostatniej dobrej i nie minęła kwarantanna.
    `swiezy`: odczyt pobrany w tym przebiegu (dla stóp tylko taki liczy się do ODCZYTOW_STOPY)."""
    ostatnia = pob.stan.dane["ostatnie"].get(klucz)
    kwarantanna = pob.stan.dane.setdefault("kwarantanna", {})
    if (not ostatnia or (dzien - ostatnia["data"]).days > MAX_ODNIESIENIE_DNI
            or not _poza_limitem(typ, ostatnia["wartosc"], wartosc, limit_pp)):
        kwarantanna.pop(klucz, None)
        return
    wpis = kwarantanna.get(klucz)
    teraz = pob.teraz.strftime(CZAS)
    if typ == "stopa":
        if wpis and abs(wpis["wartosc"] - wartosc) <= TOLERANCJA_STOPY:
            potwierdzen = wpis.get("potw", 1)
            ostatni = datetime.strptime(wpis.get("ostatni", wpis["od"]), CZAS).replace(tzinfo=timezone.utc)
            if swiezy and pob.teraz - ostatni >= ODSTEP_ODCZYTOW:
                potwierdzen += 1
                wpis.update(potw=potwierdzen, ostatni=teraz)
            if potwierdzen >= ODCZYTOW_STOPY or (
                    pob.teraz - datetime.strptime(wpis["od"], CZAS).replace(tzinfo=timezone.utc) >= KWARANTANNA):
                del kwarantanna[klucz]  # ta sama stopa w kolejnych odczytach (albo ponad dobę): prawdziwa decyzja
                return
        else:
            kwarantanna[klucz] = {"od": teraz, "wartosc": wartosc, "potw": 1, "ostatni": teraz}
    elif wpis and not _poza_limitem(typ, wpis["wartosc"], wartosc, limit_pp):
        if pob.teraz - datetime.strptime(wpis["od"], CZAS).replace(tzinfo=timezone.utc) >= KWARANTANNA:
            del kwarantanna[klucz]  # utrzymuje się dłużej niż doba: uznajemy za prawdziwą zmianę
            return
    else:
        kwarantanna[klucz] = {"od": teraz, "wartosc": wartosc}
    raise BladZrodla(f"kwarantanna: skok {ostatnia['wartosc']} -> {wartosc} ponad limit typu {typ}")


# Ile pozycji w kwarantannie pokazujemy w pliku (każda to ok. 70 B; budżet 28 KB, docs/03_dane.md).
MAX_KWARANTANNA_W_PLIKU = 8


def pozycje_w_kwarantannie(stan):
    """Lista {"poz", "wartosc", "od_utc"} do dane.json (Diagnostyka pilota): pozycja, odrzucona wartość, od kiedy.
    Najstarsze pierwsze; klucz stanu `stopa_TR` to `STOPA TR`, `10y_PL` to `10Y PL`, `pasek_BTC` to `BTC`."""
    wpisy = sorted(stan.dane.get("kwarantanna", {}).items(), key=lambda kv: (kv[1]["od"], kv[0]))
    wynik = []
    for klucz, wpis in wpisy[:MAX_KWARANTANNA_W_PLIKU]:
        rodzaj, _, nazwa = klucz.partition("_")
        poz = nazwa if rodzaj == "pasek" else f"{rodzaj.upper()} {nazwa}"
        wynik.append({"poz": poz, "wartosc": round(wpis["wartosc"], 4), "od_utc": wpis["od"]})
    return wynik


# Ile pozycji kontroli serii pokazujemy w pliku (każda to ok. 60 B; budżet 28 KB, docs/03_dane.md).
MAX_KONTROLA_W_PLIKU = 8


class Wynik:
    def __init__(self):
        self.awarie = []  # (kategoria, kod, etykieta, opis, data ostatniej wartości albo None)
        self.uwagi = []  # do raportu, nie na tablicę
        self.kontrola = {}  # (poz, powod) -> data: ostrzeżenia tylko dla Diagnostyki (pole `kontrola_serii`)
        self.zamrozone = {}  # klucz stanu -> data ostatniej prawdziwej zmiany (10Y: stosuje `rentownosci`)

    def notuj(self, poz, powod, data):
        """Ostrzeżenie dla Diagnostyki: powód "COFNIETA" (źródło oddało datę starszą niż pokazywana, wartość zostaje
        nowsza) albo "ZAMROZONA" (ta sama wartość przez kolejne sesje, `data` = ostatnia prawdziwa zmiana)."""
        self.kontrola[(poz, powod)] = data
        self.uwagi.append(f"{poz}: {'data starsza niż pokazywana' if powod == 'COFNIETA' else 'seria zamrożona od'} "
                          f"{data}"[:200])


def kontrola_serii(wynik):
    """Lista {"poz", "powod", "data"} do dane.json: zamrożone przed cofniętymi, potem alfabetycznie."""
    wpisy = sorted(wynik.kontrola.items(), key=lambda kv: (kv[0][1] != "ZAMROZONA", kv[0][0]))
    return [{"poz": poz, "powod": powod, "data": data.isoformat()}
            for (poz, powod), data in wpisy[:MAX_KONTROLA_W_PLIKU]]


def _sprawdz(szereg, dzis, zakres, max_dni):
    d, v = szereg[-1]
    if not zakres[0] <= v <= zakres[1]:
        raise BladZrodla(f"wartość poza zakresem: {v} z {d}")
    if (dzis - d).days > max_dni:
        raise BladZrodla(f"dane za stare: {d}")
    if (d - dzis).days > 1:
        raise BladZrodla(f"data z przyszłości: {d}")


def _wartosc(pob: Pobieracz, wynik: Wynik, klucz, lancuch, rodzaj):
    """Wpis {"wartosc", "zmiana_1m", "data", "zrodlo"} albo None; rodzaj: "stopa" albo "10y"."""
    dzis = pob.teraz.date()
    kategoria, kod = ("STOPA", klucz[6:]) if rodzaj == "stopa" else ("10Y", klucz[4:])
    zakres = ZAKRES_STOPY if rodzaj == "stopa" else ZAKRES_10Y
    ostatnia = pob.stan.dane["ostatnie"].get(klucz)
    kandydat = None
    starsze_glowne = False  # główne źródło odpowiedziało, ale datą starszą niż to, co już pokazujemy
    for numer, ogniwo in enumerate(lancuch):
        z = ogniwo.zrodlo
        try:
            szereg = pob.wez(z)
            if ogniwo.kod:
                if ogniwo.kod not in szereg:
                    raise BladZrodla(f"{z.nazwa}: brak {ogniwo.kod}")
                szereg = szereg[ogniwo.kod]
            wiek = "stopa" if rodzaj == "stopa" else "miesieczne" if z.miesieczne else "dzienne"
            _sprawdz(szereg, dzis, zakres, MAX_WIEK_DNI[wiek])
            if ostatnia and szereg[-1][0] < ostatnia["data"]:
                # Cofnięcie daty (zapas, niekompletna odpowiedź OECD) nie zastępuje nowszej wartości i nie
                # ustawia "nowe_od" (fałszywa nowość w rotacji, audyt 12.2026, A2). Ta sama data przechodzi (korekta).
                starsze_glowne = starsze_glowne or numer == 0
                if numer == 0:
                    wynik.notuj(f"{kategoria} {kod}", "COFNIETA", szereg[-1][0])
                raise BladZrodla(f"data {szereg[-1][0]} starsza niż pokazywana {ostatnia['data']}, pominięte")
            # Kwarantanna pojedynczej pozycji: skok względem poprzedniej wartości ponad limit typu (audyt B2).
            prog = limit_miesieczny(szereg) if rodzaj == "10y" and z.miesieczne else None
            _kontrola_skoku(pob, klucz, rodzaj, szereg[-1][0], szereg[-1][1], pob.dziennik.get(z.nazwa) == "pobrane", prog)
            wpis = _wpis_wartosci(pob, klucz, rodzaj, z, szereg, ostatnia)
        except BladZrodla as e:
            wynik.uwagi.append(f"{klucz}: {z.nazwa}: {e}"[:200])
            continue
        kandydat = (z, wpis, szereg)
        break

    if kandydat:
        z, wpis, szereg = kandydat
        pob.stan.zapamietaj(klucz, wpis)
        if rodzaj == "10y" and not z.miesieczne:
            # Zamrożona seria 10Y (stopy z tego sprawdzenia wyłączone). PL: kolejne fixingi BondSpot z historii.
            od = zamrozenie.zamrozona_wg_sesji(zamrozenie.polacz(pob.stan.dane["historia"].get(klucz), szereg),
                                               GIELDY.get(kod), pob.teraz, fixingi=kod == "PL",
                                               prog=zamrozenie.ZAMROZENIE_SESJI_10Y)
            if od:
                wynik.zamrozone[klucz] = od
                wynik.notuj(f"{kategoria} {kod}", "ZAMROZONA", od)
        if z is not lancuch[0].zrodlo:
            wynik.uwagi.append(f"{klucz}: użyte źródło zapasowe {z.nazwa}")
        return wpis

    if not lancuch:
        return None
    if starsze_glowne:
        return dict(ostatnia)  # źródło działa, tylko jeszcze nie ma nowszej daty: bez awarii
    etykieta = lancuch[0].zrodlo.etykieta
    if ostatnia and (dzis - ostatnia["data"]).days <= WYGASA_DNI:
        wynik.awarie.append((kategoria, f"{kategoria}_{kod}", etykieta, f"{kategoria} {kod}", ostatnia["data"]))
        return dict(ostatnia)
    wynik.awarie.append((kategoria, f"{kategoria}_{kod}", etykieta, f"{kategoria} {kod}", None))
    return None


def _wpis_wartosci(pob, klucz, rodzaj, z, szereg, ostatnia):
    d, v = szereg[-1]
    zmiana = zmiana_miesieczna(szereg, z.miesieczne, rodzaj == "stopa")
    if zmiana is None:
        dawna = wartosc_przed(pob.stan.dane["historia"].get(klucz, []), miesiac_wstecz(d))
        zmiana = v - dawna if dawna is not None else (ostatnia or {}).get("zmiana_1m", 0)
    wpis = {"wartosc": round(v, 3), "zmiana_1m": round(zmiana, 3) + 0.0, "data": d, "zrodlo": z.nazwa}
    blad = _blad_schematu("stopa" if rodzaj == "stopa" else "rentownosc",
                          {"kod": "XX", "wartosc": wpis["wartosc"], "zmiana_1m": wpis["zmiana_1m"], "data": d.isoformat()})
    if blad:
        raise BladZrodla("pozycja nie przechodzi schematu: " + blad)
    # Kiedy ta wartość (data) pierwszy raz dotarła do pliku: rotacja krajów na tablicy daje takim krajom
    # krótki boost. Przy pierwszym uruchomieniu (brak poprzedniego wpisu) nieznane.
    if ostatnia and ostatnia["data"] == d:
        if ostatnia.get("nowe_od"):
            wpis["nowe_od"] = ostatnia["nowe_od"]
    elif ostatnia:
        wpis["nowe_od"] = pob.teraz.strftime("%Y-%m-%dT%H:%M:%SZ")
    return wpis


def _json_wartosci(kod, wpis):
    if wpis is None:
        return {"kod": kod, "wartosc": None}
    pozycja = {"kod": kod, "wartosc": wpis["wartosc"], "zmiana_1m": wpis["zmiana_1m"],
               "data": wpis["data"].isoformat(), "zrodlo": wpis["zrodlo"]}
    if wpis.get("nowe_od"):
        pozycja["nowe_od_utc"] = wpis["nowe_od"]
    return pozycja


def stopy(pob, wynik, reczne):
    lista = []
    for kod in plan.KRAJE:
        if kod in reczne:
            r = reczne[kod]
            wpis = {"wartosc": r["wartosc"], "zmiana_1m": r.get("zmiana_1m", 0), "data": data_iso(r["data"]),
                    "zrodlo": "reczne"}
        else:
            wpis = _wartosc(pob, wynik, "stopa_" + kod, plan.lancuch_stopy(kod), "stopa")
        lista.append(_json_wartosci(kod, wpis))
    return lista


def rentownosci(pob, wynik):
    lista = []
    for kod in plan.KRAJE:
        pozycja = _json_wartosci(kod, _wartosc(pob, wynik, "10y_" + kod, plan.lancuch_10y(kod), "10y"))
        if kod in plan.BEZ_BENCHMARKU:
            pozycja["bez_benchmarku"] = True
        elif pozycja.get("data"):
            try:
                terminy = swiezosc.rentownosc(kod, pozycja["zrodlo"], date.fromisoformat(pozycja["data"]), pob.teraz)
            except Exception as e:  # kalendarz nie może zatrzymać automatu: bez terminów tablica użyje reguły dni roboczych
                wynik.uwagi.append(f"świeżość 10Y {kod}: {type(e).__name__}: {e}"[:200])
                terminy = None
            if terminy:
                pozycja["szara_od_utc"], pozycja["zolta_od_utc"] = terminy
            od = wynik.zamrozone.get("10y_" + kod)
            if od:
                # Zamrożona seria: wartość stara od zaraz (żółta z datą ostatniej prawdziwej zmiany), nie biała.
                pozycja["data"] = od.isoformat()
                pozycja["szara_od_utc"] = pozycja["zolta_od_utc"] = zapis(pob.teraz)
        lista.append(pozycja)
    return lista


def _szczyt(pob, wynik, instrument, wartosc, dzien):
    """Najwyższe zamknięcie w historii: z pełnej historii (raz na dobę) i z bieżących wartości."""
    zapisany = pob.stan.dane["szczyty"].get(instrument.nazwa)
    if instrument.szczyt is None:
        return None
    try:
        v, d = pob.wez(instrument.szczyt, wyrozumialosc_h=24 * 30)
        if zapisany is None or v > zapisany[0]:
            zapisany = [v, d]
    except BladZrodla as e:
        wynik.uwagi.append(f"szczyt {instrument.nazwa}: {e}"[:200])
    # Bez pełnej historii nie zgadujemy szczytu z samej bieżącej wartości.
    if zapisany is None:
        return None
    if wartosc is not None and wartosc > zapisany[0]:
        zapisany = [wartosc, dzien]
    pob.stan.dane["szczyty"][instrument.nazwa] = list(zapisany)
    return zapisany


def pasek(pob, wynik):
    dzis = pob.teraz.date()
    lista = []
    for instrument in plan.PASEK:
        klucz = "pasek_" + instrument.nazwa
        wpis = None
        ostatnia = pob.stan.dane["ostatnie"].get(klucz)
        starsze_glowne = False  # główne źródło odpowiedziało, ale datą starszą niż to, co już pokazujemy
        z_zrodla = szereg_zrodla = None
        for numer, z in enumerate(instrument.biezace):
            try:
                odpowiedz = pob.wez(z)
                szereg, zmiana = odpowiedz[0], odpowiedz[1]
                kontrakt = odpowiedz[2] if len(odpowiedz) > 2 else None  # nazwa kontraktu (złoto, srebro)
                d, v = szereg[-1]
                _sprawdz(szereg, dzis, (1e-9, 1e9), MAX_WIEK_DNI["pasek"])
                if ostatnia and d < ostatnia["data"]:
                    # Ta sama ochrona co dla 10Y i stóp (N5, audyt 12.2026, A2): starsza data (także z zapasu, np. FRED po
                    # odrzuconej świecy Yahoo albo po kwarantannie BTC) nie zastępuje nowszej wartości. Ta sama data
                    # przechodzi (korekta).
                    if numer == 0:
                        starsze_glowne = True
                        wynik.notuj(instrument.nazwa, "COFNIETA", d)
                    raise BladZrodla(f"data {d} starsza niż pokazywana {ostatnia['data']}, pominięte")
                zmiana_zrodla = zmiana
                if zmiana is None:
                    if len(szereg) < 2:
                        raise BladZrodla("brak poprzedniego zamknięcia")
                    zmiana = (v / szereg[-2][1] - 1) * 100
                if instrument.indeks and abs(zmiana) > 15:
                    raise BladZrodla(f"skok dzienny {zmiana:.1f}% poza zakresem")
                _kontrola_skoku(pob, klucz, instrument.typ, d, v, pob.dziennik.get(z.nazwa) == "pobrane")  # kwarantanna pojedynczej pozycji (audyt B1)
                wpis = {"wartosc": round(v, 4), "zmiana_proc_1d": round(zmiana, 2) + 0.0, "data": d, "zrodlo": z.nazwa}
                # M: od zamknięcia sprzed miesiąca kalendarzowego (od daty notowania), W: sprzed 7 dni kalendarzowych.
                for pole, granica in (("zmiana_proc_1m", miesiac_wstecz(d)), ("zmiana_proc_1w", d - timedelta(days=7))):
                    pct = zmiana_proc_od(szereg, granica)
                    if pct is not None:
                        wpis[pole] = round(pct, 2) + 0.0
                # Jedna wadliwa pozycja nie może zatrzymać całego pliku (audyt B4): sprawdzamy ją schematem przed zapisem.
                blad = _blad_schematu("notowanie", {"nazwa": instrument.nazwa, **{k: (x.isoformat() if k == "data" else x)
                                                                                 for k, x in wpis.items() if k != "zrodlo"}})
                if blad:
                    raise BladZrodla("pozycja nie przechodzi schematu: " + blad)
            except (BladZrodla, ZeroDivisionError) as e:
                wynik.uwagi.append(f"{klucz}: {z.nazwa}: {e}"[:200])
                wpis = None
                continue
            if instrument.typ == "kontrakt":
                _rolowanie(pob, wynik, instrument, d, szereg, zmiana, zmiana_zrodla, kontrakt)
            pob.stan.zapamietaj(klucz, wpis)
            z_zrodla, szereg_zrodla = z, szereg
            break
        if wpis is None:
            swieza = ostatnia and (dzis - ostatnia["data"]).days <= WYGASA_DNI
            wpis = dict(ostatnia) if swieza else None
            if not (starsze_glowne and wpis):  # źródło działa, tylko jeszcze nie ma nowszej daty: bez awarii
                wynik.awarie.append(("PASEK", "PASEK_" + instrument.nazwa, instrument.biezace[0].etykieta,
                                     instrument.nazwa, wpis["data"] if wpis else None))
        pozycja = {"nazwa": instrument.nazwa, "wartosc": None}
        _pierwsza_cena(pob, instrument.nazwa, wpis)
        if wpis:
            pozycja.update(wartosc=wpis["wartosc"], zmiana_proc_1d=wpis["zmiana_proc_1d"],
                           data=wpis["data"].isoformat(), zrodlo=wpis["zrodlo"])
            ukryj = _rolowanie_aktywne(pob, instrument)
            for pole in ("zmiana_proc_1m", "zmiana_proc_1w"):
                if pole in wpis and not ukryj:
                    pozycja[pole] = wpis[pole]
            if opozniony(instrument, wpis["data"], pob.teraz, wynik):
                pozycja["opozniony"] = True
            try:
                szara = swiezosc.pasek(instrument.gielda, wpis["zrodlo"], wpis["data"], pob.teraz)
            except Exception as e:
                wynik.uwagi.append(f"świeżość {instrument.nazwa}: {type(e).__name__}: {e}"[:200])
                szara = None
            if szara:
                pozycja["szara_od_utc"] = szara
            od = _zamrozony_pasek(pob, instrument, klucz, z_zrodla, szereg_zrodla, wpis) if z_zrodla else None
            if od:
                # Zamrożona seria: wartość stara od zaraz (szara, z datą ostatniej prawdziwej zmiany), nie biała.
                wynik.notuj(instrument.nazwa, "ZAMROZONA", od)
                pozycja.update(data=od.isoformat(), opozniony=True)
                if instrument.gielda:
                    pozycja["szara_od_utc"] = zapis(pob.teraz)
        szczyt = _szczyt(pob, wynik, instrument, wpis["wartosc"] if wpis else None,
                         wpis["data"] if wpis else None)
        if szczyt and wpis:
            ath, kiedy = round(szczyt[0], 4), szczyt[1]
            od = 0.0
            if wpis["wartosc"] < ath:
                # Poniżej szczytu odległość nie może się zaokrąglić do zera (gwiazdka ATH).
                od = min(round((wpis["wartosc"] / ath - 1) * 100, 2), -0.01)
            pozycja.update(ath=ath, ath_data=kiedy.isoformat(), od_szczytu_proc=od)
        lista.append(pozycja)
    return lista


def _zamrozony_pasek(pob, instrument, klucz, zrodlo, szereg, wpis):
    """Data ostatniej prawdziwej zmiany, gdy wartość z tego przebiegu jest zamrożona (pipeline/zamrozenie.py), inaczej None.
    Indeksy i kontrakty: kolejne sesje giełdy (historia stanu uzupełniona szeregiem źródła). Waluty i kryptowaluty: godziny."""
    if instrument.typ in ("indeks", "kontrakt"):
        punkty = zamrozenie.polacz(pob.stan.dane["historia"].get(klucz), szereg)
        return zamrozenie.zamrozona_wg_sesji(punkty, instrument.gielda, pob.teraz)
    if instrument.typ == "waluta":
        return zamrozenie.zamrozona_wg_godzin(pob.stan, klucz, wpis["wartosc"], pob.teraz, "waluta")
    dzienne = zrodlo.nazwa.startswith("fred_")  # zapas krypto to seria dzienna, żywe źródło zmienia się co minutę
    return zamrozenie.zamrozona_wg_godzin(pob.stan, klucz, wpis["wartosc"], pob.teraz,
                                          "krypto_dzienne" if dzienne else "krypto_zywe")


def _rolowanie(pob, wynik, instrument, d, szereg, zmiana, zmiana_zrodla, kontrakt):
    """Wykrywa rolowanie kontraktu (zmiana nazwy kontraktu albo rozjazd naszej zmiany dziennej ze zmianą Yahoo)
    i zapisuje datę wykrycia w stanie. Wariant tani z audytu 12.2026 (A1): zmiany M i W są wtedy ukryte."""
    stan = pob.stan.dane
    powod = None
    if kontrakt:
        poprzedni = stan.setdefault("kontrakty", {}).get(instrument.nazwa)
        if poprzedni and poprzedni != kontrakt:
            powod = f"kontrakt {poprzedni} -> {kontrakt}"
        stan["kontrakty"][instrument.nazwa] = kontrakt
    # Rozjazd zmiany dziennej: tylko gdy poprzednia świeca jest z poprzedniego dnia roboczego (weekend dozwolony),
    # bo przy dziurze po święcie nasza zmiana obejmuje kilka dni i też by się rozjechała.
    if powod is None and zmiana_zrodla is not None and len(szereg) >= 2:
        przerwa = (d - szereg[-2][0]).days
        if przerwa == 1 or (przerwa == 3 and d.weekday() == 0):
            nasza = (szereg[-1][1] / szereg[-2][1] - 1) * 100
            if abs(nasza - zmiana_zrodla) > ROLOWANIE_PROG_PP:
                powod = f"zmiana dzienna z szeregu {nasza:.2f}% a ze źródła {zmiana_zrodla:.2f}%"
    if powod:
        stan.setdefault("rolowanie", {})[instrument.nazwa] = d
        wynik.uwagi.append(f"{instrument.nazwa}: wykryto rolowanie kontraktu ({powod}), M i W ukryte na {ROLOWANIE_UKRYJ_DNI} dni")


def _rolowanie_aktywne(pob, instrument):
    wykryte = pob.stan.dane.get("rolowanie", {}).get(instrument.nazwa)
    return bool(wykryte) and 0 <= (pob.teraz.date() - wykryte).days < ROLOWANIE_UKRYJ_DNI


def _pierwsza_cena(pob, nazwa, wpis):
    """Pomiar: o której przebieg po raz pierwszy zobaczył cenę z dzisiejszej sesji (dokładność: odstęp budzeń)."""
    lokalnie = pob.teraz.astimezone(WARSZAWA)
    if not wpis or wpis["data"] != lokalnie.date():
        return
    zapisane = pob.stan.dane.setdefault("pierwsze_ceny", {})
    if zapisane.get(nazwa, {}).get("dzien") != lokalnie.date().isoformat():
        zapisane[nazwa] = {"dzien": lokalnie.date().isoformat(), "godzina": lokalnie.strftime("%H:%M")}


def opozniony(instrument, dzien, teraz, wynik):
    """Czy rynek zakończył już sesję nowszą niż data notowania (bitcoin: data starsza niż wczoraj)."""
    if instrument.gielda is None:
        return (teraz.date() - dzien).days > 1
    try:
        ostatnia = ostatnia_sesja(instrument.gielda, teraz)
    except Exception as e:  # kalendarz nie może zatrzymać automatu
        wynik.uwagi.append(f"opóźnienie {instrument.nazwa}: {type(e).__name__}: {e}"[:200])
        return False
    return ostatnia is not None and dzien < ostatnia


def noc_prognozy(godziny, teraz):
    """14 godzin od 18:00 do 07:00 (Warszawa) nocy trwającej albo najbliższej."""
    lokalnie = teraz.astimezone(WARSZAWA)
    wieczor = lokalnie.date() - timedelta(days=1 if lokalnie.hour < 7 else 0)
    poczatek = datetime(wieczor.year, wieczor.month, wieczor.day, 18, tzinfo=WARSZAWA).astimezone(timezone.utc)
    chwile = {(poczatek + timedelta(hours=i)).strftime(CZAS) for i in range(14)}
    wymagane = ("T", "Td", "chm_n", "chm_s", "chm_w")
    return [g for g in godziny if g["czas_utc"] in chwile and all(k in g for k in wymagane)]


# Najdłuższy wiek zapisanej prognozy, z której wolno odtworzyć "temperaturę teraz", gdy Open-Meteo nie odpowiada.
POGODA_Z_PROGNOZY_MAX_H = 24
# Do tylu godzin braku odpowiedzi tablica pokazuje pogodę z prognozy bez ostrzeżenia; dłużej: żółte ostrzeżenie (jak dawniej).
POGODA_BEZ_OSTRZEZENIA_H = 12


def _czy_dzien(teraz):
    """Przybliżenie: czy Słońce jest nad horyzontem w Warszawie (długość dnia z pory roku, południe słoneczne ok. 10:35 UTC).
    Potrzebne tylko do wyboru ikony księżyca albo słońca przy bezchmurnym niebie."""
    utc = teraz.astimezone(timezone.utc)
    doba = utc.timetuple().tm_yday
    dlugosc_dnia = 12 + 4.4 * math.sin(2 * math.pi * (doba - 80) / 365)  # godziny, w grudniu ok. 7,6, w czerwcu ok. 16,4
    godzina = utc.hour + utc.minute / 60
    return abs(godzina - 10.6) < dlugosc_dnia / 2


def teraz_z_prognozy(godziny, teraz):
    """Pogoda "teraz" z zapisanej prognozy godzinowej (godzina obejmująca `teraz`), gdy bieżąca odpowiedź Open-Meteo
    nie przyszła. Prognoza na bieżącą godzinę myli się zwykle o 1-2 stopnie, a brak kafla pogody na tablicy jest gorszy.
    None, gdy w prognozie nie ma tej godziny, temperatury albo kodu pogody."""
    chwila = teraz.astimezone(timezone.utc).replace(minute=0, second=0, microsecond=0).strftime(CZAS)
    for g in godziny:
        if g.get("czas_utc") == chwila and "T" in g and "kod" in g:
            wynik = {"temp": g["T"], "ikona": niebo.ikona(g["kod"], _czy_dzien(teraz))}
            wynik.update({k: g[k] for k in ("chm_n", "chm_s", "chm_w", "opad") if k in g})
            return wynik
    return None


def zrodla_orbity():
    return [Zrodlo("celestrak", "CELESTRAK", lambda siec, dzis: niebo.tle_iss(siec), co_ile_h=20),
            Zrodlo("wheretheiss", "WHERETHEISS", lambda siec, dzis: niebo.tle_iss_zapas(siec), co_ile_h=20)]


def niebo_i_orbita(pob, wynik, ustawienia):
    """(pogoda, tle albo None, voyager albo None)."""
    meteo = Zrodlo("openmeteo", "OPEN-METEO",
                   lambda siec, dzis: niebo.pogoda(siec, ustawienia["szerokosc"], ustawienia["dlugosc"]), co_ile_h=0.4)
    pogoda = {"teraz": {}, "noc": []}
    try:
        surowe = pob.wez(meteo, wyrozumialosc_h=3)
        pogoda = {"teraz": surowe["teraz"], "noc": noc_prognozy(surowe["godziny"], pob.teraz)}
    except BladZrodla:
        # Starsza prognoza (do doby) nadal opisuje noc, ale nie "temperaturę teraz".
        wiek = pob.wiek_h(meteo.nazwa)
        ostrzegaj = True
        if wiek is not None and wiek <= 24:
            godziny = pob.stan.dane["zrodla"][meteo.nazwa]["wynik"]["godziny"]
            pogoda["noc"] = noc_prognozy(godziny, pob.teraz)
            # Kafel pogody znikał (na tablicy "brak pogody"), gdy Open-Meteo milczał dłużej niż 3 h, choć zapisana prognoza
            # nadal zna bieżącą godzinę: temperaturę teraz bierzemy wtedy z niej, oznaczając to w uwagach.
            if wiek <= POGODA_Z_PROGNOZY_MAX_H:
                z_prognozy = teraz_z_prognozy(godziny, pob.teraz)
                if z_prognozy is not None:
                    pogoda["teraz"] = z_prognozy
                    wynik.uwagi.append(f"pogoda teraz z prognozy sprzed {wiek:.1f} h (Open-Meteo nie odpowiada)")
                    ostrzegaj = wiek > POGODA_BEZ_OSTRZEZENIA_H
        if ostrzegaj:
            wynik.awarie.append(("POGODA", "POGODA", meteo.etykieta, "POGODA", None))

    tle = None
    orbity = zrodla_orbity()
    for z in orbity:
        try:
            tle = pob.wez(z, wyrozumialosc_h=30)
            break
        except BladZrodla as e:
            wynik.uwagi.append(f"ISS: {z.nazwa}: {e}"[:200])
    if tle is None:
        # Orbita sprzed najwyżej trzech dni jest jeszcze dobra (starszą tablica i tak ukrywa).
        stare = [(pob.wiek_h(z.nazwa), z.nazwa) for z in orbity]
        stare = sorted((w, n) for w, n in stare if w is not None and w <= 72)
        if stare:
            tle = pob.stan.dane["zrodla"][stare[0][1]]["wynik"]
        else:
            wynik.awarie.append(("ISS", "ISS", "CELESTRAK", "ISS", None))

    voyager = None
    try:
        voyager = pob.wez(Zrodlo("horizons", "JPL", lambda siec, dzis: niebo.voyager(siec, pob.teraz), co_ile_h=20),
                          wyrozumialosc_h=24 * 6)
    except BladZrodla as e:
        wynik.uwagi.append(f"Voyager: tablica policzy z modelu: {e}"[:200])
    return pogoda, tle, voyager


def ostrzezenia(awarie):
    """Jeden komunikat na źródło i rodzaj, z listą kodów wartości, których dotyczy
    (tablica pokazuje tekst raz, a po kodach koloruje wartości). Przy dużej awarii, gdy takich par
    byłoby więcej niż MAX_KOMUNIKATOW, zostaje jeden komunikat na rodzaj."""
    grupy = {}
    for kategoria, kod, etykieta, opis, ostatnia in awarie:
        grupy.setdefault((kategoria, etykieta), []).append((kod, opis, ostatnia))
    if len(grupy) > MAX_KOMUNIKATOW:
        etykiety = {}
        for kategoria, etykieta in grupy:
            etykiety.setdefault(kategoria, set()).add(etykieta)
        grupy = {}
        for kategoria, kod, etykieta, opis, ostatnia in awarie:
            wspolna = etykieta if len(etykiety[kategoria]) == 1 else "ROZNE ZRODLA"
            grupy.setdefault((kategoria, wspolna), []).append((kod, opis, ostatnia))
    wynik = []
    for (kategoria, etykieta), pozycje in grupy.items():
        daty = [d for _, _, d in pozycje if d]
        if len(pozycje) == 1:
            tekst = f"BRAK: {pozycje[0][1]} ({etykieta})"
            if daty:
                tekst += f", POKAZUJE {daty[0].day:02d}.{daty[0].month:02d}"
        else:
            nazwa = {"STOPA": "STOPY", "PASEK": "NOTOWANIA"}.get(kategoria, kategoria)
            tekst = f"BRAK: {nazwa} X{len(pozycje)} ({etykieta})"
            if daty:
                tekst += ", POKAZUJE OSTATNIE"
        wynik.append({"poziom": "awaria", "tekst": tekst, "kody": [kod for kod, _, _ in pozycje]})
    return wynik


def zloz(pob: Pobieracz, ustawienia=None):
    """(słownik dane.json, Wynik z awariami i uwagami)."""
    ustawienia = ustawienia or json.loads((KATALOG / "ustawienia.json").read_text(encoding="utf-8"))
    reczne = json.loads((KATALOG / "stopy_override.json").read_text(encoding="utf-8"))["stopy"]
    wynik = Wynik()
    wynik.uwagi += pob.stan.uwagi
    if pob.stan.pusty_po_uszkodzeniu:
        wynik.awarie.append(("STAN", "STAN_AUTOMATU", "AUTOMAT", "PAMIEC AUTOMATU", None))
    kopia = pob.stan.dane.get("kopia_prywatna")
    if kopia:
        # Tablica czyta prywatną kopię: gdy zapis zawiedzie, dostaje stary plik (audyt 12.2026, B11).
        wynik.awarie.append(("KOPIA", "KOPIA_PRYWATNA", "GITHUB", "KOPIA PRYWATNA", None))
        wynik.uwagi.append(f"kopia w prywatnym repo nie powiodła się od {kopia.get('blad_od')}")
    lista_stop = stopy(pob, wynik, reczne)
    lista_10y = rentownosci(pob, wynik)
    notowania = pasek(pob, wynik)
    gieldy, fazy, bledy = kalendarz(pob.teraz, GODZIN_KALENDARZA)
    wynik.uwagi += ["kalendarz: " + b for b in bledy]
    if "PL" not in gieldy:
        wynik.awarie.append(("KALENDARZ", "KALENDARZ_GPW", "XWAR", "KALENDARZ GPW", None))
    pogoda, tle, voyager = niebo_i_orbita(pob, wynik, ustawienia)

    dane = {
        "wersja": 2,
        "mock": False,
        "wygenerowano_utc": pob.teraz.strftime(CZAS),
        "stopy": lista_stop,
        "rentownosci_10y": lista_10y,
        "pasek": notowania,
        "gieldy": [{"kod": k, "sesje_utc": v} for k, v in gieldy.items()],
        "gpw_fazy_utc": fazy,
        "pogoda": pogoda,
        "ostrzezenia": ostrzezenia(wynik.awarie),
    }
    kwarantanna = pozycje_w_kwarantannie(pob.stan)
    if kwarantanna:
        dane["kwarantanna"] = kwarantanna
    kontrola = kontrola_serii(wynik)
    if kontrola:
        dane["kontrola_serii"] = kontrola
    if tle:
        dane["iss_tle"] = tle
    if voyager:
        dane["voyager1"] = voyager
    return dane, wynik


def na_tekst(dane):
    """Zwarty JSON, jedna pozycja listy na linię."""
    zwarty = lambda x: json.dumps(x, ensure_ascii=False, separators=(",", ":"), allow_nan=False)
    czesci = []
    for klucz, v in dane.items():
        if isinstance(v, list) and v:
            czesci.append(zwarty(klucz) + ":[\n" + ",\n".join(zwarty(e) for e in v) + "\n]")
        else:
            czesci.append(zwarty(klucz) + ":" + zwarty(v))
    return "{\n" + ",\n".join(czesci) + "\n}\n"
