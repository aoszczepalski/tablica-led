"""Kalendarze giełd (biblioteka exchange_calendars) i fazy sesji GPW."""
import warnings
from datetime import datetime, timedelta, timezone
from functools import lru_cache

import exchange_calendars as xc
import pandas as pd

# Główna giełda kraju. Kostaryki biblioteka nie ma: tablica pokaże szarą kropkę.
GIELDY = {"PL": "XWAR", "US": "XNYS", "DE": "XETR", "GB": "XLON", "JP": "XTKS", "FR": "XPAR", "IT": "XMIL",
          "ES": "XMAD", "NL": "XAMS", "CH": "XSWX", "SE": "XSTO", "NO": "XOSL", "DK": "XCSE", "FI": "XHEL",
          "AT": "XWBO", "BE": "XBRU", "IE": "XDUB", "PT": "XLIS", "GR": "ASEX", "CZ": "XPRA", "HU": "XBUD",
          "SK": "XBRA", "SI": "XLJU", "EE": "XTAL", "LV": "XRIS", "LT": "XLIT", "LU": "XLUX", "CA": "XTSE",
          "MX": "XMEX", "CL": "XSGO", "CO": "XBOG", "AU": "XASX", "NZ": "XNZE", "KR": "XKRX", "IL": "XTAE",
          "TR": "XIST", "IS": "XICE"}
# Izrael zmienił tydzień handlu od 5.01.2026; wcześniejszy początek kalendarza daje błąd.
NAJWCZESNIEJ = {"XTAE": "2026-01-05"}


def zapis(t):
    return t.strftime("%Y-%m-%dT%H:%M:%SZ")


@lru_cache(maxsize=256)
def _kalendarz(nazwa, poczatek, koniec):
    return xc.get_calendar(nazwa, start=poczatek, end=koniec)


def sesje(nazwa, od, do):
    """Przedziały handlu (UTC) zachodzące na [od, do), z przerwami w środku dnia."""
    poczatek = (od - timedelta(days=7)).strftime("%Y-%m-%d")
    poczatek = max(poczatek, NAJWCZESNIEJ.get(nazwa, poczatek))
    kalendarz = _kalendarz(nazwa, poczatek, (do + timedelta(days=14)).strftime("%Y-%m-%d"))
    wynik = []
    for dzien in kalendarz.sessions:
        otwarcie = kalendarz.session_open(dzien)
        zamkniecie = kalendarz.session_close(dzien)
        przerwa = kalendarz.session_break_start(dzien)
        if pd.isna(przerwa):
            czesci = [(otwarcie, zamkniecie)]
        else:
            czesci = [(otwarcie, przerwa), (kalendarz.session_break_end(dzien), zamkniecie)]
        for a, b in czesci:
            a, b = a.to_pydatetime().astimezone(timezone.utc), b.to_pydatetime().astimezone(timezone.utc)
            if b > od and a < do:
                wynik.append((a, b))
    return wynik


def ostatnia_sesja(nazwa, teraz, zapas=timedelta(hours=2)):
    """Dzień ostatniej sesji giełdy, która skończyła się co najmniej `zapas` temu (data sesji)."""
    with warnings.catch_warnings():
        warnings.simplefilter("ignore", DeprecationWarning)
        poczatek = (teraz - timedelta(days=30)).strftime("%Y-%m-%d")
        kalendarz = _kalendarz(nazwa, max(poczatek, NAJWCZESNIEJ.get(nazwa, poczatek)),
                               (teraz + timedelta(days=7)).strftime("%Y-%m-%d"))
        for dzien in reversed(kalendarz.sessions):
            if kalendarz.session_close(dzien).to_pydatetime().astimezone(timezone.utc) + zapas <= teraz:
                return dzien.date()
    return None


def zamkniecia(teraz, kody=None):
    """{kod: [zamknięcie ostatniej zakończonej sesji, zamknięcie najbliższej]} jako napisy UTC (tylko dla `kody`,
    domyślnie wszystkie giełdy). Dzień sesji to dzień UTC zamknięcia (sprawdzane: inaczej kraju nie ma w wyniku).
    Tablica porównuje z nimi datę rentowności: biała tylko z ostatniej zakończonej sesji rynku kraju.
    Dwa wpisy, bo plik ma mieścić się w budżecie rozmiaru (test w pipeline/testy)."""
    wynik = {}
    with warnings.catch_warnings():
        warnings.simplefilter("ignore", DeprecationWarning)
        for kod, nazwa in GIELDY.items():
            if kody is not None and kod not in kody:
                continue
            try:
                poczatek = max((teraz - timedelta(days=30)).strftime("%Y-%m-%d"), NAJWCZESNIEJ.get(nazwa, "0000-00-00"))
                kal = _kalendarz(nazwa, poczatek, (teraz + timedelta(days=14)).strftime("%Y-%m-%d"))
                pary = [(d.date(), kal.session_close(d).to_pydatetime().astimezone(timezone.utc)) for d in kal.sessions]
            except Exception:  # jedna giełda nie psuje reszty; bez wpisu tablica użyje reguły dwóch dni roboczych
                continue
            zakonczone = [p for p in pary if p[1] <= teraz]
            przyszle = [p for p in pary if p[1] > teraz][:1]
            wybrane = zakonczone[-1:] + przyszle
            if zakonczone and len(wybrane) == 2 and all(c.date() == d for d, c in wybrane):
                wynik[kod] = [zapis(c) for _, c in wybrane]
    return wynik


def fazy_gpw(sesje_gpw):
    """Fazy z godzin sesji GPW: 30 min przed otwarciem, 10 min przed zamknięciem, 5 min dogrywki.
    Godziny potwierdzone w Etapie 0 (08:30, 09:00, 16:50, 17:00, 17:05)."""
    wynik = []
    for otwarcie, zamkniecie in sesje_gpw:
        przed_zamknieciem = zamkniecie - timedelta(minutes=10)
        for faza, a, b in (("PRZED OTW.", otwarcie - timedelta(minutes=30), otwarcie),
                           ("NOTOWANIA", otwarcie, przed_zamknieciem),
                           ("PRZED ZAMK.", przed_zamknieciem, zamkniecie),
                           ("DOGRYWKA", zamkniecie, zamkniecie + timedelta(minutes=5))):
            wynik.append({"od": zapis(a), "do": zapis(b), "faza": faza})
    return wynik


def kalendarz(teraz: datetime, godzin: int):
    """({kod: lista przedziałów UTC jako napisy}, fazy GPW, lista błędów)."""
    od, do = teraz - timedelta(hours=2), teraz + timedelta(hours=godzin)
    gieldy, fazy, bledy = {}, [], []
    for kod, nazwa in GIELDY.items():
        try:
            with warnings.catch_warnings():
                # Biblioteka sypie ostrzeżeniami o przestarzałych funkcjach numpy; zasypują raport.
                warnings.simplefilter("ignore", DeprecationWarning)
                przedzialy = sesje(nazwa, od, do)
        except Exception as e:  # biblioteka zgłasza różne wyjątki; jedna giełda nie psuje reszty
            bledy.append(f"{kod} {nazwa}: {type(e).__name__}: {e}"[:200])
            continue
        gieldy[kod] = [[zapis(a), zapis(b)] for a, b in przedzialy]
        if kod == "PL":
            fazy = fazy_gpw(przedzialy)
    return gieldy, fazy, bledy
