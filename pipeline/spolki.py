"""Automat ekranow SPOLKI: pipeline liczacy spolki.json (WIG20 i MAG 7). Format: docs/03_dane.md, "Format spolki.json".

    python -m pipeline.spolki --stan build/spolki --wyjscie build/spolki/spolki.json
    python -m pipeline.spolki --stan build/spolki --czy-potrzebne     (zapis do GITHUB_OUTPUT: potrzebne=true/false)
    python -m pipeline.spolki --stan build/spolki --seed               (jednorazowo: historia i ATH z Yahoo + kontrola dat szczytow w GPW)
    python -m pipeline --spolki ...                                    (to samo przez glowny punkt wejscia)

Zrodla: archiwum notowan GPW (XLS, glowne dla spolek GPW), Yahoo (M7 oraz zapas dla GPW), GPW Benchmark ajaxPortfolio
(sklad i wagi), liczba akcji M7 z recznego YAML (pipeline/dane_ref/m7_akcje.yaml). Pamiec (historia, ATH) lezy w
spolki_stan.json w KATALOGU PRYWATNYM (build/spolki, gałąź `spolki` prywatnego repo, tools/prywatne_spolki.py), nigdy
w build/stan (gałąź `dane` jest publiczna) ani na Pages. Dzienniki przebiegow sa publiczne: raport i adnotacje nie
zawieraja zadnych kursow ani zmian, tylko skroty spolek i opisy bledow.
"""
import argparse
import json
import os
import sys
from datetime import date, datetime, timedelta, timezone
from pathlib import Path

from . import pomiar_gpw, swiezosc
from .serie import miesiac_wstecz
from .siec import BladZrodla, Nagrywanie, Odtwarzanie, Siec
from .skladanie import KWARANTANNA
from .spolki_zrodla import NiePublikowane, pobierz_archiwum, pobierz_portfel, pobierz_yahoo
from .zrodla import rynki

KORZEN = Path(__file__).resolve().parent
CZAS = "%Y-%m-%dT%H:%M:%SZ"
MAPA = json.loads((KORZEN / "dane_ref" / "wig20_mapa.json").read_text(encoding="utf-8"))
PARAMETRY = json.loads((KORZEN / "opoznienia_publikacji.json").read_text(encoding="utf-8"))["spolki"]
YAML_M7 = KORZEN / "dane_ref" / "m7_akcje.yaml"

LIMIT_SKOKU_PROC = 60          # dzienny skok skorygowanej ceny powyzej tego to kwarantanna (wzorzec LIMITY_SKOKU, N2)
ZAMROZENIE_SESJI = 2           # tyle kolejnych sesji z zerowa aktywnoscia to seria zamrozona
HISTORIA_DNI = 420             # tyle dni swiec w pamieci (Y to 12 miesiecy)
MAX_BAZA_DNI = 5               # baza zmiany starsza od granicy o wiecej dni: B/D
M7_MAX_WIEK_DNI = 100
MAX_ZALEGLYCH_SESJI = 10
BUDZET_B = 8 * 1024            # cel rozmiaru spolki.json (docs/03_dane.md)
NAZWA_STANU = "spolki_stan.json"


# ---------- YAML z liczba akcji ----------
def czytaj_m7(tekst):
    """Waski czytnik pliku m7_akcje.yaml: {"data": date|None, "akcje_mln": {ticker: float|None},
    "stan_na": {ticker: date|None}}. "data" (data wpisu) jest informacyjna, wiek liczy sie od "stan_na" (as of z okladki)."""
    wynik, sekcja = {"data": None, "akcje_mln": {}, "stan_na": {}}, None
    akcje = wynik["akcje_mln"]
    for nr, linia in enumerate(tekst.splitlines(), 1):
        surowa = linia.split("#", 1)[0].rstrip()
        if not surowa.strip():
            continue
        klucz, dwukropek, wartosc = surowa.strip().partition(":")
        if not dwukropek:
            raise ValueError(f"m7_akcje.yaml, linia {nr}: brak dwukropka")
        wartosc = wartosc.strip().strip('"')
        puste = wartosc in ("", "null", "~")
        if not linia.startswith(" "):
            sekcja = klucz if klucz in ("akcje_mln", "stan_na") else None
            if klucz == "data_aktualizacji":
                wynik["data"] = None if puste else date.fromisoformat(wartosc)
        elif sekcja == "akcje_mln":
            akcje[klucz] = None if puste else float(wartosc)
        elif sekcja == "stan_na":
            wynik["stan_na"][klucz] = None if puste else date.fromisoformat(wartosc)
    return wynik


def ostrzezenia_m7(m7, teraz):
    uwagi = []
    stan_na = m7.get("stan_na", {})
    bez_daty = [t for t in MAPA["m7"] if not stan_na.get(t)]
    if bez_daty:
        uwagi.append("M7: brak stan_na (as of z okladki) dla " + " ".join(bez_daty))
    daty = [(stan_na[t], t) for t in MAPA["m7"] if stan_na.get(t)]
    if daty:
        najstarsza, ticker = min(daty)
        if (teraz.date() - najstarsza).days > M7_MAX_WIEK_DNI:
            uwagi.append(f"M7: akcje {ticker} ze stanu {najstarsza.isoformat()} starsze niz {M7_MAX_WIEK_DNI} dni, nowy 10-Q")
    brak = [t for t in MAPA["m7"] if not m7["akcje_mln"].get(t)]
    if brak:
        uwagi.append("M7: brak liczby akcji dla " + " ".join(brak) + ", kapitalizacja B/D")
    return uwagi


