"""Okna odświeżania tuż po otwarciu rynków paska notowań (docs/09_odswiezanie.md).

Zwykle automat odświeża dane najwyżej co ok. 25 minut. Tuż po otwarciu sesji pierwsze ceny pojawiają się w ciągu
minut, więc w pierwszych 35 minutach po otwarciu każdego rynku z paska dane budujemy od nowa po każdym z punktów
+2, +7, +15 i +30 minut (cron-job.org budzi automat co 5 minut, zmierzona mediana odstępu 5,0 min, więc każdy punkt
łapie się w ciągu kilku minut). GPW nie ma okna po otwarciu: WIG, WIG20, mWIG40 i sWIG80 GPW Benchmark publikuje
dopiero po sesji (18:01-18:46 UTC, audyt 12.2026, A4), więc odświeżanie o 9:00 niczego nie przynosi. Godziny otwarcia z kalendarzy giełd
(święta, zmiany czasu), kontrakty na złoto, srebro i ropę: niedziela-czwartek 18:00 czasu Nowego Jorku (święta
CME pomijamy, w święto okno tylko niepotrzebnie odświeży dane).

Te same punkty obowiązują po każdym fixingu kursów (NBP ok. 12:00 czasu warszawskiego, EBC ok. 16:00 czasu
frankfurckiego, w dni robocze giełd) oraz po typowej godzinie publikacji rentowności każdego kraju z dziennym źródłem
(pipeline/swiezosc.py, pipeline/opoznienia_publikacji.json). Rodzaje okien: "pasek" (kursy paska od nowa), "10y"
(źródła dziennych rentowności od nowa) i "kalendarz" (terminy publikacji wyników z kalendarz_terminy.yaml: wartości
kalendarza od nowa, `--wymus-kalendarz`).

    python -m pipeline.okna_otwarcia --teraz 2026-12-04T08:05:00Z --wygenerowano 2026-12-04T07:50:00Z
drukuje "okno=true" albo "okno=false" (do GITHUB_OUTPUT).
"""
import argparse
from datetime import datetime, timedelta, timezone
from zoneinfo import ZoneInfo

from . import swiezosc
from .plan_zrodel import DZIENNE
from .zrodla.kalendarze import GIELDY as GIELDY_KRAJOW, sesje

# Giełdy rynków z paska, które publikują ceny w sesji: Xetra (DAX, MDAX, STOXX600), Nowy Jork, Tokio, Seul,
# Londyn (ropa Brent). Bez GPW: indeksy GPW są dostępne dopiero po sesji.
GIELDY = ("XETR", "XNYS", "XTKS", "XKRX", "XLON")
PUNKTY_MIN = (2, 7, 15, 30)
# Decyzje banków z godziną (komunikaty prasowe, pipeline/zrodla/komunikaty.py): dodatkowo co 5 minut od 5 minut przed
# terminem do 30 minut po nim, żeby komunikat trafił do kalendarza w minucie publikacji.
PUNKTY_BANKOW_MIN = tuple(range(-5, 31, 5))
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


def fixingi(teraz, wstecz=timedelta(hours=2)):
    """Fixingi kursów między `teraz - wstecz` a `teraz`: NBP ok. 12:00 Warszawa (dni robocze GPW), EBC ok. 16:00 Frankfurt."""
    wynik = []
    for nazwa, kalendarz, godzina, strefa in (("NBP", "XWAR", swiezosc.FIXING_NBP, swiezosc.WARSZAWA),
                                               ("EBC", "XETR", swiezosc.FIXING_EBC, swiezosc.FRANKFURT)):
        for dzien, _, _ in swiezosc.dni_sesji(kalendarz, teraz.date()):
            a = datetime.combine(dzien, godzina, tzinfo=strefa).astimezone(timezone.utc)
            if teraz - wstecz <= a <= teraz:
                wynik.append(("FIXING " + nazwa, a))
    return wynik


def publikacje_10y(teraz, wstecz=timedelta(hours=2)):
    """Terminy publikacji dziennych rentowności (zamknięcie sesji kraju + typowe opóźnienie źródła) w oknie wstecz."""
    wynik = []
    for kod, ogniwa in DZIENNE.items():
        nazwa = GIELDY_KRAJOW.get(kod)
        for zrodlo in ogniwa[:1]:  # tylko główne źródło kraju
            pomiar = swiezosc.LAGI.get(zrodlo.nazwa)
            if pomiar is None or nazwa is None:
                continue
            dni = swiezosc.dni_sesji(nazwa, teraz.date())
            for i in range(len(dni)):
                a = swiezosc.termin_publikacji(dni, i, pomiar["lag_h"])
                if teraz - wstecz <= a <= teraz:
                    wynik.append(("10Y " + kod, a))
    return wynik


