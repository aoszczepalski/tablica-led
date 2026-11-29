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


def krok(opis, polecenie):
    print(f"\n=== {opis}", flush=True)
    if subprocess.run([str(p) for p in polecenie], cwd=KORZEN).returncode != 0:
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


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--cxx", help="polecenie kompilatora C++")
    parser.add_argument("--bez-golden", action="store_true", help="pomiń sprawdzanie wzorców ekranów")
    args = parser.parse_args()
    cxx = kompilator(args.cxx)

    wektory, wyjscie = BUILD / "wektory", BUILD / "wyniki"
    shutil.rmtree(wyjscie, ignore_errors=True)
    wyjscie.mkdir(parents=True, exist_ok=True)

    krok("zasoby C++ zgodne z core.js", ["node", "tools/zasoby/generuj.js", "--sprawdz"])
    krok("wektory testowe z kodu makiet", ["node", "tests/gen/wektory.js", wektory])
    krok("wektory czasu warszawskiego", ["node", "tests/gen/czas.js", wektory])
    krok("mock/dane.json zgodny z makietami", ["node", "tools/mock/generuj.js", "--sprawdz"])

    zrodla = sorted((KORZEN / "core").rglob("*.cpp")) + sorted((KORZEN / "tests").glob("*.cpp"))
    program = BUILD / ("testy.exe" if os.name == "nt" else "testy")
    flagi = list(FLAGI)
    if sys.platform.startswith("linux"):
        flagi += ["-g", "-fsanitize=address,undefined", "-fno-sanitize=vptr", "-fno-sanitize-recover=all"]
    program.unlink(missing_ok=True)
    krok(f"kompilacja ({len(zrodla)} plików)", cxx + flagi + ["-I", "core", "-I", "tests", "-o", program] + zrodla)
    krok("testy natywne rdzenia", [program, wektory, wyjscie])
    obrazki_wzorcowe(wyjscie)

    if shutil.which("emcc") or importlib.util.find_spec("ziglang"):
        krok("budowa symulatora (WebAssembly)", [sys.executable, "tools/buduj_symulator.py"])
        krok("test symulatora w Node", ["node", "tests/sim/dymny.mjs"])
    else:
        print("\n=== symulator: pominięty (brak emcc i ziglang); w GitHub Actions robi to osobny przebieg")

    if not args.bez_golden:
        krok("wzorce golden zgodne z makietami", [sys.executable, "tools/golden/generuj.py", "--sprawdz"])
    print("\nWSZYSTKO OK")


if __name__ == "__main__":
    main()
