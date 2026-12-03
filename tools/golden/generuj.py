"""Wzorce golden ekranów: PNG 128x64 prosto z zatwierdzonych makiet.

    python tools/golden/generuj.py             zapisuje tests/golden/ (świadoma aktualizacja wzorca)
    python tools/golden/generuj.py --sprawdz   porównuje repo z makietami, niczego nie zmienia

Lista przypadków wynika z docs/04_symulator.md. tests/golden/przypadki.json mówi dla każdego obrazka,
z jakiej makiety, z jakimi przełącznikami i dla jakiej chwili powstał: testy ekranów (Etap 3)
karmią rdzeń C++ tymi samymi danymi.
"""
import argparse
import json
import os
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


# Wzorce od właściciela: nazwa pliku niebo_*.png, data, godzina warszawska, pogoda.
PACZKA_F5 = (
    ("2112_0700_wenus", (2026, 12, 21), 7, 0, "pogodnie"),
    ("2412_0800_wschod", (2026, 12, 24), 8, 0, "pogodnie"),
    ("2412_1130_poludnie", (2026, 12, 24), 11, 30, "pogodnie"),
    ("2412_1500_zlota", (2026, 12, 24), 15, 0, "pogodnie"),
    ("2412_1530_zachod", (2026, 12, 24), 15, 30, "pogodnie"),
    ("2412_1600_gwiazdka", (2026, 12, 24), 16, 0, "pogodnie"),
    ("2412_1800_pelnia_nad_domkiem", (2026, 12, 24), 18, 0, "pogodnie"),
    ("2412_2100_noc", (2026, 12, 24), 21, 0, "pogodnie"),
    ("1212_1600_sierp", (2026, 12, 12), 16, 0, "pogodnie"),
    ("0301_0800_sierp_rano", (2027, 1, 3), 8, 0, "pogodnie"),
    ("3112_2100_fajerwerki", (2026, 12, 31), 21, 0, "pogodnie"),
    ("0612_1100_ksiezyc_w_dzien", (2026, 12, 6), 11, 0, "pogodnie"),
    ("2412_1530_przejasnienia", (2026, 12, 24), 15, 30, "przejasnienia"),
    ("2412_1130_snieg", (2026, 12, 24), 11, 30, "snieg"),
    ("2412_2000_zachmurzenie", (2026, 12, 24), 20, 0, "zachmurzenie"),
    ("2412_1130_mgla", (2026, 12, 24), 11, 30, "mgla"),
)


def przypadek_f5(nazwa, dzien, h, m, pogoda, sanie="brak", t=21000):
    rok, miesiac, d = dzien
    return przypadek(f"swieta_{nazwa}", "F5_niebo_geochron", {"pogoda": pogoda, "sanie": sanie, "t": t},
                     utc(rok, miesiac, d, h - 1, m, 12))


