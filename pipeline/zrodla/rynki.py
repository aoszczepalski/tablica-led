"""Notowania do paska. Każda funkcja "biezace" zwraca (szereg dzienny, zmiana dzienna w % albo None),
funkcje "szczyt" zwracają najwyższe zamknięcie w historii i jego datę."""
import json
from datetime import date, datetime, time, timedelta, timezone
from zoneinfo import ZoneInfo

from ..serie import data_iso, liczba, uporzadkuj
from ..siec import BladZrodla
from .wspolne import ecb, fred

WARSZAWA = ZoneInfo("Europe/Warsaw")


def _dni(szereg):
    return szereg, None


def najwyzsza(szereg):
    d, v = max(szereg, key=lambda p: p[1])
    return v, d


# ---------- FRED ----------
def fred_biezace(seria):
    return lambda siec, dzis: _dni(fred(siec, seria, dzis - timedelta(days=30)))


def fred_szczyt(seria):
    return lambda siec, dzis: najwyzsza(fred(siec, seria))


# ---------- Yahoo Finance (nieoficjalne, decyzja D2: DAX, STOXX600, złoto, srebro) ----------
def _yahoo(siec, symbol, params):
    tekst = siec.tekst("https://query1.finance.yahoo.com/v8/finance/chart/" + symbol, params)
    try:
        wynik = json.loads(tekst)["chart"]["result"][0]
        przesuniecie = wynik["meta"]["gmtoffset"]
        zamkniecia = wynik["indicators"]["quote"][0]["close"]
        dzien = lambda t: datetime.fromtimestamp(t + przesuniecie, timezone.utc).date()
        punkty = [(dzien(t), float(c)) for t, c in zip(wynik["timestamp"], zamkniecia) if c is not None]
        meta = wynik["meta"]
        # Bieżący kurs zastępuje dzisiejszą świecę.
        if meta.get("regularMarketPrice") and meta.get("regularMarketTime"):
            punkty.append((dzien(meta["regularMarketTime"]), float(meta["regularMarketPrice"])))
    except (ValueError, KeyError, TypeError, IndexError) as e:
        raise BladZrodla("Yahoo: zła odpowiedź dla " + symbol) from e
    # Zmiana dzienna liczona przez Yahoo względem rozliczenia poprzedniej sesji. Świece kontraktów
    # miewają dziury (np. po święcie), więc własne dzielenie dałoby zmianę z dwóch dni.
    return uporzadkuj(punkty), liczba(meta.get("regularMarketChangePercent"))


def yahoo_biezace(symbol):
    return lambda siec, dzis: _yahoo(siec, symbol, {"range": "1mo", "interval": "1d"})


def yahoo_szczyt(symbol):
    def czytaj(siec, dzis):
        koniec = int(datetime.combine(dzis + timedelta(days=1), time(), timezone.utc).timestamp())
        return najwyzsza(_yahoo(siec, symbol, {"period1": 0, "period2": koniec, "interval": "1d"})[0])
    return czytaj


# ---------- GPW Benchmark: WIG ----------
def _wig(siec, od, do):
    zapytanie = json.dumps([{"isin": "PL9999999995", "mode": "RANGE", "from": od.isoformat(), "to": do.isoformat()}],
                           separators=(",", ":"))
    tekst = siec.tekst("https://gpwbenchmark.pl/chart-json.php", {"req": zapytanie})
    try:
        dane = json.loads(tekst.strip())[0]["data"]
        punkty = [(datetime.fromtimestamp(p["t"], WARSZAWA).date(), float(p["c"])) for p in dane]
    except (ValueError, KeyError, TypeError, IndexError) as e:
        raise BladZrodla("GPW Benchmark: zła odpowiedź") from e
    return uporzadkuj(punkty)


def wig_biezace(siec, dzis):
    return _dni(_wig(siec, dzis - timedelta(days=30), dzis))


def wig_szczyt(siec, dzis):
    return najwyzsza(_wig(siec, date(1991, 1, 1), dzis))


# ---------- bitcoin ----------
def coingecko(siec, dzis):
    tekst = siec.tekst("https://api.coingecko.com/api/v3/simple/price",
                       {"ids": "bitcoin", "vs_currencies": "usd", "include_24hr_change": "true",
                        "include_last_updated_at": "true"})
    try:
        b = json.loads(tekst)["bitcoin"]
        d = datetime.fromtimestamp(b["last_updated_at"], timezone.utc).date()
        return [(d, float(b["usd"]))], float(b["usd_24h_change"])
    except (ValueError, KeyError, TypeError) as e:
        raise BladZrodla("CoinGecko: zła odpowiedź") from e


# ---------- waluty ----------
def _nbp(siec, waluta):
    tekst = siec.tekst(f"https://api.nbp.pl/api/exchangerates/rates/A/{waluta}/last/20/", {"format": "json"})
    try:
        punkty = [(data_iso(r["effectiveDate"]), float(r["mid"])) for r in json.loads(tekst)["rates"]]
    except (ValueError, KeyError, TypeError) as e:
        raise BladZrodla("NBP: zła odpowiedź") from e
    return uporzadkuj(punkty)


def nbp_waluta(waluta):
    return lambda siec, dzis: _dni(_nbp(siec, waluta))


def _ebc_waluta(siec, waluta):
    wiersze = ecb(siec, f"EXR/D.{waluta}.EUR.SP00.A", {"lastNObservations": 20})
    punkty = [(data_iso(w["TIME_PERIOD"]), liczba(w["OBS_VALUE"])) for w in wiersze]
    return uporzadkuj((d, v) for d, v in punkty if d and v)


def _iloraz(gora, dol):
    wspolne = dict(dol)
    return uporzadkuj((d, v / wspolne[d]) for d, v in gora if d in wspolne)


def ebc_eurusd(siec, dzis):
    return _dni(_ebc_waluta(siec, "USD"))


def nbp_eurusd(siec, dzis):
    return _dni(_iloraz(_nbp(siec, "EUR"), _nbp(siec, "USD")))


def ebc_eurpln(siec, dzis):
    return _dni(_ebc_waluta(siec, "PLN"))


def ebc_usdpln(siec, dzis):
    return _dni(_iloraz(_ebc_waluta(siec, "PLN"), _ebc_waluta(siec, "USD")))
