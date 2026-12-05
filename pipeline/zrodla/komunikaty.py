"""Komunikaty prasowe banków centralnych o decyzji w sprawie stóp (docs/03_dane.md, "Komunikaty banków").

Tylko oficjalne domeny banków, kanał RSS plus strona komunikatu, bez obchodzenia blokad (403 i 429 wstrzymują źródło w
Pobieraczu). Każda funkcja zwraca najnowszy komunikat o decyzji: {"data": "RRRR-MM-DD", "stopa": liczba, "adres": url}.
Data to dzień komunikatu w strefie banku; to, czy jest dniem decyzji z kalendarza i czy stopa jest wiarygodna, sprawdza
pipeline/kalendarz_auto.py. Wyrażenia dopasowują tylko zdanie z decyzją, a data musi zgadzać się w trzech miejscach
(adres albo kanał, czas publikacji w kanale i data na stronie komunikatu), inaczej błąd źródła.

Fed: kanał `press_monetary.xml`, stopa to górna granica przedziału. EBC: kanał `press.xml`, stopa depozytowa. BoE: kanał
`rss/news`, Bank Rate. BoJ: komunikaty tylko jako PDF (tekst zdania o stopie w czcionkach z własnym kodowaniem, bez
bibliotek PDF nie do odczytania), więc BoJ nie ma źródła w tym module."""
import html
import re
from datetime import datetime, timedelta, timezone
from urllib.parse import urlsplit
from xml.etree import ElementTree
from zoneinfo import ZoneInfo

from ..siec import BladZrodla

FED_KANAL = "https://www.federalreserve.gov/feeds/press_monetary.xml"
EBC_KANAL = "https://www.ecb.europa.eu/rss/press.xml"
BOE_KANAL = "https://www.bankofengland.co.uk/rss/news"

MIESIACE = {m: i for i, m in enumerate(
    "January February March April May June July August September October November December".split(), 1)}
SKROTY = {m[:3]: i for m, i in MIESIACE.items()}
NOWY_JORK, BERLIN, LONDYN = ZoneInfo("America/New_York"), ZoneInfo("Europe/Berlin"), ZoneInfo("Europe/London")


# ---------- wspólne ----------

def tekst_strony(kod):
    """Tekst widoczny strony: bez skryptów, stylów i znaczników, encje rozwiązane, białe znaki zwinięte."""
    kod = re.sub(r"<(script|style)\b.*?</\1>", " ", kod, flags=re.S | re.I)
    kod = re.sub(r"<!--.*?-->", " ", kod, flags=re.S)
    kod = re.sub(r"<[^>]+>", " ", kod)
    return re.sub(r"\s+", " ", html.unescape(kod).replace("\xa0", " ")).strip()


def _czas_kanalu(tekst):
    """Czas z pubDate (RFC 822: GMT, Z, +0100 albo bez strefy = UTC) jako aware datetime albo None."""
    m = re.search(r"(\d{1,2}) ([A-Z][a-z]{2}) (\d{4}) (\d{2}):(\d{2})(?::(\d{2}))?\s*(GMT|UTC|Z|[+-]\d{4})?", tekst or "")
    if not m or m.group(2) not in SKROTY:
        return None
    dzien, mies, rok, g, mi, s, strefa = m.groups()
    przesuniecie = timedelta(0)
    if strefa and strefa[0] in "+-":
        przesuniecie = timedelta(hours=int(strefa[1:3]), minutes=int(strefa[3:5])) * (1 if strefa[0] == "+" else -1)
    return datetime(int(rok), SKROTY[mies], int(dzien), int(g), int(mi), int(s or 0),
                    tzinfo=timezone(przesuniecie))


def pozycje_kanalu(tekst):
    """Pozycje kanału RSS: lista {"tytul", "adres", "czas"} (czas aware albo None)."""
    try:
        korzen = ElementTree.fromstring(tekst.lstrip("﻿").encode("utf-8"))
    except ElementTree.ParseError as e:
        raise BladZrodla("kanał RSS: zły XML") from e
    wynik = []
    for it in korzen.iter("item"):
        adres = (it.findtext("link") or it.findtext("guid") or "").strip()
        wynik.append({"tytul": re.sub(r"\s+", " ", (it.findtext("title") or "")).strip(),
                      "adres": adres, "czas": _czas_kanalu(it.findtext("pubDate"))})
    if not wynik:
        raise BladZrodla("kanał RSS: brak pozycji")
    return wynik


