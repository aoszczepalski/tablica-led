"""Ręczny reset szczytu (ATH) jednej pozycji paska: `python -m pipeline --reset-szczytu SPX --stan build/stan`.

Zapamiętany szczyt tylko rośnie (pipeline/skladanie.py, `_szczyt`), więc błędny szczyt z historii źródła nie zniknie sam
(docs/03_dane.md). Reset kasuje go i liczy od nowa z pełnej historii źródła tą samą funkcją co automat
(`rynki.najwyzsza`, bez świec odstających), po czym podnosi go o ostatnią dobrą wartość pozycji, jeśli jest wyższa.
Nie zmienia niczego poza `szczyty[pozycja]` w stanie. Błąd (brak stanu, nieznana pozycja, źródło historii nie
odpowiada) to kod 1 i stan bez zmian: pusty szczyt nie może zastąpić dobrego.
"""
from pathlib import Path

from . import plan_zrodel as plan
from .pobieracz import Pobieracz
from .siec import BladZrodla
from .stan import Stan


class BladResetu(RuntimeError):
    pass


def _opis(szczyt):
    return "brak" if not szczyt else f"{round(szczyt[0], 4)} ({szczyt[1].isoformat()})"


def reset_szczytu(siec, teraz, stan_katalog, pozycja):
    """Przelicza szczyt pozycji paska od nowa i zapisuje stan. Zwraca (stary, nowy, nazwa); stary None, gdy go nie było."""
    if not stan_katalog or not (Path(stan_katalog) / "stan.json").exists():
        raise BladResetu("brak stan.json w katalogu stanu: reset działa tylko na istniejącej pamięci automatu")
    instrumenty = {i.nazwa.upper(): i for i in plan.PASEK if i.szczyt is not None}
    instrument = instrumenty.get(str(pozycja).strip().upper())
    if instrument is None:
        raise BladResetu(f"nieznana pozycja {pozycja!r} albo bez ATH; możliwe: {', '.join(sorted(instrumenty))}")
    stan = Stan(stan_katalog)
    if stan.pusty_po_uszkodzeniu or stan.uwagi:
        raise BladResetu("stan.json uszkodzony albo odzyskany z kopii (" + "; ".join(stan.uwagi) + "): reset wstrzymany")
    stary = stan.dane["szczyty"].get(instrument.nazwa)
    # Zawsze świeże pobranie historii, bez odpowiedzi z pamięci źródeł i bez zapasu po błędzie (wyrozumiałość -1).
    pob = Pobieracz(siec, stan, teraz, [instrument.szczyt.nazwa])
    try:
        wartosc, dzien = pob.wez(instrument.szczyt, wyrozumialosc_h=-1)
    except BladZrodla as e:
        raise BladResetu(f"źródło historii {instrument.szczyt.nazwa} nie odpowiada: {e}") from e
    nowy = [wartosc, dzien]
    ostatnia = stan.dane["ostatnie"].get("pasek_" + instrument.nazwa)
    if ostatnia and ostatnia["wartosc"] > nowy[0]:  # jak w _szczyt: bieżąca dobra wartość podnosi szczyt
        nowy = [ostatnia["wartosc"], ostatnia["data"]]
    stan.dane["szczyty"][instrument.nazwa] = nowy
    # Wartości stary/nowy tylko w pamięci automatu (po N1 prywatnej), nie w dzienniku Actions.
    stan.dane.setdefault("resety_szczytow", []).append(
        {"poz": instrument.nazwa, "stary": stary, "nowy": nowy, "kiedy_utc": teraz.strftime("%Y-%m-%dT%H:%MZ")})
    stan.dane["resety_szczytow"] = stan.dane["resety_szczytow"][-20:]
    stan.zapisz()
    return stary, nowy, instrument.nazwa


def uruchom(siec, teraz, stan_katalog, pozycja):
    """(kod wyjścia, komunikat do dziennika)."""
    try:
        stary, nowy, nazwa = reset_szczytu(siec, teraz, stan_katalog, pozycja)
    except BladResetu as e:
        return 1, f"reset szczytu NIE WYKONANY: {e}"
    zmiana = "bez zmiany" if stary and list(stary) == list(nowy) else "zmieniony"
    return 0, f"reset szczytu {nazwa}: {zmiana} (wartości stary i nowy tylko w pamięci automatu)"
