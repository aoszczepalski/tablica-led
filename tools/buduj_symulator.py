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
from datetime import date, datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

KORZEN = Path(__file__).resolve().parent.parent
WYNIK = KORZEN / "build" / "pages"
API = KORZEN / "sim" / "api.cpp"
WSPOLNE = ["-std=c++17", "-O2", "-fno-exceptions", "-fno-rtti", "-ffp-contract=off", "-Wall", "-Wextra"]


def polecenie(kompilator, zrodla, cel):
    if kompilator == "emcc":
        eksporty = ",".join("_" + n for n in re.findall(r"^TL_EXPORT\((\w+)\)", API.read_text(encoding="utf-8"), re.M))
        # em++, nie emcc: tylko em++ dołącza bibliotekę standardową C++.
        return [shutil.which("em++") or "em++", *WSPOLNE, "--no-entry", "-sSTANDALONE_WASM",
                f"-sEXPORTED_FUNCTIONS={eksporty}", "-I", "core", "-I", "firmware/logika", *zrodla, "-o", cel]
    return [sys.executable, "-m", "ziglang", "c++", "-target", "wasm32-wasi", "-mexec-model=reactor", *WSPOLNE,
            "-s", "-I", "core", "-I", "firmware/logika", *zrodla, "-o", cel]


def galaz():
    """Gałąź, z której powstaje kompilacja (pokazuje ją strona, ważne przy podglądzie prób)."""
    if os.environ.get("GITHUB_REF_NAME"):
        return os.environ["GITHUB_REF_NAME"]
    try:
        return subprocess.run(["git", "branch", "--show-current"], cwd=KORZEN, capture_output=True,
                              text=True, check=True).stdout.strip() or "nieznana"
    except (OSError, subprocess.CalledProcessError):
        return "nieznana"


def wersja():
    # W GitHub Actions kompilacja biegnie w kontenerze, gdzie git bywa niedostępny.
    if os.environ.get("GITHUB_SHA"):
        return os.environ["GITHUB_SHA"][:7]
    try:
        return subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=KORZEN, capture_output=True,
                              text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return "nieznana"


# Dni objęte przykładowymi danymi w symulatorze (zima, więc godziny UTC się nie przesuwają).
MOCK_OD, MOCK_DO, MOCK_BAZA = date(2026, 11, 23), date(2027, 1, 31), date(2026, 12, 1)