def _oficjalny(adres, domena):
    """Adres na oficjalnej domenie banku (https); EBC podaje w kanale podwójny ukośnik po domenie."""
    adres = re.sub(r"(?<=[a-z])//+(?=[a-z])", "/", adres)
    czesci = urlsplit(adres)
    host = czesci.hostname or ""
    if czesci.scheme != "https" or not (host == domena or host.endswith("." + domena)):
        raise BladZrodla("adres komunikatu poza oficjalną domeną")
    return adres


def _data_tekstu(m, rok, mies, dzien):
    try:
        return datetime(int(m.group(rok)), MIESIACE[m.group(mies)], int(m.group(dzien))).date()
    except (ValueError, KeyError) as e:
        raise BladZrodla("zła data w komunikacie") from e


def _ulamek(tekst):
    """Stopa zapisana jako 3-3/4, 3 3/4, 3¾, 1/4 albo 4.25 (Fed pisze ułamkami)."""
    tekst = tekst.strip()
    szesc = {"¼": 0.25, "½": 0.5, "¾": 0.75}
    m = re.fullmatch(r"(\d+)\s?([¼½¾])", tekst)
    if m:
        return int(m.group(1)) + szesc[m.group(2)]
    m = re.fullmatch(r"(\d+)[-\s](\d+)/(\d+)", tekst)
    if m and int(m.group(3)):
        return int(m.group(1)) + int(m.group(2)) / int(m.group(3))
    m = re.fullmatch(r"(\d+)/(\d+)", tekst)
    if m and int(m.group(2)):
        return int(m.group(1)) / int(m.group(2))
    m = re.fullmatch(r"\d+(?:\.\d+)?", tekst)
    if m:
        return float(tekst)
    raise BladZrodla("zła liczba w komunikacie")


def _najnowsza(pozycje, wybierz):
    """Najnowsza (wg czasu w kanale) pozycja, dla której `wybierz(p)` jest prawdą; brak to błąd źródła."""
    kandydaci = [p for p in pozycje if p["czas"] is not None and wybierz(p)]
    if not kandydaci:
        raise BladZrodla("w kanale brak komunikatu o decyzji")
    return max(kandydaci, key=lambda p: p["czas"])


def _zgodne_daty(*daty):
    if len(set(daty)) != 1:
        raise BladZrodla("daty komunikatu (adres, kanał, strona) nie zgadzają się")
    return daty[0].isoformat()


# ---------- Fed ----------
_FED_LICZBA = r"\d+-\d+/\d+|\d+\s?[¼½¾]|\d+/\d+|\d+(?:\.\d+)?"
FED_ZDANIE = re.compile(
    r"target range for the federal funds rate\s+(?:(?:by\s+[\d/\-.]+\s+percentage points?\s+)?to|at)\s+"
    rf"({_FED_LICZBA})\s+to\s+({_FED_LICZBA})\s+percent")
FED_DATA = re.compile(r"([A-Z][a-z]+) (\d{1,2}), (\d{4}) Federal Reserve issues FOMC statement")


def fed(siec, dzis):
    """Komunikat FOMC: stopa = górna granica przedziału docelowego (format kalendarza)."""
    wybrana = _najnowsza(pozycje_kanalu(siec.tekst(FED_KANAL)),
                         lambda p: "FOMC statement" in p["tytul"] and re.search(r"/monetary\d{8}a?\.htm$", p["adres"]))
    adres = _oficjalny(wybrana["adres"], "federalreserve.gov")
    z_adresu = datetime.strptime(re.search(r"monetary(\d{8})", adres).group(1), "%Y%m%d").date()
    tekst = tekst_strony(siec.tekst(adres))
    m = FED_DATA.search(tekst)
    if not m:
        raise BladZrodla("Fed: brak daty przy tytule komunikatu")
    z_strony = _data_tekstu(m, 3, 1, 2)
    z_kanalu = wybrana["czas"].astimezone(NOWY_JORK).date()
    z = FED_ZDANIE.search(tekst)
    if not z:
        raise BladZrodla("Fed: brak zdania o przedziale docelowym")
    dolna, gorna = _ulamek(z.group(1)), _ulamek(z.group(2))
    if abs(gorna - dolna - 0.25) > 1e-9:
        raise BladZrodla("Fed: przedział docelowy ma szerokość inną niż 1/4 pp")
    return {"data": _zgodne_daty(z_adresu, z_kanalu, z_strony), "stopa": gorna, "adres": adres}


