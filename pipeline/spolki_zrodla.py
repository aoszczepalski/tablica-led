"""Zrodla ekranow SPOLKI: archiwum notowan GPW (XLS), sklad i wagi WIG20 (GPW Benchmark ajaxPortfolio), Yahoo chart v8.

Tylko odczyt publicznych stron, nazwa klienta z pipeline/siec.py, odmow (403, 429) nie obchodzimy: BladZrodla niesie
`wstrzymaj_h`. Parsery dzialaja na tekscie i bajtach, wiec testy nie potrzebuja sieci.

Format arkusza GPW ustalono z opisu (docs/14_spolki_makiety.md), NIE z prawdziwego pliku: parser szuka wiersza
naglowka po nazwach kolumn (nie po numerach) i daty sesji w pierwszych wierszach, a gdy ukladu nie rozpozna, zglasza
BladZrodla z nazwami znalezionych kolumn (`python -m pipeline.spolki --rozpoznaj-xls plik.xls`).
"""
import io
import json
import re
import unicodedata
from datetime import date, datetime, timedelta, timezone

from .serie import liczba
from .siec import BladZrodla

ARCHIWUM_GPW = "https://www.gpw.pl/archiwum-notowan"
AJAX_WIG20 = "https://gpwbenchmark.pl/ajaxindex.php"
ISIN_WIG20 = "PL9999999987"
YAHOO = "https://query1.finance.yahoo.com/v8/finance/chart/"


class NiePublikowane(BladZrodla):
    """Archiwum odpowiada, ale bez notowan z zadanego dnia (przed publikacja albo swieto): warto ponowic pozniej."""


def _norm(tekst):
    tekst = unicodedata.normalize("NFKD", str(tekst).replace("ł", "l").replace("Ł", "L"))
    return re.sub(r"[^a-z0-9]", "", "".join(c for c in tekst if not unicodedata.combining(c)).lower())


def _liczba(x):
    if isinstance(x, (int, float)):
        return float(x)
    return liczba(str(x).replace("\xa0", "").replace(" ", ""))


# ---------- archiwum notowan GPW (XLS) ----------
def adres_archiwum(dzien):
    return ARCHIWUM_GPW, {"type": "10", "instrument": "", "date": dzien.strftime("%d-%m-%Y"), "fetch": "1"}


def _data_z_komorki(wartosc, ctype, datemode, xlrd):
    if ctype == xlrd.XL_CELL_DATE or (ctype == xlrd.XL_CELL_NUMBER and 30000 < wartosc < 60000):
        try:
            return xlrd.xldate_as_datetime(wartosc, datemode).date()
        except (ValueError, OverflowError):
            return None
    if isinstance(wartosc, str):
        m = re.search(r"(\d{2})[-.](\d{2})[-.](\d{4})", wartosc)
        if m:
            return date(int(m.group(3)), int(m.group(2)), int(m.group(1)))
        m = re.search(r"(\d{4})-(\d{2})-(\d{2})", wartosc)
        if m:
            return date(int(m.group(1)), int(m.group(2)), int(m.group(3)))
    return None


KOLUMNY = (  # (pole, sprawdzenie znormalizowanej nazwy)
    ("data", lambda n: n == "data"),
    ("nazwa", lambda n: n == "nazwa"),
    ("isin", lambda n: n in ("isin", "kodisin")),
    ("zamkniecie", lambda n: n.startswith("kurszamkniecia") or n == "zamkniecie"),
    ("zmiana", lambda n: n.startswith("zmiana")),
    ("wolumen", lambda n: n.startswith("wolumen")),
    ("obrot", lambda n: "obrot" in n and not n.startswith("udzial")),
)


