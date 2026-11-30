"""Wzorce golden ekranów: PNG 128x64 prosto z zatwierdzonych makiet.

    python tools/golden/generuj.py             zapisuje tests/golden/ (świadoma aktualizacja wzorca)
    python tools/golden/generuj.py --sprawdz   porównuje repo z makietami, niczego nie zmienia

Lista przypadków wynika z docs/04_symulator.md. tests/golden/przypadki.json mówi dla każdego obrazka,
z jakiej makiety, z jakimi przełącznikami i dla jakiej chwili powstał: testy ekranów (Etap 3)
karmią rdzeń C++ tymi samymi danymi.
"""
import argparse
import json
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timedelta
from pathlib import Path

from PIL import Image, ImageChops

KORZEN = Path(__file__).resolve().parents[2]
GOLDEN = KORZEN / "tests" / "golden"
EKRANY = GOLDEN / "ekrany"
MANIFEST = GOLDEN / "przypadki.json"
RENDER = KORZEN / "tools" / "podglad" / "render_png.py"
MAKIETY = KORZEN / "design" / "finalna"


def utc(rok, miesiac, dzien, godzina, minuta=0, sekunda=0.0):
    """Czas UTC jako datetime bez strefy (wszystko w tym pliku jest w UTC)."""
    return datetime(rok, miesiac, dzien, godzina, minuta) + timedelta(seconds=sekunda)


