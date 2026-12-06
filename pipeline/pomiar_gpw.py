"""Jednorazowy pomiar godziny publikacji archiwum notowan GPW (docs/14_spolki_makiety.md, "Zrodlo EOD GPW").

Pomiar dziala TYLKO w oknie z pipeline/opoznienia_publikacji.json, klucz `spolki.pomiar_okno`: jeden dzien
(`dzien`), od `od_min` do `do_min` minut po zamknieciu sesji GPW (17:00 czasu warszawskiego), probka co `probe_min`
minut. Poza oknem i dniem nic nie robi: nie odpytuje archiwum i nie zmienia zachowania automatu.

W oknie odpytuje archiwum o sesje tego dnia i loguje PIERWSZA probke z danymi dzisiejszej sesji (data w pliku to
`dzien`, niezerowy wolumen albo obrot). Wynik (minuty po zamknieciu) trafia do prywatnej pamieci `spolki_stan.json`,
pole `pomiar_gpw`; `spolki.py` uzywa go jako opoznienia publikacji GPW zamiast zalozenia. Plik
opoznienia_publikacji.json NIE jest edytowany automatycznie: wartosc do recznego wpisania ląduje w dzienniku.

Modul zna tylko biblioteke standardowa, wiec wyzwalacz w strona.yml uruchamia go bez instalowania zaleznosci:

    python3 -m pipeline.pomiar_gpw --czy-okno [--teraz 2026-12-07T16:30:00Z]    (wypisuje true albo false)

Dziennik jest publiczny: tylko minuta, godzina i fakt, zadnych kursow ani wolumenow.
"""
import argparse
import json
import sys
from datetime import date, datetime, time, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

CZAS = "%Y-%m-%dT%H:%M:%SZ"
ZONA = ZoneInfo("Europe/Warsaw")
ZAMKNIECIE_GPW = time(17, 0)        # zamkniecie sesji GPW, czas warszawski
MIN_SENSOWNE, MAX_SENSOWNE = 0, 240  # poza tym zakresem pomiar nie jest uzywany
KROK_ZAOKR = 5
PLIK_PARAMETROW = Path(__file__).resolve().parent / "opoznienia_publikacji.json"


def wczytaj_okno(plik=PLIK_PARAMETROW):
    return json.loads(Path(plik).read_text(encoding="utf-8"))["spolki"]["pomiar_okno"]


OKNO = wczytaj_okno()


def zamkniecie_utc(dzien):
    """Zamkniecie sesji GPW danego dnia (date) w UTC."""
    return datetime.combine(dzien, ZAMKNIECIE_GPW, ZONA).astimezone(timezone.utc)


def granice(okno=None):
    """(poczatek, koniec) okna w UTC, oba konce wlacznie."""
    okno = okno or OKNO
    zam = zamkniecie_utc(date.fromisoformat(okno["dzien"]))
    return zam + timedelta(minutes=okno["od_min"]), zam + timedelta(minutes=okno["do_min"])


def w_oknie(teraz, okno=None):
    od, do = granice(okno)
    return od <= teraz <= do