# ---------- pamiec ----------
def pusty_stan():
    return {"wersja": 1, "serie": {}, "ath": {}, "dyw": {}, "zam": {}, "sklad": None, "gpw_sesja": None,
            "us_sesja": None, "proby": {}, "kwarantanna": {}, "seed_dnia": {}}


def wczytaj_stan(katalog):
    plik = Path(katalog) / NAZWA_STANU
    uwagi = []
    if not plik.exists():
        return pusty_stan(), uwagi
    try:
        stan = json.loads(plik.read_text(encoding="utf-8"))
        if stan.get("wersja") != 1:
            raise ValueError("wersja")
        for k, v in pusty_stan().items():
            stan.setdefault(k, v)
        return stan, uwagi
    except (ValueError, OSError, AttributeError) as e:
        uwagi.append(f"uszkodzony {NAZWA_STANU} ({type(e).__name__}): start od pustego stanu, pelny seed z Yahoo")
        return pusty_stan(), uwagi


def zapisz_stan(katalog, stan):
    katalog = Path(katalog)
    katalog.mkdir(parents=True, exist_ok=True)
    tymczasowy = katalog / (NAZWA_STANU + ".tmp")
    tymczasowy.write_text(json.dumps(stan, ensure_ascii=False, separators=(",", ":"), sort_keys=True) + "\n",
                          encoding="utf-8", newline="\n")
    tymczasowy.replace(katalog / NAZWA_STANU)


def bar_d(b):
    return date.fromisoformat(b[0])


# ---------- walidacja i seria ----------
def czysc_zamrozone(seria):
    """(seria bez zamrozonych odcinkow, zamrozona_na_koncu, od_kiedy, ile_sesji). Odcinek to ZAMROZENIE_SESJI i wiecej
    kolejnych swiec z zerowa aktywnoscia (wolumen 0 albo obrot 0); pojedyncze zero (zawieszenie) zostaje."""
    wynik, bieg, na_koncu, od, ile = [], [], False, None, 0
    for i, b in enumerate(seria + [None]):
        if b is not None and b[3] == 0:
            bieg.append(b)
            continue
        if len(bieg) >= ZAMROZENIE_SESJI:
            if b is None:
                na_koncu, od, ile = True, bieg[0][0], len(bieg)
        else:
            wynik += bieg
        bieg = []
        if b is not None:
            wynik.append(b)
    return wynik, na_koncu, od, ile


def _baza(seria, granica):
    """Ostatnia swieca nie pozniejsza niz granica, nie starsza od niej o wiecej niz MAX_BAZA_DNI; inaczej None."""
    wynik = None
    for b in seria:
        if bar_d(b) > granica:
            break
        wynik = b
    if wynik is None or (granica - bar_d(wynik)).days > MAX_BAZA_DNI:
        return None
    return wynik


def rok_wstecz(d):
    return date(d.year - 1, d.month, 28 if (d.month, d.day) == (2, 29) else d.day)


def zmiany(pary, poprzednia_sesja=None):
    """{"Y","M","W","D"} w procentach z listy [(data, wartosc)]; None = B/D. D od poprzedniej sesji (z kalendarza, gdy
    podany), W 7 dni, M miesiac, Y 12 miesiecy; baza starsza od granicy o wiecej niz MAX_BAZA_DNI to B/D."""
    wynik = {"Y": None, "M": None, "W": None, "D": None}
    if not pary:
        return wynik
    d0, v0 = pary[-1]
    gotowe = [(d.isoformat(), 0, v) for d, v in pary]
    zmiana = lambda baza: None if baza is None or baza[2] <= 0 else (v0 / baza[2] - 1) * 100
    for klucz, granica in (("Y", rok_wstecz(d0)), ("M", miesiac_wstecz(d0)), ("W", d0 - timedelta(days=7))):
        wynik[klucz] = zmiana(_baza(gotowe, granica))
    if len(pary) >= 2:
        d1 = pary[-2][0]
        if (d0 - d1).days <= MAX_BAZA_DNI and (poprzednia_sesja is None or poprzednia_sesja(d0) == d1):
            wynik["D"] = zmiana(gotowe[-2])
    return wynik