def sprawdz_paczke(tymczasowy):
    """Makieta F5 bez odstępstw musi dawać dokładnie obrazki od właściciela."""
    bledy = []
    for nazwa, dzien, h, m, pogoda in PACZKA_F5:
        p = przypadek_f5("paczka_" + nazwa, dzien, h, m, pogoda)
        plik = tymczasowy / (p["nazwa"] + ".png")
        renderuj(p, plik, bez_odstepstw=True)
        if not te_same_diody(MAKIETY / "podglad_niebo" / f"niebo_{nazwa}.png", plik):
            bledy.append(f"makieta F5 nie daje obrazka z paczki: niebo_{nazwa}.png")
    return bledy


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

    # Pasek notowań w ruchu (migawki rdzenia): przesunięcie wynika z czasu na ekranie, 28 px/s.
    for ms in (9000, 24000, 44000, 46000, 51000, 56000):
        lista.append(przypadek(f"dzien_pasek_{ms // 1000:02d}s", "F1_Dzien",
                               {"godzina": "15:42", "stan_danych": "ok", "na_ekranie_ms": ms},
                               utc(2026, 12, 1, 14, 42)))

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
    # Ekran świąteczny F5 (czas warszawski = UTC+1). Najpierw chwile z paczki właściciela
    # (design/finalna/podglad_niebo: bez sań, zegar animacji 21 s, sekunda 12).
    for nazwa, dzien, h, m, pogoda in PACZKA_F5:
        lista.append(przypadek_f5("niebo_" + nazwa, dzien, h, m, pogoda))
    # Dodatkowe: sanie w obie strony w różnym świetle, deszcz, pozostałe napisy i krańce dnia.
    for nazwa, dzien, h, m, pogoda, sanie, t in (
            ("sanie_dzien_w_prawo", (2026, 12, 24), 11, 30, "pogodnie", "co jakis czas", 7000),
            ("sanie_dzien_w_lewo", (2026, 12, 24), 11, 30, "pogodnie", "co jakis czas", 31200),
            ("sanie_zachod_w_prawo", (2026, 12, 24), 15, 30, "pogodnie", "co jakis czas", 52100),
            ("sanie_noc_w_lewo", (2026, 12, 21), 21, 0, "pogodnie", "bez przerwy", 22300),
            ("sanie_swit", (2026, 12, 27), 7, 30, "przejasnienia", "co jakis czas", 29900),
            ("deszcz", (2026, 12, 10), 12, 0, "deszcz", "brak", 4300),
            ("deszcz_noc", (2026, 12, 18), 20, 30, "deszcz", "co jakis czas", 3100),
            ("mgla_wieczor", (2026, 12, 15), 17, 0, "mgla", "brak", 9000),
            ("snieg_noc", (2026, 12, 25), 21, 30, "snieg", "co jakis czas", 5600),
            ("chmury_noc", (2026, 12, 21), 18, 0, "przejasnienia", "brak", 64000),
            ("mikolajki_rano", (2026, 12, 6), 7, 0, "zachmurzenie", "co jakis czas", 12100),
            ("gwiazdka_przed", (2026, 12, 24), 15, 56, "pogodnie", "brak", 1200),
            ("gwiazdka_za_chmurami", (2026, 12, 24), 16, 0, "zachmurzenie", "brak", 21000),
            ("wigilia_rano", (2026, 12, 24), 8, 0, "przejasnienia", "brak", 40000),
            ("fajerwerki_nowy_rok", (2027, 1, 1), 21, 0, "zachmurzenie", "co jakis czas", 2900),
            ("data_0201", (2027, 1, 2), 13, 0, "snieg", "brak", 1700),
            ("trzech_kroli", (2027, 1, 6), 16, 0, "pogodnie", "co jakis czas", 4400),
    ):
        lista.append(przypadek_f5(nazwa, dzien, h, m, pogoda, sanie, t))
    # Mandelbrot F7: etapy zoomu w trzech miejscach (cele nazwane jak w makiecie), trzy palety,
    # najcięższe klatki, postój z płynącymi kolorami i kolejny cykl. t: sekundy od wejścia na ekran.
    for nazwa, cel, paleta, t in (
            ("start", "po kolei", "zloto i blekit", 0.0),
            ("konie_x8", "koniki morskie", "zloto i blekit", 31.0),
            ("konie_x300", "koniki morskie", "zloto i blekit", 52.4),
            ("konie_koniec", "koniki morskie", "zloto i blekit", 110.0),
            ("konie_postoj", "koniki morskie", "zloto i blekit", 117.5),
            ("konie_lod", "koniki morskie", "lod", 75.0),
            ("spirala_x40", "spirala", "zloto i blekit", 42.0),
            ("spirala_x3000", "spirala", "lod", 70.0),
            ("spirala_koniec", "spirala", "szarosci", 112.0),
            ("slonie_x8", "slonie", "szarosci", 31.0),
            ("slonie_x700", "slonie", "zloto i blekit", 59.3),
            ("slonie_x20000", "slonie", "lod", 91.0),
            ("slonie_koniec", "slonie", "zloto i blekit", 119.9),
            ("drugi_cykl", "po kolei", "zloto i blekit", 175.0),
            ("czwarty_cykl", "po kolei", "szarosci", 383.2),
    ):
        miejsce = {"po kolei": 0, "koniki morskie": 0, "spirala": 1, "slonie": 2}[cel]
        p = przypadek(f"mandelbrot_{nazwa}", "F7_Mandelbrot", {"cel": cel, "paleta": paleta, "t": t, "miejsce": miejsce},
                      utc(2026, 12, 1, 20, 37, 41))
        lista.append(p)
    # F8 Warszawa, samo miasto (bez samolotów): pory dnia, kilka chwil animacji, pogoda i znacznik domu
    # w neutralnym miejscu testowym. Dzień 1.12.2026 (czas warszawski = UTC+1).
    for nazwa, pora, h, m, t, pogoda, temp, dom in (
            ("swit", "swit", 7, 5, 21.0, "mgla", -2, ""),
            ("swit_ruch", "swit", 7, 20, 137.4, "slonce", -5, "40,20"),
            ("dzien", "dzien", 12, 0, 0.0, "slonce", 3, ""),
            ("dzien_ruch", "dzien", 12, 30, 3.7, "przejasnienia", 0, "40,20"),
            ("dzien_deszcz", "dzien", 13, 45, 64.2, "deszcz", 12, "96,44"),
            ("zmierzch", "zmierzch", 15, 40, 21.0, "pochmurno", 1, ""),
            ("zmierzch_ruch", "zmierzch", 15, 55, 1000.3, "snieg", -1, "40,20"),
            ("noc", "noc", 21, 0, 21.0, "slonce", -7, ""),
            ("noc_ruch", "noc", 22, 15, 3.2, "przejasnienia", -3, "40,20"),
            ("noc_pozniej", "noc", 23, 59, 601.7, "burza", 18, "96,44"),
            ("auto_rano", "auto", 7, 30, 12.0, "mgla", -2, ""),
            ("auto_poludnie", "auto", 11, 0, 12.0, "pochmurno", 2, ""),
            ("auto_po_poludniu", "auto", 15, 30, 12.0, "slonce", 2, ""),
            ("auto_wieczor", "auto", 18, 0, 12.0, "slonce", -4, ""),
    ):
        lista.append(przypadek(f"f8_{nazwa}", "F8_Warszawa",
                               {"samoloty": "brak", "pora": pora, "pogoda": pogoda, "temp": temp, "dom": dom, "t": t},
                               utc(2026, 12, 1, h - 1, m, 7)))
    # F8 bez danych o samolotach: szara kropka (po 30 s od wejścia na ekran, tu t = 31 s).
    for nazwa, pora, h in (("brak_danych_dzien", "dzien", 12), ("brak_danych_noc", "noc", 21)):
        lista.append(przypadek(f"f8_{nazwa}", "F8_Warszawa",
                               {"samoloty": "brak", "kropka": True, "pora": pora, "pogoda": "mgla", "temp": -2,
                                "dom": "", "t": 31.0}, utc(2026, 12, 1, h - 1, 5, 7)))
    # F8 z samolotami: klatki nagrania z 1.12 (t: sekundy od pierwszego odczytu, czas nagrania daje zegar).
    for nazwa, pora, t, pogoda, temp, dom in (
            ("lot_start", "dzien", 5.0, "mgla", -2, ""),
            ("lot_koluje", "dzien", 30.0, "mgla", -2, ""),
            ("lot_rozbieg", "dzien", 45.0, "mgla", -2, ""),
            ("lot_napis_miga", "dzien", 50.6, "mgla", -2, ""),
            ("lot_odlot_dzien", "dzien", 55.0, "mgla", -2, "40,20"),
            ("lot_odlot_noc", "noc", 55.0, "slonce", -4, ""),
            ("lot_napis_gasnie", "dzien", 61.0, "mgla", -2, ""),
            ("lot_swit", "swit", 180.4, "pochmurno", 0, ""),
            ("lot_awionetki", "dzien", 262.5, "przejasnienia", 1, ""),
            ("lot_podejscie", "dzien", 690.0, "mgla", -2, ""),
            ("lot_przed_progiem_dzien", "dzien", 749.0, "mgla", -2, ""),
            ("lot_przylot_dzien", "dzien", 753.0, "mgla", -2, "40,20"),
            ("lot_przylot_noc", "noc", 753.0, "slonce", -4, ""),
            ("lot_dobieg_zmierzch", "zmierzch", 757.0, "deszcz", 2, ""),
            ("lot_po_ladowaniu", "noc", 790.3, "snieg", -3, "96,44"),
            ("lot_gasnie", "dzien", 799.7, "mgla", -2, ""),
    ):
        czas = datetime(1970, 1, 1) + timedelta(milliseconds=1796130925737 + round(t * 1000))
        lista.append(przypadek(f"f8_{nazwa}", "F8_Warszawa",
                               {"samoloty": "nagranie 01.12", "pora": pora, "pogoda": pogoda, "temp": temp, "dom": dom,
                                "t": t}, czas))
    return lista