def minuty_po_zamknieciu(teraz, dzien):
    """Pelne minuty od zamkniecia, zaokraglone w gore (nie mniej niz uplynelo)."""
    sekundy = (teraz - zamkniecie_utc(dzien)).total_seconds()
    return -int(-sekundy // 60)


def zaokr_w_gore(minuty, krok=KROK_ZAOKR):
    return -(-int(minuty) // krok) * krok


def wynik(stan):
    """Zapisany pomiar (slownik) tylko gdy ma sensowna liczbe minut, inaczej None."""
    pm = (stan or {}).get("pomiar_gpw")
    if not isinstance(pm, dict):
        return None
    m = pm.get("min")
    if isinstance(m, bool) or not isinstance(m, int) or not MIN_SENSOWNE <= m <= MAX_SENSOWNE:
        return None
    return pm


def lag_gpw(stan, domyslny):
    """Opoznienie publikacji archiwum GPW w minutach po zamknieciu: zmierzone (zaokraglone w gore do 5 min, nie mniej
    niz zmierzone), a bez sensownego pomiaru zalozenie z opoznienia_publikacji.json."""
    pm = wynik(stan)
    return zaokr_w_gore(pm["min"]) if pm else domyslny


def _pomiar_dnia(stan, okno):
    pm = stan.get("pomiar_gpw")
    return pm if isinstance(pm, dict) and pm.get("dzien") == okno["dzien"] else None


def czy_probowac(teraz, stan, okno=None):
    """Czy w tej chwili trzeba zrobic probke: w oknie, bez wyniku z tego dnia, po odstepie `probe_min` (z luzem 1 min na
    rozrzut budzenia)."""
    okno = okno or OKNO
    if not w_oknie(teraz, okno):
        return False
    pm = _pomiar_dnia(stan, okno)
    if pm is None:
        return True
    if wynik({"pomiar_gpw": pm}):
        return False
    try:
        ost = datetime.strptime(pm["ost"], CZAS).replace(tzinfo=timezone.utc)
    except (KeyError, ValueError, TypeError):
        return True
    return teraz < ost or teraz - ost >= timedelta(minutes=okno["probe_min"] - 1)


def _godz(t):
    return t.astimezone(ZONA).strftime("%H:%M")


def probuj(teraz, stan, pobierz, dziennik, okno=None):
    """Jedna probka, gdy `czy_probowac`. `pobierz(data)` zwraca slownik jak `parsuj_archiwum_xls` albo rzuca wyjatek
    (klasa o nazwie NiePublikowane: archiwum bez tej sesji; inny wyjatek: blad zrodla). Zmienia `stan` i dopisuje do
    `dziennik`. Zwraca True, gdy stan sie zmienil (trzeba go zapisac)."""
    okno = okno or OKNO
    if not czy_probowac(teraz, stan, okno):
        return False
    dzien = date.fromisoformat(okno["dzien"])
    pm = _pomiar_dnia(stan, okno) or {"dzien": okno["dzien"], "proby": 0, "min": None}
    poprzednia = pm.get("ost")
    pm["proby"] = int(pm.get("proby", 0)) + 1
    pm["ost"] = teraz.strftime(CZAS)
    stan["pomiar_gpw"] = pm
    minuty = minuty_po_zamknieciu(teraz, dzien)
    etykieta = f"pomiar GPW, proba {pm['proby']} o {_godz(teraz)} ({minuty} min po zamknieciu)"
    try:
        arch = pobierz(dzien)
    except Exception as e:  # NiePublikowane i BladZrodla: nie importujemy ich tu, modul ma byc lekki
        if type(e).__name__ == "NiePublikowane":
            dziennik.append(f"{etykieta}: archiwum bez sesji {dzien.isoformat()}")
        else:
            dziennik.append(f"{etykieta}: blad zrodla ({type(e).__name__}), ponowie")
        return True
    wiersze = arch.get("wiersze") or []
    if arch.get("data") != dzien:
        dziennik.append(f"{etykieta}: plik z inna sesja niz {dzien.isoformat()}")
    elif not arch.get("ma_aktywnosc"):
        dziennik.append(f"{etykieta}: plik bez kolumn wolumenu i obrotu, nie da sie ocenic")
    elif not any((w.get("wolumen") or 0) > 0 or (w.get("obrot") or 0) > 0 for w in wiersze):
        dziennik.append(f"{etykieta}: sesja jest, ale bez obrotu")
    else:
        pm["min"] = minuty
        pm["zaokr_min"] = zaokr_w_gore(minuty)
        pm["godz_wa"] = _godz(teraz)
        pm["poprz_wa"] = _godz(datetime.strptime(poprzednia, CZAS).replace(tzinfo=timezone.utc)) if poprzednia else None
        dziennik.append(f"{etykieta}: PIERWSZA probka z danymi sesji {dzien.isoformat()}")
        dziennik += opis_wyniku(pm)
    return True


def opis_wyniku(pm):
    """Wiersze do dziennika i podsumowania przebiegu (bez kursow)."""
    m = pm["min"]
    gdzie = f"miedzy {pm['poprz_wa']} a {pm['godz_wa']}" if pm.get("poprz_wa") else f"najpozniej {pm['godz_wa']}"
    return [f"WYNIK pomiaru GPW {pm['dzien']}: dane od {gdzie} czasu warszawskiego, czyli {m} min po zamknieciu "
            f"o 17:00 (rozdzielczosc probki ok. 5 min, po {pm['proby']} probach)",
            f"DO RECZNEGO WPISANIA: pipeline/opoznienia_publikacji.json, spolki.gpw_publikacja_po_zamknieciu_min = "
            f"{zaokr_w_gore(m)} (pomiar uzywany juz teraz z pamieci prywatnej)"]


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--czy-okno", action="store_true", help="wypisz true, gdy teraz trwa okno pomiaru")
    p.add_argument("--teraz", help="udawana chwila UTC, np. 2026-12-07T16:30:00Z")
    a = p.parse_args(argv)
    teraz = (datetime.strptime(a.teraz, CZAS).replace(tzinfo=timezone.utc) if a.teraz
             else datetime.now(timezone.utc).replace(microsecond=0))
    print("true" if w_oknie(teraz) else "false")
    return 0


if __name__ == "__main__":
    sys.exit(main())
