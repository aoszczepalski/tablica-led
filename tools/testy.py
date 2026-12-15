"""Wszystkie testy projektu jednym poleceniem.

    python tools/testy.py                 wszystko
    python tools/testy.py --bez-golden    bez renderowania wzorców ekranów (szybciej)
    python tools/testy.py --cxx g++       wskazany kompilator

Kompilator: --cxx, zmienna CXX, pakiet ziglang (pip install -r requirements-dev.txt), g++ albo clang++.
"""
import argparse
import importlib.util
import os
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

KORZEN = Path(__file__).resolve().parent.parent
BUILD = KORZEN / "build"
FLAGI = [
    "-std=c++17", "-O1", "-Wall", "-Wextra", "-Wpedantic", "-Wshadow", "-Wconversion", "-Werror",
    "-fno-exceptions", "-fno-rtti",
    # Bez łączenia mnożenia z dodawaniem: wyniki obliczeń takie same na każdej platformie.
    "-ffp-contract=off",
]


def kompilator(wybrany):
    wybrany = wybrany or os.environ.get("CXX")
    if wybrany:
        return shlex.split(wybrany, posix=os.name != "nt")
    if importlib.util.find_spec("ziglang"):
        return [sys.executable, "-m", "ziglang", "c++"]
    for nazwa in ("g++", "clang++"):
        if shutil.which(nazwa):
            return [nazwa]
    sys.exit("Brak kompilatora C++. Uruchom: pip install -r requirements-dev.txt")


def uruchom(opis, polecenie):
    """Uruchamia polecenie; w GitHub Actions przyczynę niepowodzenia pokazuje też jako adnotację
    (widać ją na stronie przebiegu bez otwierania logów). Zwraca kod wyjścia."""
    polecenie = [str(p) for p in polecenie]
    if not os.environ.get("GITHUB_ACTIONS"):
        return subprocess.run(polecenie, cwd=KORZEN).returncode
    wynik = subprocess.run(polecenie, cwd=KORZEN, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                           errors="replace")
    print(wynik.stdout, flush=True)
    if wynik.returncode != 0:
        linie = wynik.stdout.splitlines()
        wazne = [l for l in linie if any(z in l for z in ("error", "BLAD", "Error", "FAIL"))]
        skrot = "\n".join(wazne[:20] + linie[-15:])[-3500:]
        skrot = skrot.replace("%", "%25").replace("\r", "").replace("\n", "%0A")
        print(f"::error title={opis}::{skrot}", flush=True)
    return wynik.returncode


def krok(opis, polecenie):
    print(f"\n=== {opis}", flush=True)
    if uruchom(opis, polecenie) != 0:
        sys.exit(f"NIEUDANE: {opis}")


