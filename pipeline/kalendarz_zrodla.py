"""Zrodla terminow i wartosci dla kalendarza (docs/03_dane.md, "Automat kalendarza").

Kazde zrodlo ma czysty parser tekstu odpowiedzi (testy na fixturach, bez sieci) i cienka funkcje pobierajaca.
Szereg liczbowy ma jedna postac, zapisywana w pamieci automatu (JSON):

    {"punkty": {"2026-11": 1.5, ...}, "aktualizacja": "2026-12-04T13:30:00Z" | None,
     "aktualizacje": {"2026-11": "2026-12-04T13:30:00Z"}}

Klucze okresow: miesiac "RRRR-MM", kwartal "RRRR-Qn", dzien "RRRR-MM-DD". Zle odpowiedzi to BladZrodla (nigdy wyjatek
z tekstem odpowiedzi ani adresem z kluczem). Zrodla: FRED (API z kluczem FRED_API_KEY, bez klucza nie pytamy),
Eurostat (API statystyczne, bez klucza), ONS (JSON szeregow, bez klucza), GUS (BDL, bez klucza), iCal (BEA, BLS).
Zabezpieczen antybotowych nie obchodzimy: odmowa (403, 429) wstrzymuje zrodlo (pipeline/siec.py).
"""
import json
import os
import re
from datetime import date, datetime, timedelta, timezone
from zoneinfo import ZoneInfo

from .siec import BladZrodla
from .zrodla.wspolne import FRED_API

FRED_SERIES = "https://api.stlouisfed.org/fred/series"
EUROSTAT = "https://ec.europa.eu/eurostat/api/dissemination/statistics/1.0/data/"
ONS = "https://www.ons.gov.uk"
BDL = "https://bdl.stat.gov.pl/api/v1/data/by-variable/"
CZAS = "%Y-%m-%dT%H:%M:%SZ"

# Szeregi Eurostatu: nazwa w YAML -> (zbior danych, stale parametry). Kod geo "EA" to strefa euro w bieżącym skladzie;
# bezrobocie ma tylko kody skladu (EA21 od 2026, sprawdzone 5.12.2026).
EUROSTAT_SZEREGI = {
    "hicp": ("prc_hicp_minr", {"geo": "EA", "unit": "RCH_A", "coicop18": "TOTAL"}),
    "pkb": ("namq_10_gdp", {"geo": "EA", "unit": "CLV_PCH_PRE", "s_adj": "SCA", "na_item": "B1GQ"}),
    "bezrobocie": ("une_rt_m", {"geo": "EA21", "unit": "PC_ACT", "s_adj": "SA", "age": "TOTAL", "sex": "T"}),
}
# Szeregi ONS: nazwa w YAML -> sciezka szeregu (CPI r/r: D7G7 w MM23, PKB kw/kw: IHYQ w QNA).
ONS_SZEREGI = {
    "cpi": "/economy/inflationandpriceindices/timeseries/d7g7/mm23/data",
    "pkb": "/economy/grossdomesticproductgdp/timeseries/ihyq/qna/data",
}
MIESIACE_ONS = {m: i for i, m in enumerate(
    ["JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"], 1)}
STREFY_ICAL = {"US-Eastern": "America/New_York", "US/Eastern": "America/New_York", "Eastern": "America/New_York"}


def _liczba(tekst):
    try:
        x = float(str(tekst).strip().replace(",", "."))
    except (TypeError, ValueError):
        return None
    return x if x == x and abs(x) != float("inf") else None


def _iso(dt):
    return dt.astimezone(timezone.utc).strftime(CZAS)


def klucz_okresu(dzien, czestotliwosc):
    """Klucz okresu dla daty obserwacji: M "RRRR-MM", Q "RRRR-Qn", D "RRRR-MM-DD"."""
    if czestotliwosc == "D":
        return dzien.isoformat()
    if czestotliwosc == "Q":
        return f"{dzien.year}-Q{(dzien.month - 1) // 3 + 1}"
    return f"{dzien.year}-{dzien.month:02d}"