def dolacz(stan, t, d, close, ret, akt, teraz, zm_zrodla=False):
    """Dodaje swiece (data, kurs nominalny, skorygowany zwrot dzienny `ret` albo None = z kursow) do serii t.
    Zwraca "ok", "kwarantanna" albo "stare". Skok skorygowanej ceny ponad LIMIT_SKOKU_PROC to kwarantanna (jak
    LIMITY_SKOKU w skladanie.py): swieca nie wchodzi do serii, a po dobie tej samej wartosci uznajemy ja za prawdziwa."""
    seria = stan["serie"].setdefault(t, [])
    if seria and bar_d(seria[-1]) > d:
        return "stare"  # zalegla sesja starsza niz ostatnia swieca: nie przepisujemy lancucha
    seria[:] = [b for b in seria if bar_d(b) != d]
    poprzednie = [b for b in seria if bar_d(b) < d]
    if not poprzednie:
        seria.append([d.isoformat(), close, close, akt])
        seria.sort(key=lambda b: b[0])
        return "ok"
    p = poprzednie[-1]
    nominalny = close / p[1] - 1
    zwrot = nominalny if ret is None else ret
    kw = stan["kwarantanna"].get(t)
    if abs(zwrot) * 100 > LIMIT_SKOKU_PROC:
        teraz_s = teraz.strftime(CZAS)
        if kw and abs(kw["wartosc"] / close - 1) < 0.02 and \
                teraz - datetime.strptime(kw["od"], CZAS).replace(tzinfo=timezone.utc) >= KWARANTANNA:
            del stan["kwarantanna"][t]  # ta sama wartosc ponad dobe: prawdziwa zmiana
        else:
            if not kw or abs(kw["wartosc"] / close - 1) >= 0.02:
                stan["kwarantanna"][t] = {"od": teraz_s, "wartosc": close}
            return "kwarantanna"
    else:
        stan["kwarantanna"].pop(t, None)
        if ret is not None and abs(nominalny - ret) > max(0.003, 0.02 * abs(ret)) and abs(nominalny) <= 0.30:
            _dopisz_dyw(stan, t, d)
    seria.append([d.isoformat(), close, p[2] * (1 + zwrot), akt])
    seria.sort(key=lambda b: b[0])
    _przytnij(stan, t)
    _ath(stan, t)
    return "ok"


def _dopisz_dyw(stan, t, d):
    lista = stan["dyw"].setdefault(t, [])
    if d.isoformat() not in lista:
        lista.append(d.isoformat())
        del lista[:-12]


def _przytnij(stan, t):
    seria = stan["serie"][t]
    granica = (bar_d(seria[-1]) - timedelta(days=HISTORIA_DNI)).isoformat()
    seria[:] = [b for b in seria if b[0] >= granica]


def _ath(stan, t):
    ath = stan["ath"].get(t)
    if ath is not None and stan["serie"][t][-1][2] > ath["v"]:
        b = stan["serie"][t][-1]
        stan["ath"][t] = {"v": b[2], "d": b[0], "k": ath.get("k", "brak")}


def akt_z_archiwum(w):
    return w["wolumen"] if w["wolumen"] is not None else w["obrot"]


def dolacz_yahoo(stan, t, dane, teraz, od=None):
    """Dolacza swiece Yahoo nowsze niz ostatnia w pamieci (lub od daty `od`). Zwrot dzienny z adjclose (skorygowany o
    dywidendy i splity), a bez niego z kursow i zdarzen splitu. Zwraca liczbe dodanych i liste statusow."""
    bary = dane["bary"]
    for d in dane["dyw"][-12:]:
        _dopisz_dyw(stan, t, d)
    splity = {d: n / m for d, n, m in dane["splity"]}
    seria = stan["serie"].get(t) or []
    ostatnia = bar_d(seria[-1]) if seria else None
    wyniki = []
    for i, (d, c, a, v) in enumerate(bary):
        if (od is None and ostatnia is not None and d <= ostatnia) or (od is not None and d < od) or i == 0:
            continue
        _, pc, pa, _ = bary[i - 1]
        if a and pa:
            ret = a / pa - 1
        else:
            ret = c * splity.get(d, 1.0) / pc - 1
        wyniki.append(dolacz(stan, t, d, c, ret, v, teraz))
    return wyniki


def seed_instrumentu(stan, t, dane, teraz):
    """Historia i ATH z pelnego pobrania Yahoo (jednorazowo). ATH to najwyzszy skorygowany kurs bez swiec odstajacych
    (rynki.bez_odstajacych) i bez zamrozonych odcinkow."""
    bary = [[d.isoformat(), c, a if a else c, v] for d, c, a, v in dane["bary"]]
    czyste, _, _, _ = czysc_zamrozone(bary)
    if not czyste:
        raise BladZrodla(f"seed {t}: pusta seria")
    najw_v, najw_d = rynki.najwyzsza([(bar_d(b), b[2]) for b in czyste])
    stan["ath"][t] = {"v": najw_v, "d": najw_d.isoformat(), "k": "brak"}
    stan["serie"][t] = bary
    _przytnij(stan, t)
    stan["dyw"][t] = []
    for d in dane["dyw"][-12:]:
        _dopisz_dyw(stan, t, d)
    stan["kwarantanna"].pop(t, None)


