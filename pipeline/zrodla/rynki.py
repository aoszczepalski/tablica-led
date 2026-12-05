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


# Świeca wyższa niż tyle razy od mediany sąsiednich sesji to błąd źródła, nie szczyt (audyt 12.2026, B1:
# jedna świeca x50 ustawiała trwały ATH). Mediana z OKNO_ODSTAJACYCH sesji przed i po świecy, bez niej samej.
PROG_ODSTAJACYCH = 3
OKNO_ODSTAJACYCH = 10


def bez_odstajacych(szereg):
    """Szereg bez świec wyższych niż PROG_ODSTAJACYCH razy mediana sąsiednich sesji (okno po obu stronach)."""
    wynik = []
    for i, (d, v) in enumerate(szereg):
        sasiedzi = sorted(x for _, x in szereg[max(0, i - OKNO_ODSTAJACYCH):i] + szereg[i + 1:i + 1 + OKNO_ODSTAJACYCH])
        if len(sasiedzi) >= 5:
            mediana = (sasiedzi[(len(sasiedzi) - 1) // 2] + sasiedzi[len(sasiedzi) // 2]) / 2
            if mediana > 0 and v > PROG_ODSTAJACYCH * mediana:
                continue
        wynik.append((d, v))
    return wynik or list(szereg)


def najwyzsza(szereg):
    """Najwyższe zamknięcie z pominięciem odstających świec."""
    d, v = max(bez_odstajacych(szereg), key=lambda p: p[1])
    return v, d


# ---------- FRED ----------
def fred_biezace(seria):
    return lambda siec, dzis: _dni(fred(siec, seria, dzis - timedelta(days=50)))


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
    return uporzadkuj(punkty), liczba(meta.get("regularMarketChangePercent")), meta.get("shortName")


def yahoo_biezace(symbol, kontrakt=False):
    """Dla kontraktów trzeci element wyniku to nazwa kontraktu (np. "Gold Feb 27"; ropa jej nie ma): zmiana
    nazwy oznacza rolowanie (docs/03_dane.md, M6)."""
    def czytaj(siec, dzis):
        szereg, zmiana, nazwa = _yahoo(siec, symbol, {"range": "3mo", "interval": "1d"})
        return (szereg, zmiana, nazwa) if kontrakt else (szereg, zmiana)
    return czytaj


def yahoo_szczyt(symbol):
    def czytaj(siec, dzis):
        koniec = int(datetime.combine(dzis + timedelta(days=1), time(), timezone.utc).timestamp())
        return najwyzsza(_yahoo(siec, symbol, {"period1": 0, "period2": koniec, "interval": "1d"})[0])
    return czytaj


# ---------- GPW Benchmark: WIG, WIG20, mWIG40, sWIG80 ----------
# Numery ISIN indeksów (sprawdzone na stronie głównej gpwbenchmark.pl 3.12.2026).
ISIN_GPW = {"WIG": "PL9999999995", "WIG20": "PL9999999987", "MWIG40": "PL9999999912", "SWIG80": "PL9999999979"}


def _gpw(siec, isin, od, do):
    zapytanie = json.dumps([{"isin": isin, "mode": "RANGE", "from": od.isoformat(), "to": do.isoformat()}],
                           separators=(",", ":"))
    tekst = siec.tekst("https://gpwbenchmark.pl/chart-json.php", {"req": zapytanie})
    try:
        dane = json.loads(tekst.strip())[0]["data"]
        punkty = [(datetime.fromtimestamp(p["t"], WARSZAWA).date(), float(p["c"])) for p in dane]
    except (ValueError, KeyError, TypeError, IndexError) as e:
        raise BladZrodla("GPW Benchmark: zła odpowiedź") from e
    # RANGE ma świecę dnia dopiero po sesji; tryb DAY daje notowania z dzisiejszej sesji (pole p),
    # więc ostatni kurs dnia dokładamy stąd. Brak DAY nie psuje reszty.
    try:
        dzien = json.loads(siec.tekst("https://gpwbenchmark.pl/chart-json.php", {"req": json.dumps(
            [{"isin": isin, "mode": "DAY", "from": do.isoformat(), "to": do.isoformat()}], separators=(",", ":"))}).strip())[0]["data"]
        if dzien:
            ostatni = max(dzien, key=lambda x: x["t"])
            d = datetime.fromtimestamp(ostatni["t"], WARSZAWA).date()
            if d == do and not any(x[0] == d for x in punkty):
                punkty.append((d, float(ostatni["p"])))
    except (ValueError, KeyError, TypeError, IndexError, BladZrodla):
        pass
    return uporzadkuj(punkty)


def gpw_biezace(isin):
    return lambda siec, dzis: _dni(_gpw(siec, isin, dzis - timedelta(days=50), dzis))


def gpw_szczyt(isin):
    return lambda siec, dzis: najwyzsza(_gpw(siec, isin, date(1991, 1, 1), dzis))


wig_biezace = gpw_biezace(ISIN_GPW["WIG"])
wig_szczyt = gpw_szczyt(ISIN_GPW["WIG"])


# ---------- kryptowaluty (CoinGecko) ----------
def coingecko_moneta(moneta):
    """Bieżący kurs i zmiana 24 h z simple/price, szereg dzienny (35 dni) z market_chart: ostatni punkt to kurs bieżący."""
    def czytaj(siec, dzis):
        tekst = siec.tekst("https://api.coingecko.com/api/v3/simple/price",
                           {"ids": moneta, "vs_currencies": "usd", "include_24hr_change": "true",
                            "include_last_updated_at": "true"})
        try:
            b = json.loads(tekst)[moneta]
            d = datetime.fromtimestamp(b["last_updated_at"], timezone.utc).date()
            teraz, zmiana = float(b["usd"]), float(b["usd_24h_change"])
        except (ValueError, KeyError, TypeError) as e:
            raise BladZrodla("CoinGecko: zła odpowiedź") from e
        szereg = [(d, teraz)]
        try:  # historia jest dodatkiem (zmiany 1M i 1W); jej brak nie psuje kursu
            historia = json.loads(siec.tekst(f"https://api.coingecko.com/api/v3/coins/{moneta}/market_chart",
                                             {"vs_currency": "usd", "days": "35", "interval": "daily"}))["prices"]
            punkty = [(datetime.fromtimestamp(ms / 1000, timezone.utc).date(), float(c)) for ms, c in historia
                      if datetime.fromtimestamp(ms / 1000, timezone.utc).date() < d]
            szereg = uporzadkuj(punkty + [(d, teraz)])
        except (BladZrodla, ValueError, KeyError, TypeError, IndexError):
            pass
        return szereg, zmiana
    return czytaj


coingecko = coingecko_moneta("bitcoin")


# ---------- waluty ----------
def _nbp(siec, waluta):
    tekst = siec.tekst(f"https://api.nbp.pl/api/exchangerates/rates/A/{waluta}/last/40/", {"format": "json"})
    try:
        punkty = [(data_iso(r["effectiveDate"]), float(r["mid"])) for r in json.loads(tekst)["rates"]]
    except (ValueError, KeyError, TypeError) as e:
        raise BladZrodla("NBP: zła odpowiedź") from e
    return uporzadkuj(punkty)


def nbp_waluta(waluta):
    return lambda siec, dzis: _dni(_nbp(siec, waluta))


def _ebc_waluta(siec, waluta):
    wiersze = ecb(siec, f"EXR/D.{waluta}.EUR.SP00.A", {"lastNObservations": 40})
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


def nbp_gbppln(siec, dzis):
    return _dni(_nbp(siec, "GBP"))


def ebc_gbppln(siec, dzis):
    return _dni(_iloraz(_ebc_waluta(siec, "PLN"), _ebc_waluta(siec, "GBP")))


def ebc_usdpln(siec, dzis):
    return _dni(_iloraz(_ebc_waluta(siec, "PLN"), _ebc_waluta(siec, "USD")))