# ---------- FRED ----------

def czas_fred(tekst):
    """"2026-12-04 07:45:03-06" (pole last_updated FRED) na datetime UTC."""
    m = re.fullmatch(r"(\d{4}-\d\d-\d\d)[ T](\d\d:\d\d:\d\d)(?:([+-])(\d\d)(?::?(\d\d))?)?", str(tekst).strip())
    if not m:
        raise ValueError("czas")
    dt = datetime.strptime(f"{m.group(1)} {m.group(2)}", "%Y-%m-%d %H:%M:%S")
    odchylka = timedelta(hours=int(m.group(4) or 0), minutes=int(m.group(5) or 0))
    if m.group(3) == "-":
        odchylka = -odchylka
    return (dt - odchylka).replace(tzinfo=timezone.utc)


def fred_obserwacje(tekst, czestotliwosc):
    """Obserwacje FRED (JSON z API) na {klucz okresu: wartosc}. Brak wartosci (".") pomijamy."""
    try:
        obserwacje = json.loads(tekst)["observations"]
        punkty = {}
        for o in obserwacje:
            v = _liczba(o["value"])
            if v is not None:
                punkty[klucz_okresu(date.fromisoformat(o["date"]), czestotliwosc)] = v
    except (ValueError, KeyError, TypeError, AttributeError) as e:
        raise BladZrodla("FRED API: zla odpowiedz") from e
    return punkty


def fred_aktualizacja(tekst):
    """Pole last_updated odpowiedzi fred/series jako tekst UTC."""
    try:
        return _iso(czas_fred(json.loads(tekst)["seriess"][0]["last_updated"]))
    except (ValueError, KeyError, TypeError, IndexError, AttributeError) as e:
        raise BladZrodla("FRED API: zla odpowiedz (series)") from e


def klucz_fred():
    return os.environ.get("FRED_API_KEY", "").strip()


def fred_serie(siec, seria, czestotliwosc, od, z_aktualizacja=False):
    """Szereg z FRED przez API. Bez klucza w FRED_API_KEY: BladZrodla (orkiestrator sprawdza klucz wczesniej)."""
    klucz = klucz_fred()
    if not klucz:
        raise BladZrodla("FRED: brak klucza FRED_API_KEY")
    punkty = fred_obserwacje(siec.tekst(FRED_API, {"series_id": seria, "file_type": "json", "api_key": klucz,
                                                   "observation_start": od.isoformat()}), czestotliwosc)
    wynik = {"punkty": punkty, "aktualizacja": None, "aktualizacje": {}}
    if z_aktualizacja:
        wynik["aktualizacja"] = fred_aktualizacja(
            siec.tekst(FRED_SERIES, {"series_id": seria, "file_type": "json", "api_key": klucz}))
    return wynik


# ---------- Eurostat (JSON-stat 2.0) ----------

def eurostat_jsonstat(tekst):
    """Odpowiedz API statystycznego Eurostatu (jedna seria: wszystkie wymiary poza czasem maja rozmiar 1)."""
    try:
        d = json.loads(tekst)
        if "error" in d:
            raise BladZrodla("Eurostat: blad API")
        if d["class"] != "dataset":
            raise ValueError("class")
        rozmiary = dict(zip(d["id"], d["size"]))
        if any(r != 1 for k, r in rozmiary.items() if k != "time"):
            raise BladZrodla("Eurostat: oczekiwano jednej serii (zly kod geo albo wymiar)")
        indeks = d["dimension"]["time"]["category"]["index"]
        if isinstance(indeks, list):
            indeks = {k: i for i, k in enumerate(indeks)}
        wartosci = d["value"]
        if isinstance(wartosci, list):
            wartosci = {str(i): v for i, v in enumerate(wartosci)}
        punkty = {}
        for okres, i in indeks.items():
            v = _liczba(wartosci.get(str(i))) if wartosci.get(str(i)) is not None else None
            if v is not None:
                punkty[okres] = v
        aktualizacja = _iso(datetime.strptime(d["updated"], "%Y-%m-%dT%H:%M:%S%z")) if d.get("updated") else None
    except BladZrodla:
        raise
    except (ValueError, KeyError, TypeError, AttributeError) as e:
        raise BladZrodla("Eurostat: zla odpowiedz") from e
    return {"punkty": punkty, "aktualizacja": aktualizacja, "aktualizacje": {}}