def kontrola_szczytow(siec, stan, dane_seed, symbole_gpw, teraz):
    """Dla kazdej spolki GPW sprawdza date szczytu w archiwum GPW (jedno zapytanie na date, 1/s): zamkniecie z archiwum
    ma zgadzac sie z Yahoo do 1,5% (albo roznic sie o rzeczywisty ratio splitu z events). Zwrot: lista uwag.
    Niezgodnosc: ATH tej spolki B/D (k = "zle"), brak odpowiedzi: k = "brak" (wartosc zostaje, uwaga)."""
    uwagi, po_datach = [], {}
    for t in symbole_gpw:
        a = stan["ath"].get(t)
        if a:
            po_datach.setdefault(a["d"], []).append(t)
    for d_iso, lista in sorted(po_datach.items()):
        try:
            arch = pobierz_archiwum(siec, date.fromisoformat(d_iso))
        except BladZrodla as e:
            uwagi.append(f"seed: brak kontroli szczytu w archiwum GPW za {d_iso} ({', '.join(lista)}): {str(e)[:80]}")
            continue
        for t in lista:
            w = _wiersz_archiwum(arch["wiersze"], t)
            yahoo_close = next((b[1] for b in dane_seed[t]["bary"] if b[0].isoformat() == d_iso), None)
            if w is None or yahoo_close is None:
                uwagi.append(f"seed: {t} bez wiersza w archiwum GPW za {d_iso}, szczyt niezweryfikowany")
                continue
            iloraz = w["zamkniecie"] / yahoo_close
            splity = [n / m for d, n, m in dane_seed[t]["splity"] if d.isoformat() > d_iso]
            dopuszczalne = [1.0] + splity
            if any(abs(iloraz / s - 1) <= 0.015 for s in dopuszczalne):
                stan["ath"][t]["k"] = "ok"
            else:
                stan["ath"][t]["k"] = "zle"
                uwagi.append(f"seed: szczyt {t} z {d_iso} NIE zgadza sie z archiwum GPW, ATH tej spolki B/D")
    return uwagi


def _norm(s):
    from .spolki_zrodla import _norm as n
    return n(s)


def _wiersz_archiwum(wiersze, t, isin_do_t=None):
    """Wiersz archiwum dla skrotu t: po ISIN (mapa), a gdy arkusz nie ma ISIN, po nazwie lub aliasie."""
    for isin, m in MAPA["spolki"].items():
        if m["t"] != t:
            continue
        nazwy = {_norm(n) for n in m["nazwy"]}
        for w in wiersze:
            if w["isin"] == isin or _norm(w["nazwa"]) in nazwy:
                return w
    return None


# ---------- kalendarz i swiezosc ----------
def oczekiwana_sesja(nazwa, teraz, lag_min):
    """Ostatnia sesja, ktorej zamkniecie plus opoznienie publikacji juz minelo: (data, chwila publikacji)."""
    wynik = None
    for d, _, zamkniecie in swiezosc.dni_sesji(nazwa, teraz.date()):
        pub = zamkniecie + timedelta(minutes=lag_min)
        if pub <= teraz:
            wynik = (d, pub)
    return wynik


def poprzednia_sesja_fn(nazwa):
    def f(d):
        dni = [x[0] for x in swiezosc.dni_sesji(nazwa, d)]
        wczesniejsze = [x for x in dni if x < d]
        return wczesniejsze[-1] if wczesniejsze else None
    return f


def terminy(nazwa, data_sesji, lag_min):
    """(kurs_utc, szara_od, zolta_od) jako napisy UTC: czas zamkniecia sesji kursu i chwile publikacji dwoch kolejnych
    sesji (reguła jak na Notowaniach: dni bez sesji nie postarzaja)."""
    dni = swiezosc.dni_sesji(nazwa, data_sesji)
    i = swiezosc._indeks(dni, data_sesji)
    z = lambda x: x.strftime(CZAS)
    lag = timedelta(minutes=lag_min)
    if i is None:
        return None, None, None
    kurs = z(dni[i][2])
    szara = z(dni[i + 1][2] + lag) if i + 1 < len(dni) else None
    zolta = z(dni[i + 2][2] + lag) if i + 2 < len(dni) else None
    return kurs, szara, zolta


# ---------- skladanie pozycji ----------
def zaokr(x, n=2):
    if x is None:
        return None
    r = round(x, n)
    return int(r) if r == int(r) and abs(r) < 1e9 else r


def pozycja(stan, t, gielda, lag_min):
    """(slownik pozycji bez wagi, zamrozona, uwagi). Zamrozona seria na koncu: kurs ostatniej waznej swiecy (z jej
    prawdziwa data, wiec zolty), zmiany i ATH B/D."""
    seria = stan["serie"].get(t) or []
    czyste, zamrozona, od, ile = czysc_zamrozone(seria)
    uwagi = []
    p = {"t": t, "kurs": None, "kurs_utc": None, "szara_od_utc": None, "zolta_od_utc": None,
         "zm": {"Y": None, "M": None, "W": None, "D": None}, "ath": None}
    if not czyste:
        return p, zamrozona, uwagi
    b = czyste[-1]
    p["kurs"] = zaokr(b[1], 4)
    p["kurs_utc"], p["szara_od_utc"], p["zolta_od_utc"] = terminy(gielda, bar_d(b), lag_min)
    ath = stan["ath"].get(t)
    if not zamrozona:
        z = zmiany([(bar_d(x), x[2]) for x in czyste], poprzednia_sesja_fn(gielda))
        p["zm"] = {k: zaokr(v) for k, v in z.items()}
        if ath and ath.get("k") != "zle":
            p["ath"] = zaokr(min(0.0, (b[2] / ath["v"] - 1) * 100))
        if b[0] in stan["dyw"].get(t, []):
            p["dyw"] = True
    else:
        uwagi.append(f"{t}: seria zamrozona od {od} ({ile} sesji bez obrotu)")
    if zamrozona or stan["zam"].get(t) == b[0]:
        p["zam"] = True
    return p, zamrozona, uwagi