# Rodziny, których wzorcem jest migawka rdzenia C++ (tools/golden/migawki.py), a nie makieta:
# makiety Dzień i Mapa nie mają paska z 20 pozycjami, losowej rotacji ani nowej mapy (3.12.2026).
MIGAWKI = ("dzien_", "mapa_")


def z_makiety(p):
    return not p["nazwa"].startswith(MIGAWKI)


def renderuj(p, cel, bez_odstepstw=False):
    plik = p["makieta"] + (".html" if p["makieta"] == "F5_niebo_geochron" else ".dc.html")
    polecenie = [sys.executable, str(RENDER), str(MAKIETY / plik), json.dumps(p["przelaczniki"]),
                 p["czas_makiety_utc"], str(cel)]
    srodowisko = {**os.environ, "BEZ_ODSTEPSTW": "1"} if bez_odstepstw else None
    wynik = subprocess.run(polecenie, capture_output=True, text=True, errors="replace", env=srodowisko)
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
            list(pula.map(lambda p: renderuj(p, cel / (p["nazwa"] + ".png")), filter(z_makiety, lista)))

        if not args.sprawdz:
            for stary in EKRANY.glob("*.png"):
                if stary.name not in nazwy:
                    stary.unlink()
                    print("usuniety nieuzywany wzorzec:", stary.name)
            MANIFEST.write_text(tresc_manifestu(lista), encoding="utf-8", newline="\n")
            print(f"zapisane wzorce z makiet: {sum(map(z_makiety, lista))} (migawki: tools/golden/migawki.py)")
            print(f"zapisane wzorce: {len(lista)} w {EKRANY.relative_to(KORZEN)}")
            return

        bledy = sprawdz_paczke(Path(tymczasowy))
        jest = MANIFEST.read_text(encoding="utf-8").replace("\r\n", "\n") if MANIFEST.exists() else None
        if jest != tresc_manifestu(lista):
            bledy.append("przypadki.json nieaktualny")
        bledy += [f"zbedny plik: {p.name}" for p in sorted(EKRANY.glob("*.png")) if p.name not in nazwy]
        for nazwa in [p["nazwa"] + ".png" for p in lista if z_makiety(p)]:
            if not (EKRANY / nazwa).exists():
                bledy.append(f"brak wzorca: {nazwa}")
            elif not te_same_diody(EKRANY / nazwa, cel / nazwa):
                bledy.append(f"rozni sie od makiety: {nazwa}")
        if bledy:
            sys.exit("\n".join(bledy) + "\nSwiadoma aktualizacja: python tools/golden/generuj.py")
        print(f"wzorce zgodne z makietami: {len(lista)}")


if __name__ == "__main__":
    main()