def publikacje_kalendarza(teraz, wstecz=timedelta(hours=2), plik=None):
    """Terminy publikacji pozycji kalendarza z polem `wartosc` (pipeline/kalendarz_terminy.yaml): termin plus szacowane
    opoznienie zrodla (`kalendarz_min` w opoznienia_publikacji.json). Termin z YAML, bez poprawek z iCal."""
    from . import kalendarz_auto
    lag = swiezosc._POMIARY.get("kalendarz_min", {})
    wynik = []
    for id_, utc, zrodlo in kalendarz_auto.terminy_publikacji(*([plik] if plik else [])):
        a = utc + timedelta(minutes=lag.get(zrodlo, 0))
        if teraz - wstecz <= a <= teraz:
            wynik.append(("KAL " + id_, a))
    return wynik


def cykl_bankow(teraz, plik=None):
    """Punkty cykliczne decyzji banków (pozycje `rodzaj: bank` z godziną, źródło `stopy`): (rynek, czas, "kalendarz")."""
    from . import kalendarz_auto
    wynik = []
    for id_, utc, zrodlo in kalendarz_auto.terminy_publikacji(*([plik] if plik else [])):
        if zrodlo != "stopy":
            continue
        for minuty in PUNKTY_BANKOW_MIN:
            p = utc + timedelta(minutes=minuty)
            if p <= teraz and teraz - p <= timedelta(minutes=OKNO_MIN):
                wynik.append(("BANK " + id_, p, "kalendarz"))
    return wynik


def punkty_odswiezenia(teraz):
    """Punkty (rynek, czas, rodzaj), które już minęły i są nie starsze niż OKNO_MIN minut."""
    wynik = []
    zdarzenia = ([(r, a, "pasek") for r, a in otwarcia(teraz)] + [(r, a, "pasek") for r, a in fixingi(teraz)]
                 + [(r, a, "10y") for r, a in publikacje_10y(teraz)]
                 + [(r, a, "kalendarz") for r, a in publikacje_kalendarza(teraz)])
    for rynek, a, rodzaj in zdarzenia:
        for minuty in PUNKTY_MIN:
            p = a + timedelta(minutes=minuty)
            if p <= teraz and teraz - p <= timedelta(minutes=OKNO_MIN):
                wynik.append((rynek, p, rodzaj))
    return wynik + cykl_bankow(teraz)


def potrzebne(teraz, wygenerowano):
    """(True, opis, rodzaje), gdy od ostatniego zbudowania danych minął punkt odświeżenia: otwarcie rynku, fixing,
    termin publikacji rentowności albo wyniku w kalendarzu. `rodzaje` to zbiór {"pasek", "10y", "kalendarz"} źródeł do pobrania od nowa."""
    nowe = [(r, p, k) for r, p, k in punkty_odswiezenia(teraz) if wygenerowano is None or wygenerowano < p]
    if not nowe:
        return False, "", set()
    rynek, p, _ = max(nowe, key=lambda x: x[1])
    return True, f"{rynek}: punkt {p.strftime(CZAS)}", {k for _, _, k in nowe}


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--teraz")
    a.add_argument("--wygenerowano")
    a = a.parse_args()
    czas = lambda t: datetime.strptime(t, CZAS).replace(tzinfo=timezone.utc)
    teraz = czas(a.teraz) if a.teraz else datetime.now(timezone.utc)
    trzeba, opis, rodzaje = potrzebne(teraz, czas(a.wygenerowano) if a.wygenerowano else None)
    print("okno=" + ("true" if trzeba else "false"))
    print("okno_pasek=" + ("true" if "pasek" in rodzaje else "false"))
    print("okno_10y=" + ("true" if "10y" in rodzaje else "false"))
    print("okno_kalendarz=" + ("true" if "kalendarz" in rodzaje else "false"))
    if opis:
        print("okno_opis=" + opis)


if __name__ == "__main__":
    main()
