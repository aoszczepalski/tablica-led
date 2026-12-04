"""Okna odświeżania tuż po otwarciu rynków paska notowań (docs/09_odswiezanie.md).

Zwykle automat odświeża dane najwyżej co ok. 25 minut. Tuż po otwarciu sesji pierwsze ceny pojawiają się w ciągu
minut, więc w pierwszych 35 minutach po otwarciu każdego rynku z paska dane budujemy od nowa po każdym z punktów
+2, +7, +15 i +30 minut (przy budzeniu co 10 minut: przy każdym budzeniu). Godziny otwarcia z kalendarzy giełd
(święta, zmiany czasu), kontrakty na złoto, srebro i ropę: niedziela-czwartek 18:00 czasu Nowego Jorku (święta
CME pomijamy, w święto okno tylko niepotrzebnie odświeży dane).

    python -m pipeline.okna_otwarcia --teraz 2026-12-04T08:05:00Z --wygenerowano 2026-12-04T07:50:00Z
drukuje "okno=true" albo "okno=false" (do GITHUB_OUTPUT).
"""
import argparse
from datetime import datetime, timedelta, timezone
from zoneinfo import ZoneInfo

from .zrodla.kalendarze import sesje

# Giełdy rynków z paska: GPW, Xetra (DAX, MDAX, STOXX600), Nowy Jork, Tokio, Seul.
GIELDY = ("XWAR", "XETR", "XNYS", "XTKS", "XKRX")
PUNKTY_MIN = (2, 7, 15, 30)
OKNO_MIN = 45  # punkt starszy niż tyle minut już nie wymusza odświeżenia
CZAS = "%Y-%m-%dT%H:%M:%SZ"
NOWY_JORK = ZoneInfo("America/New_York")


def otwarcia(teraz, wstecz=timedelta(hours=2)):
    """Chwile otwarcia (UTC, pierwszy odcinek dnia) między `teraz - wstecz` a `teraz`: lista (rynek, czas)."""
    wynik = []
    for gielda in GIELDY:
        poprzedni = None
        for a, _ in sesje(gielda, teraz - wstecz - timedelta(days=1), teraz + timedelta(hours=1)):
            # Druga część dnia (po przerwie, np. Tokio w czasie do 2024) to nie jest otwarcie rynku.
            if poprzedni is not None and a - poprzedni < timedelta(hours=6):
                poprzedni = a
                continue
            poprzedni = a
            if teraz - wstecz <= a <= teraz:
                wynik.append((gielda, a))
    # Kontrakty terminowe: niedziela-czwartek 18:00 w Nowym Jorku.
    dzien = (teraz - wstecz).astimezone(NOWY_JORK).date() - timedelta(days=1)
    for _ in range(4):
        if dzien.weekday() in (6, 0, 1, 2, 3):
            a = datetime(dzien.year, dzien.month, dzien.day, 18, tzinfo=NOWY_JORK).astimezone(timezone.utc)
            if teraz - wstecz <= a <= teraz:
                wynik.append(("KONTRAKTY", a))
        dzien += timedelta(days=1)
    return wynik


def punkty_odswiezenia(teraz):
    """Punkty (rynek, czas), które już minęły i są nie starsze niż OKNO_MIN minut."""
    wynik = []
    for rynek, a in otwarcia(teraz):
        for minuty in PUNKTY_MIN:
            p = a + timedelta(minutes=minuty)
            if p <= teraz and teraz - p <= timedelta(minutes=OKNO_MIN):
                wynik.append((rynek, p))
    return wynik


def potrzebne(teraz, wygenerowano):
    """True, gdy od ostatniego zbudowania danych minął punkt odświeżenia jakiegoś rynku. Drugi element to opis."""
    nowe = [(r, p) for r, p in punkty_odswiezenia(teraz) if wygenerowano is None or wygenerowano < p]
    if not nowe:
        return False, ""
    rynek, p = max(nowe, key=lambda x: x[1])
    return True, f"{rynek}: punkt {p.strftime(CZAS)}"


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--teraz")
    a.add_argument("--wygenerowano")
    a = a.parse_args()
    czas = lambda t: datetime.strptime(t, CZAS).replace(tzinfo=timezone.utc)
    teraz = czas(a.teraz) if a.teraz else datetime.now(timezone.utc)
    trzeba, opis = potrzebne(teraz, czas(a.wygenerowano) if a.wygenerowano else None)
    print("okno=" + ("true" if trzeba else "false"))
    if opis:
        print("okno_opis=" + opis)


if __name__ == "__main__":
    main()