def obrazki_wzorcowe(katalog):
    """Skleja sceny wzorcowe narysowane przez C++ w jeden PNG do obejrzenia."""
    if not importlib.util.find_spec("PIL"):
        return
    from PIL import Image

    pliki = sorted(katalog.glob("wzor_*.ppm"))
    if not pliki:
        return
    skala, odstep = 6, 12
    w, h = 128 * skala, 64 * skala
    arkusz = Image.new("RGB", (2 * w + odstep, ((len(pliki) + 1) // 2) * (h + odstep) - odstep), (70, 70, 70))
    for i, plik in enumerate(pliki):
        with Image.open(plik) as obraz:
            arkusz.paste(obraz.resize((w, h), Image.NEAREST), ((i % 2) * (w + odstep), (i // 2) * (h + odstep)))
    cel = BUILD / "wzornik.png"
    arkusz.save(cel)
    print(f"wzornik narysowany przez C++: {cel.relative_to(KORZEN)}")


def wzorce_ekranow(katalog):
    """Wzorce golden jako surowe bajty RGB, bo test w C++ nie czyta PNG."""
    from PIL import Image

    for plik in sorted((KORZEN / "tests" / "golden" / "ekrany").glob("*.png")):
        with Image.open(plik) as obraz:
            (katalog / (plik.stem + ".rgb")).write_bytes(obraz.convert("RGB").tobytes())
    # Wzorce ekranu KALENDARZ (tools/golden/kalendarz.py): osobny katalog wektorów.
    (katalog.parent / "kalendarz").mkdir(parents=True, exist_ok=True)
    for plik in sorted((KORZEN / "tests" / "golden" / "kalendarz").glob("*.png")):
        with Image.open(plik) as obraz:
            (katalog.parent / "kalendarz" / (plik.stem + ".rgb")).write_bytes(obraz.convert("RGB").tobytes())


def arkusz_ekranow(katalog):
    """Pary obok siebie (wzorzec z makiety, rdzeń C++): wszystkie do build/ekrany.png."""
    if not importlib.util.find_spec("PIL"):
        return
    from PIL import Image, ImageDraw

    pliki = sorted(katalog.glob("ekran_*.ppm"))
    if not pliki:
        return
    skala, odstep, opis = 3, 10, 14
    w, h = 128 * skala, 64 * skala
    kolumny = 2
    szerokosc_pary = 2 * w + odstep
    arkusz = Image.new("RGB", (kolumny * (szerokosc_pary + 3 * odstep), ((len(pliki) + 1) // kolumny) * (h + opis + odstep)),
                       (70, 70, 70))
    rysik = ImageDraw.Draw(arkusz)
    for i, plik in enumerate(pliki):
        nazwa = plik.stem[len("ekran_"):]
        x = (i % kolumny) * (szerokosc_pary + 3 * odstep)
        y = (i // kolumny) * (h + opis + odstep)
        rysik.text((x, y + 1), nazwa + "   (makieta | rdzeń)", fill=(255, 255, 255))
        for n, zrodlo in enumerate((KORZEN / "tests" / "golden" / "ekrany" / (nazwa + ".png"), plik)):
            if not zrodlo.exists():  # nowa migawka, której jeszcze nie zatwierdzono
                continue
            with Image.open(zrodlo) as obraz:
                arkusz.paste(obraz.resize((w, h), Image.NEAREST), (x + n * (w + odstep), y + opis))
    cel = BUILD / "ekrany.png"
    arkusz.save(cel)
    print(f"porównanie ekranów (makieta i rdzeń): {cel.relative_to(KORZEN)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--cxx", help="polecenie kompilatora C++")
    parser.add_argument("--bez-golden", action="store_true", help="nie renderuj wzorców z makiet na nowo (porównanie z rdzeniem działa zawsze)")
    args = parser.parse_args()
    cxx = kompilator(args.cxx)

    wektory, wyjscie = BUILD / "wektory", BUILD / "wyniki"
    shutil.rmtree(wyjscie, ignore_errors=True)
    wyjscie.mkdir(parents=True, exist_ok=True)

    krok("zasoby C++ zgodne z core.js", ["node", "tools/zasoby/generuj.js", "--sprawdz"])
    krok("wektory testowe z kodu makiet", ["node", "tests/gen/wektory.js", wektory])
    krok("wektory czasu warszawskiego", ["node", "tests/gen/czas.js", wektory])
    krok("dane F8 w C++ zgodne z makietą i słownikiem", ["node", "tools/zasoby/f8.js", "--sprawdz"])
    krok("mapy i Księżyc w C++ zgodne z assets", [sys.executable, "tools/zasoby/mapy.py", "--sprawdz"])
    krok("strona pilota w firmware zgodna z firmware/pilot", [sys.executable, "tools/zasoby/pilot.py", "--sprawdz"])
    krok("lista wierszy Diagnostyki w INSTRUKCJI zgodna ze stroną", ["node", "tools/zasoby/diagnostyka_doc.js", "--sprawdz"])
    krok("transport strony pilota (kolejka, ponowienia)", ["node", "tests/pilot_js/transport.test.js"])
    krok("strona pilota: Diagnostyka po rozwinięciu", ["node", "tests/pilot_js/diagnostyka.test.js"])
    krok("strona pilota: sekcja Ekrany (wybór grup i widoków)", ["node", "tests/pilot_js/wybor.test.js"])
    krok("strona pilota: edytor planu doby (model, ładunek, zapis)", ["node", "tests/pilot_js/plan.test.js"])
    krok("strona pilota: rysowanie (paczki, kolejka, prąd, współrzędne)", ["node", "tests/pilot_js/rysuj.test.js"])
    krok("strona pilota: rysowanie pod palcem (kreska od razu, bez sieci, dotyk)", ["node", "tests/pilot_js/rysuj_dotyk.test.js"])
    krok("strona pilota: napis i odliczania (normalizacja, polecenia)", ["node", "tests/pilot_js/napis.test.js"])
    krok("strona pilota: alarmy cen (tabela nazw, progi, polecenia)", ["node", "tests/pilot_js/alarmy.test.js"])
    krok("strona pilota: aktualizacja programu (etapy, błędy, kod)", ["node", "tests/pilot_js/akt.test.js"])
    krok("strona pilota: test po wgraniu (przebieg, ocena, wynik do skopiowania)", ["node", "tests/pilot_js/samotest.test.js"])
    krok("strona pilota: trasy serwera zgodne ze stroną, zakazy przy aktualizacji", ["node", "tests/pilot_js/trasy.test.js"])
    krok("opis wydania (wersja.json) jak w publikacji", [sys.executable, "firmware/wydanie.py", "--probka", wektory / "wydanie"])
    krok("mock/dane.json zgodny z makietami",["node", "tools/mock/generuj.js", "--sprawdz"])
    krok("mock/spolki.json zgodny z danymi przykładowymi makiet", ["node", "tools/mock/spolki.js", "--sprawdz"])
    krok("automat danych: testy na nagranych odpowiedziach",
         [sys.executable, "-m", "unittest", "-q", "pipeline.testy.test_automat", "pipeline.testy.test_prywatne",
          "pipeline.testy.test_okna_otwarcia", "pipeline.testy.test_kalendarz", "pipeline.testy.test_kalendarz_auto", "pipeline.testy.test_komunikaty",
          "pipeline.testy.test_fixtury_zmyslone",
          "pipeline.testy.test_odswiezono", "pipeline.testy.test_n1_firmware"])
    krok("automat danych: ekrany SPOLKI (fixtury, bez sieci)",
         [sys.executable, "-m", "unittest", "-q", "pipeline.testy.test_spolki"])
    krok("automat danych: heat mapy (zmyslony swiat, bez sieci)",
         [sys.executable, "-m", "unittest", "-q", "pipeline.testy.test_heatmapy"])
    krok("N1: kopie w prywatnym repo (lokalne repo zamiast GitHuba)",
         [sys.executable, "-m", "unittest", "-q", "pipeline.testy.test_kopie_n1"])
    krok("nagrywarka F8: przerabianie odpowiedzi", [sys.executable, "-m", "unittest", "-q", "tools.f8.test_nagraj"])
    krok("automat danych: plik z nagrań dla testu rdzenia",
         [sys.executable, "-m", "pipeline", "--odtworz", "pipeline/testy/nagrania", "--teraz", "2026-11-29T18:40:00Z",
          "--wyjscie", wektory / "automat.json"])
    krok("dane do porównania ekranów", ["node", "tests/gen/ekrany.js", wektory / "ekrany"])
    krok("dane do testów ekranu świątecznego", ["node", "tests/gen/swieta.js", wektory / "ekrany"])
    krok("dane do testów Mandelbrota", ["node", "tests/gen/mandelbrot.js", wektory / "ekrany"])
    krok("dane do testów F8", ["node", "tests/gen/f8.js", wektory / "ekrany"])
    krok("dane do testów ekranów WIG20 i MAG 7 (wzorce z makiety)", ["node", "tests/gen/spolki.js", wektory / "ekrany"])
    wzorce_ekranow(wektory / "ekrany")

    zrodla = (sorted((KORZEN / "core").rglob("*.cpp")) + sorted((KORZEN / "firmware" / "logika").glob("*.cpp"))
              + sorted((KORZEN / "tests").glob("*.cpp")))
    program = BUILD / ("testy.exe" if os.name == "nt" else "testy")
    flagi = list(FLAGI)
    if sys.platform.startswith("linux"):
        flagi += ["-g", "-fsanitize=address,undefined", "-fno-sanitize=vptr", "-fno-sanitize-recover=all"]
    program.unlink(missing_ok=True)
    krok(f"kompilacja ({len(zrodla)} plików)",
         cxx + flagi + ["-I", "core", "-I", "firmware/logika", "-I", "tests", "-o", program] + zrodla)
    print("\n=== testy natywne rdzenia", flush=True)
    nieudane = uruchom("testy natywne rdzenia", [program, wektory, wyjscie]) != 0
    obrazki_wzorcowe(wyjscie)
    arkusz_ekranow(wyjscie)
    if nieudane:
        sys.exit("NIEUDANE: testy natywne rdzenia")

    if shutil.which("emcc") or importlib.util.find_spec("ziglang"):
        krok("budowa symulatora (WebAssembly)", [sys.executable, "tools/buduj_symulator.py"])
        krok("test symulatora w Node", ["node", "tests/sim/dymny.mjs"])
        krok("pilot w symulatorze (pliki strony i wszystkie adresy)", ["node", "tests/sim/pilot_strona.mjs"])
        krok("odczyt z prywatnego repo (udawane odpowiedzi)", ["node", "tests/sim/prywatne.mjs"])
    else:
        print("\n=== symulator: pominięty (brak emcc i ziglang); w GitHub Actions robi to osobny przebieg")

    if not args.bez_golden:
        krok("wzorce golden zgodne z makietami", [sys.executable, "tools/golden/generuj.py", "--sprawdz"])
        krok("wzorce golden kalendarza zgodne z makietą", [sys.executable, "tools/golden/kalendarz.py", "--sprawdz"])
    print("\nWSZYSTKO OK")


if __name__ == "__main__":
    main()