def eurostat_serie(siec, nazwa, czestotliwosc, od):
    if nazwa not in EUROSTAT_SZEREGI:
        raise BladZrodla(f"Eurostat: nieznany szereg {nazwa}")
    zbior, stale = EUROSTAT_SZEREGI[nazwa]
    od_tekst = f"{od.year}-Q{(od.month - 1) // 3 + 1}" if czestotliwosc == "Q" else f"{od.year}-{od.month:02d}"
    params = {"format": "JSON", "lang": "EN", **stale, "sinceTimePeriod": od_tekst}
    return eurostat_jsonstat(siec.tekst(EUROSTAT + zbior, params))


# ---------- ONS ----------

def ons_szereg(tekst):
    """Szereg ONS (JSON "months" i "quarters"): "2026 NOV" -> "2026-11", "2026 Q3" -> "2026-Q3", plus updateDate punktu."""
    try:
        d = json.loads(tekst)
        punkty, aktualizacje = {}, {}
        for o in d.get("months", []):
            rok, miesiac = o["date"].split()
            klucz = f"{int(rok)}-{MIESIACE_ONS[miesiac.upper()]:02d}"
            v = _liczba(o["value"])
            if v is not None:
                punkty[klucz] = v
                aktualizacje[klucz] = _iso(datetime.strptime(o["updateDate"], "%Y-%m-%dT%H:%M:%S.%f%z"))
        for o in d.get("quarters", []):
            rok, kwartal = o["date"].split()
            klucz = f"{int(rok)}-{kwartal.upper()}"
            if not re.fullmatch(r"\d{4}-Q[1-4]", klucz):
                raise ValueError("kwartal")
            v = _liczba(o["value"])
            if v is not None:
                punkty[klucz] = v
                aktualizacje[klucz] = _iso(datetime.strptime(o["updateDate"], "%Y-%m-%dT%H:%M:%S.%f%z"))
        if "months" not in d and "quarters" not in d:
            raise ValueError("brak szeregu")
    except (ValueError, KeyError, TypeError, AttributeError) as e:
        raise BladZrodla("ONS: zla odpowiedz") from e
    return {"punkty": punkty, "aktualizacja": None, "aktualizacje": aktualizacje}


def ons_serie(siec, nazwa):
    if nazwa not in ONS_SZEREGI:
        raise BladZrodla(f"ONS: nieznany szereg {nazwa}")
    return ons_szereg(siec.tekst(ONS + ONS_SZEREGI[nazwa]))


# ---------- GUS (BDL) ----------

def bdl_szereg(tekst):
    """Odpowiedz BDL (data/by-variable) dla Polski: wartosci roczne {"year": "2025", "val": 103.6}. Szeregow
    miesiecznych i kwartalnych BDL nie sprawdzilem (stan 5.12.2026): kluczem jest rok, a wartosc bez roku jest bledem."""
    try:
        wyniki = json.loads(tekst)["results"]
        punkty = {}
        for jednostka in wyniki[:1]:
            for w in jednostka["values"]:
                v = _liczba(w["val"]) if w.get("val") is not None else None
                if v is not None:
                    punkty[str(int(w["year"]))] = v
    except (ValueError, KeyError, TypeError, AttributeError) as e:
        raise BladZrodla("GUS BDL: zla odpowiedz") from e
    return {"punkty": punkty, "aktualizacja": None, "aktualizacje": {}}