def zloz_tracker(seria_par, poprzednia=None):
    return {k: zaokr(v) for k, v in zmiany(seria_par, poprzednia).items()}


# ---------- plan ----------
def lag_gpw(stan):
    """Opoznienie publikacji archiwum GPW po zamknieciu (min): pomiar z pamieci (pipeline/pomiar_gpw.py), a gdy go nie
    ma albo jest poza 0-240 min, zalozenie z opoznienia_publikacji.json."""
    return pomiar_gpw.lag_gpw(stan, PARAMETRY["gpw_publikacja_po_zamknieciu_min"])


def plan_pobran(teraz, stan, seed=False):
    """{"gpw": (data_sesji, publikacja) | None, "us": ...}: segmenty do pobrania teraz. Segment jest do zrobienia, gdy
    ostatnia przetworzona sesja jest starsza niz oczekiwana, minal odstep ponowien i nie wyczerpano prob na sesje."""
    wynik = {}
    for seg, nazwa, lag in (("gpw", "XWAR", lag_gpw(stan)),
                            ("us", "XNYS", PARAMETRY["us_publikacja_po_zamknieciu_min"])):
        oczek = oczekiwana_sesja(nazwa, teraz, lag)
        if oczek is None:
            continue
        zrobiona = stan.get(seg + "_sesja")
        if not seed and zrobiona is not None and zrobiona >= oczek[0].isoformat():
            continue
        pr = stan["proby"].get(seg) or {}
        if not seed and pr.get("sesja") == oczek[0].isoformat():
            ost = datetime.strptime(pr["ost"], CZAS).replace(tzinfo=timezone.utc)
            if pr["n"] >= PARAMETRY["max_prob_na_sesje"] or teraz - ost < timedelta(minutes=PARAMETRY["ponowienie_min"] - 1):
                continue
        wynik[seg] = oczek
    return wynik


def zapisz_probe(stan, seg, sesja, teraz):
    pr = stan["proby"].get(seg) or {}
    n = pr["n"] + 1 if pr.get("sesja") == sesja.isoformat() else 1
    stan["proby"][seg] = {"sesja": sesja.isoformat(), "n": n, "ost": teraz.strftime(CZAS)}


# ---------- sklad WIG20 ----------
def sklad_wig20(siec, stan, teraz, uwagi):
    """Lista {"isin","t","waga"|None} (kolejnosc z ajaxPortfolio). Przy bledzie ostatni zapamietany sklad, a bez niego
    domyslne 20 spolek z mapy bez wag."""
    try:
        portfel = pobierz_portfel(siec)
        sklad = []
        for p in portfel["pozycje"]:
            m = MAPA["spolki"].get(p["isin"])
            if m is None:
                uwagi.append(f"sklad WIG20: {p['nazwa']} ({p['isin']}) spoza mapy, dopisz w pipeline/dane_ref/wig20_mapa.json")
                continue
            sklad.append({"isin": p["isin"], "t": m["t"], "waga": p["waga"]})
        stan["sklad"] = {"data": teraz.strftime(CZAS), "pozycje": sklad}
        return sklad
    except BladZrodla as e:
        uwagi.append(f"sklad WIG20: {str(e)[:100]}; uzywam ostatniego zapamietanego")
    if stan.get("sklad"):
        return stan["sklad"]["pozycje"]
    return [{"isin": i, "t": m["t"], "waga": None} for i, m in MAPA["spolki"].items()]


# ---------- GPW i USA ----------
def seed_wszystkiego(siec, stan, teraz, tickery_gpw, tickery_us, uwagi, dziennik):
    """Historia i ATH z Yahoo dla wszystkich podanych (jednorazowo) i kontrola dat szczytow GPW w archiwum."""
    dane, symbol = {}, {m["t"]: m["yahoo"] for m in MAPA["spolki"].values()}
    symbol.update({t: t for t in tickery_us})
    for t in list(tickery_gpw) + list(tickery_us):
        try:
            dane[t] = pobierz_yahoo(siec, symbol[t], teraz.date(), calosc=True)
            seed_instrumentu(stan, t, dane[t], teraz)
            stan["seed_dnia"][t] = teraz.date().isoformat()
            dziennik.append(f"seed {t}: ok")
        except BladZrodla as e:
            uwagi.append(f"seed {t}: {str(e)[:100]}")
    gpw = [t for t in tickery_gpw if t in dane]
    if gpw:
        uwagi += kontrola_szczytow(siec, stan, dane, gpw, teraz)