def rozciagnij_mock(dane):
    """mock/dane.json ma dwie doby. Symulator dostaje te same godziny powtórzone na więcej dni,
    żeby po przestawieniu daty kropki giełd, faza GPW i niebo nie były puste. Świąt tu nie ma."""
    def przesun(czas, dni):
        t = datetime.strptime(czas, "%Y-%m-%dT%H:%M:%SZ") + timedelta(days=dni)
        return t.strftime("%Y-%m-%dT%H:%M:%SZ")

    def pierwsza_doba(lista):
        return lista[:len(lista) // 2]

    wszystkie = [(MOCK_OD - MOCK_BAZA).days + i for i in range((MOCK_DO - MOCK_OD).days + 1)]
    robocze = [d for d in wszystkie if (MOCK_BAZA + timedelta(days=d)).weekday() < 5]
    for gielda in dane["gieldy"]:
        wzor = pierwsza_doba(gielda["sesje_utc"])
        gielda["sesje_utc"] = [[przesun(a, d), przesun(b, d)] for d in robocze for a, b in wzor]
    wzor = pierwsza_doba(dane["gpw_fazy_utc"])
    dane["gpw_fazy_utc"] = [{**f, "od": przesun(f["od"], d), "do": przesun(f["do"], d)} for d in robocze for f in wzor]
    noc = dane["pogoda"]["noc"]
    dane["pogoda"]["noc"] = [{**p, "czas_utc": przesun(p["czas_utc"], d)} for d in wszystkie for p in noc]
    return dane


def kopiuj_nagrania():
    """Nagrania samolotów dla ekranu F8 (symulator nie może pobierać ich na żywo: CORS i CSP)
    i zmyślone trasy testowe. Lista do wyboru na stronie."""
    cel = WYNIK / "nagrania"
    cel.mkdir()
    lista = []
    for plik in sorted((KORZEN / "tests" / "f8").glob("nagranie_*.json")):
        dane = json.loads(plik.read_text(encoding="utf-8"))
        start = datetime.fromtimestamp(dane["t0"] / 1000, ZoneInfo("Europe/Warsaw"))
        koniec = start + timedelta(seconds=len(dane["s"]) * dane["krok_s"])
        lista.append({"plik": plik.name, "opis": f"{start:%d.%m.%Y %H:%M}-{koniec:%H:%M}"})
        shutil.copy2(plik, cel / plik.name)
    shutil.copy2(KORZEN / "tests" / "f8" / "trasy_mock.json", cel / "trasy_mock.json")
    (cel / "lista.json").write_text(json.dumps(lista, ensure_ascii=False) + "\n", encoding="utf-8")


def kopiuj_pilota():
    """Strona pilota z firmware/pilot (te same pliki, które tablica serwuje telefonowi) pod /pilot/. Różni się tylko
    kilkoma wierszami w HTML: adresy bez ukośnika na początku, przejściówka sim/web/pilot_adapter.js przed pilot.js
    (podaje stan, klatkę i polecenia z rdzenia zamiast tablicy) i CSP. Skrypty i arkusz są kopiami bez zmian; lista
    skryptów pochodzi z index.html, więc nowy skrypt trafia tu sam (pilnuje tests/sim/pilot_strona.mjs)."""
    zrodlo = KORZEN / "firmware" / "pilot"
    cel = WYNIK / "pilot"
    cel.mkdir()
    html = (zrodlo / "index.html").read_text(encoding="utf-8")
    html = re.sub(r'\s*<link rel="(?:manifest|icon|apple-touch-icon)" href="[^"]*">', "", html)
    nowy = html.replace('href="/pilot.css"', 'href="pilot.css">\n  <link rel="stylesheet" href="../pilot_symulator.css"')
    skrypty = re.findall(r'<script src="/([\w.-]+\.js)"></script>', nowy)
    for nazwa in skrypty:
        przed = '<script src="../pilot_adapter.js"></script>\n  ' if nazwa == "pilot.js" else ""
        nowy = nowy.replace(f'<script src="/{nazwa}"></script>', f'{przed}<script src="{nazwa}"></script>')
    csp = ("default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self'; img-src 'self' data: blob:; "
           "connect-src 'self' https://api.github.com; base-uri 'none'; form-action 'none'")
    nowy = nowy.replace('<meta charset="utf-8">', f'<meta charset="utf-8">\n  <meta http-equiv="Content-Security-Policy" content="{csp}">', 1)
    if nowy == html or "pilot_adapter.js" not in nowy or "pilot_symulator.css" not in nowy or "Content-Security-Policy" not in nowy:
        sys.exit("NIEUDANE: firmware/pilot/index.html ma inny układ, niż zakłada kopiuj_pilota")
    (cel / "index.html").write_text(nowy, encoding="utf-8")
    for nazwa in (*skrypty, "pilot.css"):
        shutil.copy2(zrodlo / nazwa, cel / nazwa)


def buduj(kompilator=None, podglad=False):

    if kompilator is None:
        if shutil.which("emcc"):
            kompilator = "emcc"
        elif importlib.util.find_spec("ziglang"):
            kompilator = "zig"
        else:
            sys.exit("Brak kompilatora do WebAssembly (emcc albo pakiet ziglang).")
    shutil.rmtree(WYNIK, ignore_errors=True)
    (WYNIK / "dane").mkdir(parents=True)

    # pilot.cpp z firmware/logika: ten sam kod, który na tablicy składa JSON stanu i rozbiera polecenia pilota.
    zrodla = [*sorted((KORZEN / "core").rglob("*.cpp")), KORZEN / "firmware" / "logika" / "pilot.cpp", KORZEN / "firmware" / "logika" / "rysunki.cpp",
              KORZEN / "firmware" / "logika" / "napis_zapis.cpp", KORZEN / "firmware" / "logika" / "plan_zapis.cpp",
              KORZEN / "firmware" / "logika" / "alarmy_zapis.cpp",
              KORZEN / "firmware" / "logika" / "samotest.cpp",
              # Udawana aktualizacja w /pilot/ i ekran z kodem.
              *(KORZEN / "firmware" / "logika" / n for n in ("aktualizacja.cpp", "sha256.cpp", "ota_zasady.cpp",
                                                           "ekrany_pomocnicze.cpp", "uklad_paneli.cpp")), API]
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
    mock = rozciagnij_mock(json.loads((KORZEN / "mock" / "dane.json").read_text(encoding="utf-8")))
    (WYNIK / "dane" / "mock.json").write_text(json.dumps(mock, separators=(",", ":")), encoding="utf-8")
    kopiuj_nagrania()
    kopiuj_pilota()
    heat = KORZEN / "mock" / "heatmapy.json"
    if heat.exists():
        shutil.copy2(heat, WYNIK / "dane" / "heatmapy.json")
    spolki = KORZEN / "mock" / "spolki.json"
    if spolki.exists():
        shutil.copy2(spolki, WYNIK / "dane" / "spolki.json")
    kalendarz = KORZEN / "mock" / "kalendarz.json"
    if kalendarz.exists():
        shutil.copy2(kalendarz, WYNIK / "dane" / "kalendarz.json")
    informacja = {"commit": wersja(), "zbudowano_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
                  "kompilator": kompilator, "galaz": galaz(), "podglad": podglad}
    (WYNIK / "wersja.json").write_text(json.dumps(informacja) + "\n", encoding="utf-8")
    print(f"symulator zbudowany ({kompilator}, {cel.stat().st_size // 1024} KB) w {WYNIK.relative_to(KORZEN)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--kompilator", choices=["emcc", "zig"])
    parser.add_argument("--podglad", action="store_true", help="wersja do /proby/: baner z gałęzią i commitem")
    argumenty = parser.parse_args()
    buduj(argumenty.kompilator, argumenty.podglad)