def parsuj_archiwum_xls(bajty, oczekiwana=None):
    """{"data": date, "wiersze": [{nazwa, isin, zamkniecie, zmiana, wolumen, obrot}]}. Bledy: BladZrodla,
    NiePublikowane (pusta tabela albo inna data niz `oczekiwana`)."""
    if not bajty.startswith(b"\xd0\xcf\x11\xe0"):
        raise BladZrodla("archiwum GPW: odpowiedz nie jest arkuszem XLS (BIFF)")
    try:
        import xlrd
    except ImportError as e:  # pipeline/requirements.txt: xlrd
        raise BladZrodla("brak biblioteki xlrd") from e
    try:
        ksiazka = xlrd.open_workbook(file_contents=bajty)
        arkusz = ksiazka.sheet_by_index(0)
    except Exception as e:  # xlrd rzuca wlasne i systemowe wyjatki przy uszkodzonym pliku
        raise BladZrodla(f"archiwum GPW: uszkodzony XLS ({type(e).__name__})") from e
    dzien = naglowek = None
    kolumny = {}
    for i in range(arkusz.nrows):
        wiersz = arkusz.row(i)
        if naglowek is None:
            for c in wiersz:
                d = _data_z_komorki(c.value, c.ctype, ksiazka.datemode, xlrd)
                if d and dzien is None:
                    dzien = d
            znalezione = {}
            for j, c in enumerate(wiersz):
                n = _norm(c.value) if isinstance(c.value, str) else ""
                for pole, test in KOLUMNY:
                    if n and pole not in znalezione and test(n):
                        znalezione[pole] = j
            if "nazwa" in znalezione and "zamkniecie" in znalezione:
                naglowek, kolumny = i, znalezione
            elif i > 40:
                break
    if naglowek is None:
        opis = "; ".join(str(c.value)[:25] for c in arkusz.row(min(5, arkusz.nrows - 1))) if arkusz.nrows else "pusty"
        raise BladZrodla("archiwum GPW: nie rozpoznano naglowka (Nazwa, Kurs zamkniecia). Piaty wiersz: " + opis)
    if dzien is None and "data" in kolumny:
        # Prawdziwy plik GPW (sprawdzony 5.12.2026): kolumna "Data" w kazdym wierszu (tekst RRRR-MM-DD), bez tytulu nad tabela.
        daty = set()
        for i in range(naglowek + 1, arkusz.nrows):
            c = arkusz.row(i)[kolumny["data"]] if kolumny["data"] < len(arkusz.row(i)) else None
            d = _data_z_komorki(c.value, c.ctype, ksiazka.datemode, xlrd) if c is not None else None
            if d:
                daty.add(d)
        if len(daty) > 1:
            raise BladZrodla("archiwum GPW: wiele dat sesji w jednym pliku: " + ", ".join(sorted(x.isoformat() for x in daty)))
        if daty:
            dzien = next(iter(daty))
    if dzien is None:
        raise BladZrodla("archiwum GPW: brak daty sesji w pliku, nie zgadujemy")
    wiersze = []
    for i in range(naglowek + 1, arkusz.nrows):
        r = arkusz.row(i)
        pole = lambda k: r[kolumny[k]].value if k in kolumny and kolumny[k] < len(r) else None
        nazwa, kurs = pole("nazwa"), _liczba(pole("zamkniecie")) if pole("zamkniecie") not in (None, "") else None
        if not isinstance(nazwa, str) or not nazwa.strip() or kurs is None or kurs <= 0:
            continue
        wiersze.append({"nazwa": nazwa.strip(), "isin": str(pole("isin") or "").strip(),
                        "zamkniecie": kurs,
                        "zmiana": _liczba(pole("zmiana")) if pole("zmiana") not in (None, "") else None,
                        "wolumen": _liczba(pole("wolumen")) if pole("wolumen") not in (None, "") else None,
                        "obrot": _liczba(pole("obrot")) if pole("obrot") not in (None, "") else None})
    if not wiersze:
        raise NiePublikowane("archiwum GPW: brak notowan w pliku")
    if oczekiwana and dzien != oczekiwana:
        raise NiePublikowane(f"archiwum GPW: plik ma date {dzien.isoformat()}, oczekiwano {oczekiwana.isoformat()}")
    return {"data": dzien, "wiersze": wiersze, "ma_aktywnosc": "wolumen" in kolumny or "obrot" in kolumny,
            "ma_zmiane": "zmiana" in kolumny}


def pobierz_archiwum(siec, dzien):
    adres, params = adres_archiwum(dzien)
    return parsuj_archiwum_xls(siec.bajty(adres, params), dzien)