def segment_gpw(siec, stan, teraz, oczek, tickery, uwagi, dziennik):
    """Dolacza sesje GPW z archiwum (wszystkie brakujace do oczekiwanej), a po terminie zapasowym albo przy twardym
    bledzie archiwum bierze Yahoo .WA. Zwraca True, gdy kazda spolka ma swiece z oczekiwanej sesji."""
    sesja, publikacja = oczek
    zrobione, blad_archiwum, twardy = {}, None, False
    ostatnia = stan.get("gpw_sesja")
    dni = [d for d, _, _ in swiezosc.dni_sesji("XWAR", teraz.date())
           if (ostatnia is None or d.isoformat() > ostatnia) and d <= sesja][-MAX_ZALEGLYCH_SESJI:]
    arch_ok = {}
    for d in dni:
        try:
            arch = pobierz_archiwum(siec, d)
        except NiePublikowane as e:
            blad_archiwum = str(e)
            break
        except BladZrodla as e:
            blad_archiwum, twardy = str(e), True
            break
        arch_ok[d] = arch
        for t in tickery:
            w = _wiersz_archiwum(arch["wiersze"], t)
            if w is None:
                continue
            ret = w["zmiana"] / 100 if w["zmiana"] is not None else None
            st = dolacz(stan, t, d, w["zamkniecie"], ret, akt_z_archiwum(w), teraz)
            if st == "kwarantanna":
                uwagi.append(f"{t}: skok powyzej {LIMIT_SKOKU_PROC}% w {d.isoformat()}, kwarantanna (zostaje ostatnia dobra wartosc)")
            zrobione.setdefault(d, set()).add(t)
        dziennik.append(f"archiwum GPW {d.isoformat()}: ok")
    if blad_archiwum:
        dziennik.append("archiwum GPW: " + blad_archiwum[:120])
    ma_swieca = lambda t: bool(stan["serie"].get(t)) and bar_d(stan["serie"][t][-1]) >= sesja
    zapas_od = publikacja + timedelta(minutes=PARAMETRY["gpw_zapas_po_min"])
    # Zamrozona seria w archiwum: sprawdz zapas (Yahoo), moze pokazywac aktywny obrot.
    zamrozone = [t for t in tickery if stan["serie"].get(t) and czysc_zamrozone(stan["serie"][t])[1]]
    potrzebny_zapas = [t for t in tickery if not ma_swieca(t)] if (twardy or teraz >= zapas_od) else []
    for t in sorted(set(potrzebny_zapas) | set(zamrozone)):
        symbol = next(m["yahoo"] for m in MAPA["spolki"].values() if m["t"] == t)
        try:
            dane = pobierz_yahoo(siec, symbol, teraz.date())
        except BladZrodla as e:
            uwagi.append(f"{t}: zapas Yahoo nie odpowiada ({str(e)[:60]})")
            continue
        if t in zamrozone:
            stan["zam"][t] = sesja.isoformat()
            ogon = dane["bary"][-ZAMROZENIE_SESJI:]
            if all(b[3] == 0 for b in ogon):
                continue  # Yahoo tez zamrozony: zostaje B/D
            seria = stan["serie"][t]
            czyste, _, od, _ = czysc_zamrozone(seria)
            granica = bar_d(czyste[-1]) if czyste else None
            seria[:] = [b for b in seria if granica and bar_d(b) <= granica]
        wyniki = dolacz_yahoo(stan, t, dane, teraz)
        dziennik.append(f"{t}: zapas Yahoo ({len(wyniki)} swiec)")
        stan.setdefault("zapas", {})[t] = sesja.isoformat()
        if "kwarantanna" in wyniki:
            uwagi.append(f"{t}: skok powyzej {LIMIT_SKOKU_PROC}% (Yahoo), kwarantanna")
    return all(ma_swieca(t) for t in tickery)


def segment_us(siec, stan, teraz, oczek, tickery, uwagi, dziennik):
    sesja = oczek[0]
    ok = True
    for t in tickery:
        seria = stan["serie"].get(t)
        if seria and bar_d(seria[-1]) >= sesja:
            continue
        try:
            dane = pobierz_yahoo(siec, t, teraz.date())
        except BladZrodla as e:
            uwagi.append(f"{t}: Yahoo {str(e)[:70]}")
            ok = False
            continue
        dane["bary"] = [b for b in dane["bary"] if b[0] <= sesja]
        if not dane["bary"]:
            ok = False
            continue
        for st in dolacz_yahoo(stan, t, dane, teraz):
            if st == "kwarantanna":
                uwagi.append(f"{t}: skok powyzej {LIMIT_SKOKU_PROC}%, kwarantanna (zostaje ostatnia dobra wartosc)")
        ok = ok and bool(stan["serie"].get(t)) and bar_d(stan["serie"][t][-1]) >= sesja
    return ok