# ---------- EBC ----------
_PROC = r"(\d+(?:\.\d+)?)%"
EBC_ZDANIE = re.compile(
    r"interest rates on the deposit facility, the main refinancing operations and the marginal lending facility\s+"
    r"will\s+(?:remain unchanged at|be\s+(?:(?:increased|decreased|raised|lowered|reduced|cut)\s+to|kept at|set at))\s+"
    rf"{_PROC},\s*{_PROC}\s+and\s+{_PROC}\s+respectively")
EBC_DATA = re.compile(r"Monetary policy decisions (\d{1,2}) ([A-Z][a-z]+) (\d{4})")


def ebc(siec, dzis):
    """Komunikat "Monetary policy decisions": stopa depozytowa (pierwsza z trzech stóp w zdaniu)."""
    wybrana = _najnowsza(
        pozycje_kanalu(siec.tekst(EBC_KANAL)),
        lambda p: p["tytul"] == "Monetary policy decisions" or re.search(r"/ecb\.mp\d{6}~", p["adres"]))
    adres = _oficjalny(wybrana["adres"], "ecb.europa.eu")
    skrot = re.search(r"/ecb\.mp(\d{6})~", adres)
    if not skrot:
        raise BladZrodla("EBC: adres komunikatu bez daty")
    z_adresu = datetime.strptime("20" + skrot.group(1), "%Y%m%d").date()
    tekst = tekst_strony(siec.tekst(adres))
    m = EBC_DATA.search(tekst)
    if not m:
        raise BladZrodla("EBC: brak daty przy tytule komunikatu")
    z_strony = _data_tekstu(m, 3, 2, 1)
    z_kanalu = wybrana["czas"].astimezone(BERLIN).date()
    z = EBC_ZDANIE.search(tekst)
    if not z:
        raise BladZrodla("EBC: brak zdania o stopach")
    depozytowa, odn, kredyt = (float(z.group(i)) for i in (1, 2, 3))
    if not (depozytowa < odn < kredyt):
        raise BladZrodla("EBC: kolejność stóp w zdaniu niezgodna z oczekiwaną")
    return {"data": _zgodne_daty(z_adresu, z_kanalu, z_strony), "stopa": depozytowa, "adres": adres}


# ---------- BoE ----------
BOE_ZDANIE = re.compile(
    r"(?:MPC\)?|Committee\)?)\s+voted\s+(?:unanimously\s+|by a majority of \d+\W+\d+\s+)?to\s+"
    r"(?:maintain|reduce|increase|decrease|cut|raise|keep)\s+Bank Rate\s+"
    rf"(?:by\s+\d+(?:\.\d+)?\s+percentage points?,?\s+)?(?:at|to)\s+{_PROC}")
BOE_DATA = re.compile(r"Published on (\d{1,2}) ([A-Z][a-z]+) (\d{4})")


def boe(siec, dzis):
    """Monetary Policy Summary: Bank Rate ze zdania o głosowaniu MPC (zgodna z tytułem komunikatu w kanale)."""
    wybrana = _najnowsza(
        pozycje_kanalu(siec.tekst(BOE_KANAL)),
        lambda p: "/monetary-policy-summary-and-minutes/" in p["adres"] and p["tytul"].lower().startswith("bank rate"))
    adres = _oficjalny(wybrana["adres"], "bankofengland.co.uk")
    tekst = tekst_strony(siec.tekst(adres))
    m = BOE_DATA.search(tekst)
    if not m:
        raise BladZrodla("BoE: brak daty publikacji")
    z_strony = _data_tekstu(m, 3, 2, 1)
    z_kanalu = wybrana["czas"].astimezone(LONDYN).date()
    z = BOE_ZDANIE.search(tekst)
    if not z:
        raise BladZrodla("BoE: brak zdania o decyzji MPC")
    stopa = float(z.group(1))
    w_tytule = re.search(_PROC, wybrana["tytul"])
    if not w_tytule or abs(float(w_tytule.group(1)) - stopa) > 1e-9:
        raise BladZrodla("BoE: stopa na stronie różni się od tytułu w kanale")
    return {"data": _zgodne_daty(z_kanalu, z_strony), "stopa": stopa, "adres": adres}