# ---------- GPW Benchmark: sklad i wagi WIG20 ----------
def parsuj_portfel(html):
    """{"data": date|None, "pozycje": [{nazwa, isin, waga}]} z tabeli ajaxPortfolio (kolumny: Instrument, Kod ISIN,
    Pakiet, Pakiet (PLN), Udzial w portfelu (%))."""
    pozycje = []
    for m in re.finditer(r"<tr>(.*?)</tr>", html, re.S):
        komorki = [re.sub(r"<[^>]+>", "", c).replace("&nbsp;", "").replace("\xa0", "").strip()
                   for c in re.findall(r"<td[^>]*>(.*?)</td>", m.group(1), re.S)]
        if len(komorki) < 5:
            continue
        waga = liczba(komorki[4])
        if waga is not None and komorki[0] and re.fullmatch(r"[A-Z]{2}[A-Z0-9]{9}\d", komorki[1]):
            pozycje.append({"nazwa": komorki[0], "isin": komorki[1], "waga": waga})
    if len(pozycje) < 15:
        raise BladZrodla(f"GPW Benchmark: w portfelu WIG20 {len(pozycje)} pozycji (oczekiwano ok. 20)")
    suma = sum(p["waga"] for p in pozycje)
    if not 95 <= suma <= 105:
        raise BladZrodla("GPW Benchmark: suma wag poza 95-105, zly format?")
    d = re.search(r"(\d{2})-(\d{2})-(\d{4})", html)
    return {"data": date(int(d.group(3)), int(d.group(2)), int(d.group(1))) if d else None, "pozycje": pozycje}


def pobierz_portfel(siec):
    html = siec.tekst(AJAX_WIG20, {"action": "GPWIndexes", "start": "ajaxPortfolio", "format": "html", "lang": "PL",
                                   "isin": ISIN_WIG20, "cmng": "off"})
    return parsuj_portfel(html)


# ---------- Yahoo chart v8 ----------
def parsuj_yahoo(tekst, symbol=""):
    """{"bary": [(data, close, adj|None, wolumen|None)], "dyw": [data], "splity": [(data, licznik, mianownik)]}.
    Tylko dzienne swiece (bez meta.regularMarketPrice: dopisany biezacy kurs do zamrozonej serii dal falszywa
    zmiane, docs/14_spolki_makiety.md)."""
    try:
        wynik = json.loads(tekst)["chart"]["result"][0]
        przesuniecie = wynik["meta"].get("gmtoffset", 0)
        dzien = lambda t: datetime.fromtimestamp(t + przesuniecie, timezone.utc).date()
        q = wynik["indicators"]["quote"][0]
        adj = (wynik["indicators"].get("adjclose") or [{}])[0].get("adjclose") or [None] * len(wynik["timestamp"])
        wol = q.get("volume") or [None] * len(wynik["timestamp"])
        bary = []
        for t, c, a, v in zip(wynik["timestamp"], q["close"], adj, wol):
            if c is None or c <= 0:
                continue
            bary.append((dzien(t), float(c), float(a) if a else None, None if v is None else float(v)))
        zd = wynik.get("events") or {}
        dyw = sorted(dzien(int(k)) for k in (zd.get("dividends") or {}))
        splity = sorted((dzien(int(k)), float(v["numerator"]), float(v["denominator"]))
                        for k, v in (zd.get("splits") or {}).items())
    except (ValueError, KeyError, TypeError, IndexError) as e:
        raise BladZrodla(f"Yahoo: zla odpowiedz dla {symbol}") from e
    if not bary:
        raise BladZrodla(f"Yahoo: brak swiec dla {symbol}")
    return {"bary": sorted(dict((b[0], b) for b in bary).values()), "dyw": dyw, "splity": splity}


def pobierz_yahoo(siec, symbol, dzis, calosc=False):
    """Jedno pobranie EOD: ostatnie 3 miesiace, a dla seeda ATH cala historia."""
    params = {"interval": "1d", "events": "div,split", "includeAdjustedClose": "true"}
    if calosc:
        params.update(period1=0, period2=int(datetime.combine(dzis + timedelta(days=1), datetime.min.time(),
                                                              timezone.utc).timestamp()))
    else:
        params["range"] = "3mo"
    return parsuj_yahoo(siec.tekst(YAHOO + symbol, params), symbol)
