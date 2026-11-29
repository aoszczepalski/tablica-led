"""Buduje symulator do build/pages (to samo trafia na GitHub Pages).

    python tools/buduj_symulator.py                  Emscripten, gdy jest; inaczej zig
    python tools/buduj_symulator.py --kompilator emcc

Publikowana wersja powstaje Emscriptenem (w GitHub Actions). Lokalnie wystarcza zig z pakietu ziglang:
ten sam kod C++, ta sama strona, nic dodatkowego do instalowania.
"""
import argparse
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

KORZEN = Path(__file__).resolve().parent.parent
WYNIK = KORZEN / "build" / "pages"
API = KORZEN / "sim" / "api.cpp"
WSPOLNE = ["-std=c++17", "-O2", "-fno-exceptions", "-fno-rtti", "-ffp-contract=off", "-Wall", "-Wextra"]


def polecenie(kompilator, zrodla, cel):
    if kompilator == "emcc":
        eksporty = ",".join("_" + n for n in re.findall(r"^TL_EXPORT\((\w+)\)", API.read_text(encoding="utf-8"), re.M))
        # em++, nie emcc: tylko em++ dołącza bibliotekę standardową C++.
        return [shutil.which("em++") or "em++", *WSPOLNE, "--no-entry", "-sSTANDALONE_WASM",
                f"-sEXPORTED_FUNCTIONS={eksporty}", "-I", "core", *zrodla, "-o", cel]
    return [sys.executable, "-m", "ziglang", "c++", "-target", "wasm32-wasi", "-mexec-model=reactor", *WSPOLNE,
            "-s", "-I", "core", *zrodla, "-o", cel]


def wersja():
    # W GitHub Actions kompilacja biegnie w kontenerze, gdzie git bywa niedostępny.
    if os.environ.get("GITHUB_SHA"):
        return os.environ["GITHUB_SHA"][:7]
    try:
        return subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=KORZEN, capture_output=True,
                              text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return "nieznana"


def buduj(kompilator=None):
    if kompilator is None:
        if shutil.which("emcc"):
            kompilator = "emcc"
        elif importlib.util.find_spec("ziglang"):
            kompilator = "zig"
        else:
            sys.exit("Brak kompilatora do WebAssembly (emcc albo pakiet ziglang).")
    shutil.rmtree(WYNIK, ignore_errors=True)
    (WYNIK / "dane").mkdir(parents=True)

    zrodla = [*sorted((KORZEN / "core").rglob("*.cpp")), API]
    cel = WYNIK / "symulator.wasm"
    cmd = [str(c) for c in polecenie(kompilator, zrodla, cel)]
    proba = subprocess.run(cmd, cwd=KORZEN, capture_output=True, text=True, errors="replace")
    komunikaty = (proba.stdout + proba.stderr).strip()
    if komunikaty:
        print(komunikaty, flush=True)
    if proba.returncode != 0 or not cel.exists():
        if os.environ.get("GITHUB_SHA"):
            # Adnotacja widoczna na stronie przebiegu bez otwierania logów.
            skrot = komunikaty[-3500:].replace("%", "%25").replace("\r", "").replace("\n", "%0A")
            print(f"::error title=Kompilacja symulatora::{skrot}", flush=True)
        sys.exit("NIEUDANE: kompilacja do WebAssembly")

    for plik in (KORZEN / "sim" / "web").iterdir():
        shutil.copy2(plik, WYNIK / plik.name)
    shutil.copy2(KORZEN / "mock" / "dane.json", WYNIK / "dane" / "mock.json")
    informacja = {"commit": wersja(), "zbudowano_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
                  "kompilator": kompilator}
    (WYNIK / "wersja.json").write_text(json.dumps(informacja) + "\n", encoding="utf-8")
    print(f"symulator zbudowany ({kompilator}, {cel.stat().st_size // 1024} KB) w {WYNIK.relative_to(KORZEN)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--kompilator", choices=["emcc", "zig"])
    buduj(parser.parse_args().kompilator)