# ---------- plik wynikowy ----------
def zloz_plik(stan, teraz, sklad, m7, tracker_wig, uwagi, zrodlo_opis):
    lag_g, lag_us = lag_gpw(stan), PARAMETRY["us_publikacja_po_zamknieciu_min"]
    wag = {s["t"]: s["waga"] for s in sklad}
    wig = []
    for s in sklad:
        p, _, u = pozycja(stan, s["t"], "XWAR", lag_g)
        uwagi += u
        p["waga"] = zaokr(s["waga"], 2)
        wig.append(p)
    wig.sort(key=lambda p: -(p["waga"] if p["waga"] is not None else -1))
    akcje, kap_pary, ceny = [], {}, {}
    for t in MAPA["m7"]:
        p, _, u = pozycja(stan, t, "XNYS", lag_us)
        uwagi += u
        akcje_t = m7["akcje_mln"].get(t)
        kap = p["kurs"] * akcje_t / 1e6 if p["kurs"] is not None and akcje_t else None  # mln akcji x USD -> BLN (1e12)
        p["kap_bln"] = zaokr(kap, 2)
        akcje.append(p)
    akcje.sort(key=lambda p: -(p["kap_bln"] if p["kap_bln"] is not None else -1))
    kap_sum = sum(p["kap_bln"] for p in akcje if p["kap_bln"] is not None) if all(p["kap_bln"] for p in akcje) else None
    tracker_m7 = {"Y": None, "M": None, "W": None, "D": None}
    if all(m7["akcje_mln"].get(t) for t in MAPA["m7"]):
        serie = {}
        for t in MAPA["m7"]:
            czyste = czysc_zamrozone(stan["serie"].get(t) or [])[0]
            serie[t] = {b[0]: b[2] for b in czyste}
        wspolne = sorted(set.intersection(*[set(s) for s in serie.values()])) if serie and all(serie.values()) else []
        if wspolne:
            kosz = [(date.fromisoformat(d), sum(serie[t][d] * m7["akcje_mln"][t] for t in MAPA["m7"])) for d in wspolne]
            tracker_m7 = zloz_tracker(kosz, poprzednia_sesja_fn("XNYS"))
    doc = {"wersja": 1, "mock": False, "zrodlo": zrodlo_opis, "wygenerowano_utc": teraz.strftime(CZAS),
           "wig20": {"zm": tracker_wig, "spolki": [_porzadek(p, "waga") for p in wig]},
           "m7": {"kap_bln": zaokr(kap_sum, 2), "zm": tracker_m7, "akcje": [_porzadek(p, "kap_bln") for p in akcje]}}
    if uwagi:
        doc["ostrz"] = [u[:70] for u in uwagi[:6]]
    return doc


def _porzadek(p, pole_wagi):
    """Kolejnosc pol jak w mocku; flagi dyw i zam tylko gdy prawdziwe."""
    kolejnosc = ["t", pole_wagi, "kurs", "kurs_utc", "szara_od_utc", "zolta_od_utc", "zm", "ath", "dyw", "zam"]
    return {k: p[k] for k in kolejnosc if k in p}


def na_tekst(doc):
    return json.dumps(doc, ensure_ascii=False, separators=(",", ":")) + "\n"


# ---------- przebieg ----------
def tracker_indeksu(siec, teraz, uwagi):
    try:
        szereg = rynki._gpw(siec, rynki.ISIN_GPW["WIG20"], teraz.date() - timedelta(days=400), teraz.date())
        return zloz_tracker([(d, v) for d, v in szereg], poprzednia_sesja_fn("XWAR"))
    except BladZrodla as e:
        uwagi.append(f"tracker WIG20 (GPW Benchmark): {str(e)[:70]}, B/D")
        return {"Y": None, "M": None, "W": None, "D": None}