def iso(t):
    return t.strftime("%Y-%m-%dT%H:%M:%S.") + "%03dZ" % (t.microsecond // 1000)


def przypadek(nazwa, makieta, przelaczniki, czas_makiety, czas_ekranu=None):
    return {
        "nazwa": nazwa,
        "makieta": makieta,
        "przelaczniki": przelaczniki,
        # Zamrożony zegar makiety (z niego makieta bierze datę).
        "czas_makiety_utc": iso(czas_makiety),
        # Chwila, którą pokazuje ekran: tę dostaje rdzeń jako now_utc.
        "czas_ekranu_utc": iso(czas_ekranu or czas_makiety),
    }


def przypadki():
    lista = []

    # Dzień: wtorek 1.12.2026, czas zimowy (Warszawa = UTC+1).
    for godzina in ("08:45", "15:42", "16:55", "17:02", "21:30"):
        h, m = map(int, godzina.split(":"))
        for stan in ("ok", "stare", "awaria"):
            lista.append(przypadek(f"dzien_{h:02d}{m:02d}_{stan}", "F1_Dzien",
                                   {"godzina": godzina, "stan_danych": stan}, utc(2026, 12, 1, h - 1, m)))

    # Rentowności opóźnione (żółte, z datą) i miesięczne (MIES.): godziny, w których rotacja je pokazuje.
    # Czas warszawski = UTC+1.
    for nazwa, dzien, h in (("opoznione", 1, 12), ("opoznione_tr", 1, 13), ("mies_lv", 2, 20),
                            ("mies_lt_lu", 2, 21)):
        lista.append(przypadek(f"dzien_10y_{nazwa}", "F1_Dzien", {"godzina": f"{h:02d}:15", "stan_danych": "ok"},
                               utc(2026, 12, dzien, h - 1, 15)))

    # Próg świeżości w dniach roboczych: dane z czwartku 3.12 są w poniedziałek 7.12 jeszcze białe,
    # we wtorek 8.12 już żółte.
    for nazwa, dzien, h in (("poniedzialek", 7, 8), ("wtorek", 8, 7), ("mies_cr", 7, 18)):
        lista.append(przypadek(f"dzien_10y_{nazwa}", "F1_Dzien",
                               {"godzina": f"{h:02d}:15", "stan_danych": "ok", "swieze_z": "2026-12-03"},
                               utc(2026, 12, dzien, h - 1, 15)))

    # Brak dostępu do prywatnego repo (token): bieżące, opóźnione i miesięczne wiersze.
    for nazwa, dzien, h in (("token", 1, 15), ("token_mies", 2, 21)):
        lista.append(przypadek(f"dzien_{nazwa}", "F1_Dzien", {"godzina": f"{h:02d}:15", "stan_danych": "token"},
                               utc(2026, 12, dzien, h - 1, 15)))

    # Sekundnik z paskiem minuty (tylko NOTOWANIA): chwila z opisu i koniec minuty.
    for nazwa, sekunda in (("sekundnik", 27.4), ("pasek_koniec", 59.9)):
        lista.append(przypadek(f"dzien_{nazwa}", "F1_Dzien", {"godzina": "15:42", "stan_danych": "ok"},
                               utc(2026, 12, 1, 14, 42, sekunda)))

    # Mapa: 15. dzień miesiąca. Sekundy różne, żeby w ramce były różne pary miast i obie fazy migania.
    # Uwaga: mapa w makiecie źle rysuje noc wokół równonocy (docs/07, M1), te cztery miesiące są poprawne.
    miesiace = (("styczen", 1, 1), ("kwiecien", 4, 2), ("lipiec", 7, 2), ("listopad", 11, 1))
    numer = 0
    for nazwa, miesiac, przesuniecie in miesiace:
        for h in (3, 12, 21):
            sekunda = 4 * (numer % 6) + 0.5 * (numer % 2)
            lista.append(przypadek(f"mapa_{nazwa}_{h:02d}00", "F2_Mapa",
                                   {"godzina": f"{h:02d}:00", "miesiac": nazwa, "animacja": "nie"},
                                   utc(2026, miesiac, 15, h - przesuniecie, 0, sekunda)))
            numer += 1

    # Księżyc i niebo: noc z 29.11.2026, kilka faz i wszystkie scenariusze pogody.
    wieczor = utc(2026, 11, 29, 22, 14)
    dni = (("dzis", 0), ("+4 dni", 4), ("+8 dni", 8), ("+11 dni", 11), ("+15 dni", 15), ("+22 dni", 22))
    for dzien, ile in dni:
        for pogoda in ("pogodnie", "cirrusy", "mgla", "przejasnienia", "pochmurno"):
            lista.append(przypadek(f"niebo_{ile:02d}d_{pogoda}", "F3_Niebo",
                                   {"godzina": "23:14", "dzien": dzien, "pogoda": pogoda},
                                   wieczor, wieczor + timedelta(days=ile)))
    # Po północy obowiązuje data wieczoru (docs/07, M5): zegar makiety zostaje na 29.11.
    for pogoda in ("pogodnie", "przejasnienia"):
        lista.append(przypadek(f"niebo_00d_{pogoda}_0200", "F3_Niebo",
                               {"godzina": "02:00", "dzien": "dzis", "pogoda": pogoda},
                               utc(2026, 11, 29, 22, 0), utc(2026, 11, 30, 1, 0)))

    # Ikony pogody: deszcz i śnieg (przy śniegu termometr niebieski).
    for pogoda in ("deszcz", "snieg"):
        lista.append(przypadek(f"niebo_00d_{pogoda}", "F3_Niebo",
                               {"godzina": "23:14", "dzien": "dzis", "pogoda": pogoda}, wieczor))
    # Sekundy na zegarze nieba (pozostałe przypadki nieba mają ":00").
    lista.append(przypadek("niebo_00d_sekundy", "F3_Niebo",
                           {"godzina": "23:14", "dzien": "dzis", "pogoda": "pogodnie"},
                           utc(2026, 11, 29, 22, 14, 37)))

    # Układ Słoneczny: makieta liczy pozycje na 21:00 UTC wybranego dnia.
    teraz = utc(2026, 11, 29, 21, 0)
    for nazwa, data, ile in (("dzis", "dzis", 0), ("6mies", "+6 mies.", 182), ("5lat", "+5 lat", 1826)):
        lista.append(przypadek(f"uklad_{nazwa}", "F4_Uklad", {"data": data}, teraz, teraz + timedelta(days=ile)))
    for nazwa, sekunda in (("sekundy_09", 9), ("sekundy_58", 58)):
        czas = teraz + timedelta(seconds=sekunda)
        lista.append(przypadek(f"uklad_{nazwa}", "F4_Uklad", {"data": "dzis"}, czas))
    # Ekran świąteczny (czas warszawski = UTC+1). Cała animacja zależy od chwili, więc ułamki sekund
    # wybierają położenie sań, klatkę reniferów, fajerwerki i spadającą gwiazdę.
    swieta = (
        ("odliczanie", (2026, 12, 1), 12, 0, 20.3, "snieg"),
        ("gwiazda", (2026, 12, 1), 12, 0, 0.3, "snieg"),
        ("sanie_rano", (2026, 12, 3), 7, 30, 5.3, "pogodnie"),
        ("mikolajki", (2026, 12, 6), 15, 0, 3.1, "zachmurzenie"),
        ("dwa_dni", (2026, 12, 22), 10, 30, 8.9, "pogodnie"),
        ("przejasnienia_dzien", (2026, 12, 4), 15, 59, 12.0, "przejasnienia"),
        ("jutro", (2026, 12, 23), 16, 0, 7.5, "przejasnienia"),
        ("wigilia", (2026, 12, 24), 18, 0, 2.2, "pogodnie"),
        ("swieta", (2026, 12, 25), 8, 0, 11.0, "mgla"),
        ("do_sylwestra", (2026, 12, 27), 12, 30, 0.4, "deszcz"),
        ("jeden_dzien", (2026, 12, 30), 14, 0, 14.7, "snieg"),
        ("sylwester", (2026, 12, 31), 20, 0, 1.0, "pogodnie"),
        ("fajerwerki", (2026, 12, 31), 14, 0, 2.9, "snieg"),
        ("nowy_rok", (2027, 1, 1), 11, 0, 6.0, "zachmurzenie"),
        ("data_02", (2027, 1, 2), 13, 0, 1.7, "snieg"),
        ("data_05", (2027, 1, 5), 13, 30, 9.2, "pogodnie"),
        ("trzech_kroli", (2027, 1, 6), 13, 30, 4.4, "snieg"),
    )
    for nazwa, (rok, miesiac, dzien), h, m, s, pogoda in swieta:
        lista.append(przypadek(f"swieta_{nazwa}", "F5_Swieta", {"pogoda": pogoda}, utc(rok, miesiac, dzien, h - 1, m, s)))
    return lista


def renderuj(p, cel):
    polecenie = [sys.executable, str(RENDER), str(MAKIETY / (p["makieta"] + ".dc.html")),
                 json.dumps(p["przelaczniki"]), p["czas_makiety_utc"], str(cel)]
    wynik = subprocess.run(polecenie, capture_output=True, text=True, errors="replace")
    if wynik.returncode != 0:
        raise RuntimeError(f"{p['nazwa']}: {wynik.stderr.strip()[-1500:]}")


def tresc_manifestu(lista):
    return json.dumps(lista, ensure_ascii=False, indent=1) + "\n"


def te_same_diody(a, b):
    with Image.open(a) as x, Image.open(b) as y:
        return x.size == y.size and ImageChops.difference(x.convert("RGB"), y.convert("RGB")).getbbox() is None


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sprawdz", action="store_true", help="tylko porównaj, nic nie zapisuj")
    args = parser.parse_args()
    lista = przypadki()
    nazwy = [p["nazwa"] + ".png" for p in lista]
    assert len(set(nazwy)) == len(nazwy), "powtorzona nazwa przypadku"

    with tempfile.TemporaryDirectory() as tymczasowy:
        cel = Path(tymczasowy) if args.sprawdz else EKRANY
        cel.mkdir(parents=True, exist_ok=True)
        with ThreadPoolExecutor(max_workers=8) as pula:
            list(pula.map(lambda p: renderuj(p, cel / (p["nazwa"] + ".png")), lista))

        if not args.sprawdz:
            for stary in EKRANY.glob("*.png"):
                if stary.name not in nazwy:
                    stary.unlink()
                    print("usuniety nieuzywany wzorzec:", stary.name)
            MANIFEST.write_text(tresc_manifestu(lista), encoding="utf-8", newline="\n")
            print(f"zapisane wzorce: {len(lista)} w {EKRANY.relative_to(KORZEN)}")
            return

        bledy = []
        jest = MANIFEST.read_text(encoding="utf-8").replace("\r\n", "\n") if MANIFEST.exists() else None
        if jest != tresc_manifestu(lista):
            bledy.append("przypadki.json nieaktualny")
        bledy += [f"zbedny plik: {p.name}" for p in sorted(EKRANY.glob("*.png")) if p.name not in nazwy]
        for nazwa in nazwy:
            if not (EKRANY / nazwa).exists():
                bledy.append(f"brak wzorca: {nazwa}")
            elif not te_same_diody(EKRANY / nazwa, cel / nazwa):
                bledy.append(f"rozni sie od makiety: {nazwa}")
        if bledy:
            sys.exit("\n".join(bledy) + "\nSwiadoma aktualizacja: python tools/golden/generuj.py")
        print(f"wzorce zgodne z makietami: {len(lista)}")


if __name__ == "__main__":
    main()
