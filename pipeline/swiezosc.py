"""Jedna reguła świeżości wg kalendarza rynku (docs/01_ekrany.md, "Świeżość wartości").

Pipeline liczy chwile (UTC), od których wartość jest o jedną sesję w tyle (`szara_od_utc`) i o dwie sesje i więcej
(`zolta_od_utc`, tylko rentowności). Tablica porównuje z nimi swój zegar, więc kolor zmienia się o właściwej porze
także między odświeżeniami pliku.

- Notowania paska: szara od otwarcia kolejnej sesji giełdy (kursy NBP: od fixingu ok. 12:00 następnego dnia roboczego,
  EBC: ok. 16:00). Kryptowaluty: reguła godziny jest w rdzeniu.
- Rentowności: kolejna sesja kraju plus typowe opóźnienie publikacji źródła (`opoznienia_publikacji.json`).
"""
import json
from datetime import datetime, time, timedelta, timezone
from functools import lru_cache
from pathlib import Path
from zoneinfo import ZoneInfo

import pandas as pd

from .zrodla.kalendarze import GIELDY, _kalendarz, zapis

LAGI = json.loads((Path(__file__).with_name("opoznienia_publikacji.json")).read_text(encoding="utf-8"))["zrodla"]
POLE_RANO_H = 12  # opóźnienie od tylu godzin = publikacja następnego dnia roboczego
WARSZAWA = ZoneInfo("Europe/Warsaw")
FRANKFURT = ZoneInfo("Europe/Berlin")
FIXING_NBP = time(12, 0)  # tabela kursów średnich NBP
FIXING_EBC = time(16, 0)  # kursy referencyjne EBC


@lru_cache(maxsize=64)
def dni_sesji(nazwa, dzien):
    """[(data, otwarcie UTC, zamknięcie UTC)] giełdy `nazwa` w oknie ±40 dni od `dzien` (date)."""
    od = (dzien - timedelta(days=40)).isoformat()
    do = (dzien + timedelta(days=40)).isoformat()
    kal = _kalendarz(nazwa, od, do)
    wynik = []
    for d in kal.sessions:
        wynik.append((d.date(), kal.session_open(d).to_pydatetime().astimezone(timezone.utc),
                      kal.session_close(d).to_pydatetime().astimezone(timezone.utc)))
    return wynik


def _indeks(dni, data):
    """Indeks ostatniej sesji nie późniejszej niż `data`; None, gdy takiej nie ma."""
    ostatni = None
    for i, (d, _, _) in enumerate(dni):
        if d <= data:
            ostatni = i
    return ostatni


def termin_publikacji(dni, i, lag_h):
    """Chwila, od której wartość z sesji `i` powinna być opublikowana: zamknięcie + opóźnienie. Przy opóźnieniu
    od POLE_RANO_H termin wypada w dniu roboczym giełdy (weekend i święto przesuwają go na następny dzień sesji)."""
    t = dni[i][2] + timedelta(hours=lag_h)
    if lag_h >= POLE_RANO_H:
        dni_robocze = {d for d, _, _ in dni}
        for _ in range(10):
            if t.date() in dni_robocze:
                break
            t += timedelta(days=1)
    return t


def rentownosc(kod, zrodlo, data, teraz):
    """(szara_od, zolta_od) jako napisy UTC albo None (źródło bez znanego opóźnienia, miesięczne, brak sesji)."""
    pomiar = LAGI.get(zrodlo)
    nazwa = GIELDY.get(kod)
    if pomiar is None or nazwa is None:
        return None
    dni = dni_sesji(nazwa, teraz.date())
    i = _indeks(dni, data)
    if i is None or i + 2 >= len(dni):
        return None
    return zapis(termin_publikacji(dni, i + 1, pomiar["lag_h"])), zapis(termin_publikacji(dni, i + 2, pomiar["lag_h"]))


def _fixing(dni, i, godzina, strefa):
    d = dni[i][0]
    return datetime.combine(d, godzina, tzinfo=strefa).astimezone(timezone.utc)


def pasek(gielda, zrodlo, data, teraz):
    """`szara_od_utc` notowania z paska (napis UTC) albo None (np. kryptowaluty: gielda None)."""
    if gielda is None:
        return None
    if zrodlo.startswith("nbp_") or zrodlo.startswith("ebc_"):
        nbp = zrodlo.startswith("nbp_")
        dni = dni_sesji("XWAR" if nbp else "XETR", teraz.date())
        i = _indeks(dni, data)
        if i is None or i + 1 >= len(dni):
            return None
        return zapis(_fixing(dni, i + 1, FIXING_NBP, WARSZAWA) if nbp else _fixing(dni, i + 1, FIXING_EBC, FRANKFURT))
    dni = dni_sesji(gielda, teraz.date())
    i = _indeks(dni, data)
    if i is None or i + 1 >= len(dni):
        return None
    return zapis(dni[i + 1][1])