def uruchom(siec, teraz, katalog, wyjscie=None, seed=False, m7_tekst=None):
    """Jeden przebieg. Zwraca (kod, doc|None, uwagi, dziennik). Kod 0: ok (takze "nic do zrobienia" i "dane jeszcze
    nie przyszly"); 2: nie udalo sie zlozyc pliku."""
    stan, uwagi = wczytaj_stan(katalog)
    dziennik = []
    m7 = czytaj_m7(m7_tekst if m7_tekst is not None else YAML_M7.read_text(encoding="utf-8"))
    uwagi_m7 = ostrzezenia_m7(m7, teraz)
    # Pomiar godziny publikacji archiwum: tylko w oknie z opoznienia_publikacji.json, poza nim nic nie robi.
    zmiana_pomiaru = pomiar_gpw.probuj(teraz, stan, lambda d: pobierz_archiwum(siec, d), dziennik)
    pusty = not stan["serie"]
    plan = plan_pobran(teraz, stan, seed or pusty)
    plik_istnieje = wyjscie is not None and Path(wyjscie).exists()
    if not plan and plik_istnieje and not seed:
        dziennik.append("nic do pobrania")
        if zmiana_pomiaru:
            zapisz_stan(katalog, stan)
        return 0, None, uwagi, dziennik
    sklad = sklad_wig20(siec, stan, teraz, uwagi)
    tickery_gpw = [s["t"] for s in sklad]
    tickery_us = MAPA["m7"]
    do_seedu = list(tickery_gpw) + list(tickery_us) if seed else []
    for t in list(tickery_gpw) + list(tickery_us):  # spolka bez historii: seed raz dziennie
        if not stan["serie"].get(t) and stan["seed_dnia"].get(t) != teraz.date().isoformat() and t not in do_seedu:
            do_seedu.append(t)
    if do_seedu:
        seed_wszystkiego(siec, stan, teraz, [t for t in do_seedu if t in tickery_gpw],
                         [t for t in do_seedu if t in tickery_us], uwagi, dziennik)
    for seg, funkcja, tickery in (("gpw", segment_gpw, tickery_gpw), ("us", segment_us, tickery_us)):
        oczek = plan.get(seg)
        if oczek is None:
            continue
        zapisz_probe(stan, seg, oczek[0], teraz)
        if funkcja(siec, stan, teraz, oczek, tickery, uwagi, dziennik):
            stan[seg + "_sesja"] = oczek[0].isoformat()
        else:
            dziennik.append(f"{seg}: dane za {oczek[0].isoformat()} jeszcze niepelne, ponowie")
    tracker = tracker_indeksu(siec, teraz, uwagi)
    uwagi_pliku = uwagi + uwagi_m7
    opis = "GPW archiwum, Yahoo, GPW Benchmark" + (f"; zapas Yahoo: {' '.join(t for t, d in sorted(stan.get('zapas', {}).items()) if d >= (teraz - timedelta(days=4)).date().isoformat())}"
                                                   if any(d >= (teraz - timedelta(days=4)).date().isoformat() for d in stan.get("zapas", {}).values()) else "")
    doc = zloz_plik(stan, teraz, sklad, m7, tracker, uwagi_pliku, opis)
    tekst = na_tekst(doc)
    zapisz_stan(katalog, stan)
    if wyjscie:
        Path(wyjscie).parent.mkdir(parents=True, exist_ok=True)
        Path(wyjscie).write_text(tekst, encoding="utf-8", newline="\n")
    if len(tekst.encode("utf-8")) > BUDZET_B:
        uwagi.append(f"spolki.json ma {len(tekst.encode('utf-8'))} B, ponad budzet {BUDZET_B} B")
    return 0, doc, uwagi_pliku, dziennik


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--stan", default="build/spolki", help="katalog prywatnej pamieci (spolki_stan.json)")
    p.add_argument("--wyjscie", default=None, help="gdzie zapisac spolki.json (domyslnie STAN/spolki.json)")
    p.add_argument("--teraz", help="udawana chwila UTC, np. 2026-12-07T17:30:00Z")
    p.add_argument("--seed", action="store_true", help="jednorazowo: historia i ATH z Yahoo i kontrola 20 szczytow w archiwum GPW")
    p.add_argument("--czy-potrzebne", action="store_true", help="tylko sprawdz, czy cos jest do pobrania (potrzebne=true/false)")
    p.add_argument("--rozpoznaj-xls", metavar="PLIK", help="wypisz rozpoznane kolumny arkusza archiwum GPW i skoncz")
    p.add_argument("--raport", help="plik Markdown do dopisania raportu (bez kursow)")
    grupa = p.add_mutually_exclusive_group()
    grupa.add_argument("--nagraj")
    grupa.add_argument("--odtworz")
    a = p.parse_args(argv)
    teraz = (datetime.strptime(a.teraz, CZAS).replace(tzinfo=timezone.utc) if a.teraz
             else datetime.now(timezone.utc).replace(microsecond=0))
    if a.rozpoznaj_xls:
        from .spolki_zrodla import parsuj_archiwum_xls
        arch = parsuj_archiwum_xls(Path(a.rozpoznaj_xls).read_bytes())
        print(f"data {arch['data']}, wierszy {len(arch['wiersze'])}, aktywnosc {arch['ma_aktywnosc']}, zmiana {arch['ma_zmiane']}")
        return 0
    if a.czy_potrzebne:
        stan, _ = wczytaj_stan(a.stan)
        wyjscie = Path(a.wyjscie or Path(a.stan) / "spolki.json")
        potrzebne = (a.seed or not stan["serie"] or not wyjscie.exists() or bool(plan_pobran(teraz, stan))
                     or pomiar_gpw.czy_probowac(teraz, stan))
        tekst = "potrzebne=" + ("true" if potrzebne else "false")
        if os.environ.get("GITHUB_OUTPUT"):
            with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as f:
                f.write(tekst + "\n")
        print(tekst)
        return 0
    siec = Odtwarzanie(a.odtworz) if a.odtworz else Nagrywanie(a.nagraj, lambda adres, tekst: tekst) if a.nagraj else Siec()
    wyjscie = a.wyjscie or str(Path(a.stan) / "spolki.json")
    kod, doc, uwagi, dziennik = uruchom(siec, teraz, a.stan, wyjscie, a.seed)
    linie = [f"## Spolki {teraz.strftime(CZAS)}", ""] + [f"- {l}" for l in dziennik] + [""]
    linie += ["### Ostrzezenia", ""] + ([f"- {u}" for u in uwagi] or ["brak"])
    opis = "\n".join(linie) + "\n"
    if a.raport:
        with open(a.raport, "a", encoding="utf-8") as f:
            f.write(opis)
    for l in dziennik:
        if l.startswith(("WYNIK pomiaru", "DO RECZNEGO")):
            print("::notice title=Pomiar GPW::" + l)
    for u in uwagi:
        print("::warning title=Spolki::" + u.replace("%", "%25").replace("\n", "%0A"))
    print(opis)
    return kod


if __name__ == "__main__":
    sys.exit(main())