def gus_serie(siec, zmienna, od):
    return bdl_szereg(siec.tekst(BDL + str(int(zmienna)), {"format": "json", "unit-level": 0, "year": od.year, "lang": "pl"}))


# ---------- iCal (BEA, BLS) ----------

def _rozwin(tekst):
    """Linie iCal po zlozeniu zawinietych (RFC 5545: kontynuacja zaczyna sie spacja lub tabulatorem)."""
    linie = []
    for linia in tekst.replace("\r\n", "\n").replace("\r", "\n").split("\n"):
        if linia[:1] in (" ", "\t") and linie:
            linie[-1] += linia[1:]
        else:
            linie.append(linia)
    return linie


def _odkoduj(tekst):
    return re.sub(r"\\([,;\\nN])", lambda m: "\n" if m.group(1) in "nN" else m.group(1), tekst)


def _czas_ical(parametry, wartosc):
    """DTSTART na (chwila UTC jako tekst albo None, data jako tekst). Obsluga: ...Z, TZID=..., sama data."""
    if re.fullmatch(r"\d{8}", wartosc):
        d = datetime.strptime(wartosc, "%Y%m%d").date()
        return None, d.isoformat()
    m = re.fullmatch(r"(\d{8}T\d{6})(Z?)", wartosc)
    if not m:
        raise ValueError("DTSTART")
    lokalny = datetime.strptime(m.group(1), "%Y%m%dT%H%M%S")
    if m.group(2):
        dt = lokalny.replace(tzinfo=timezone.utc)
    else:
        tz = next((p[5:] for p in parametry if p.upper().startswith("TZID=")), None)
        if tz is None:
            raise ValueError("czas bez strefy")
        dt = lokalny.replace(tzinfo=ZoneInfo(STREFY_ICAL.get(tz.strip('"'), tz.strip('"'))))
    return _iso(dt), dt.astimezone(timezone.utc).date().isoformat()


def czytaj_ical(tekst):
    """[{"opis", "utc" (tekst UTC albo None dla samej daty), "dzien" (data UTC albo sama data)}]. Uszkodzony plik albo
    plik bez ani jednego poprawnego zdarzenia to BladZrodla; pojedyncze zle zdarzenie jest pomijane."""
    if "BEGIN:VCALENDAR" not in tekst:
        raise BladZrodla("iCal: to nie jest kalendarz")
    wynik, biezace, wszystkie = [], None, 0
    for linia in _rozwin(tekst):
        if linia.strip() == "BEGIN:VEVENT":
            biezace, wszystkie = {}, wszystkie + 1
        elif linia.strip() == "END:VEVENT":
            if biezace is not None and "opis" in biezace and "utc" in biezace:
                wynik.append(biezace)
            biezace = None
        elif biezace is not None and ":" in linia:
            nazwa, _, wartosc = linia.partition(":")
            czesci = nazwa.split(";")
            if czesci[0].upper() == "SUMMARY":
                biezace["opis"] = _odkoduj(wartosc).strip()
            elif czesci[0].upper() == "DTSTART":
                try:
                    biezace["utc"], biezace["dzien"] = _czas_ical(czesci[1:], wartosc.strip())
                except (ValueError, KeyError):
                    biezace.pop("utc", None)
    if wszystkie and not wynik:
        raise BladZrodla("iCal: ani jednego poprawnego zdarzenia")
    return wynik


ICAL_ADRESY = {
    "bea": "https://www.bea.gov/news/schedule/ics/online-calendar-subscription.ics",
    "bls": "https://www.bls.gov/schedule/news_release/bls.ics",
}


def ical_zdarzenia(siec, zrodlo):
    if zrodlo not in ICAL_ADRESY:
        raise BladZrodla(f"iCal: nieznane zrodlo {zrodlo}")
    return czytaj_ical(siec.tekst(ICAL_ADRESY[zrodlo]))
