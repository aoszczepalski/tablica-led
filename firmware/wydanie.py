"""Składa katalog instalatora (firmware/dist/instalator): stronę, pliki programu, opisy dla ESP Web Tools
i samą bibliotekę ESP Web Tools (przypięta wersja, sprawdzona suma). Uruchamiane w GitHub Actions."""
import base64
import hashlib
import io
import json
import os
import shutil
import sys
import tarfile
import urllib.request
from datetime import datetime, timezone
from pathlib import Path, PurePosixPath

KATALOG = Path(__file__).resolve().parent
WYNIK = KATALOG / "dist" / "instalator"
# https://registry.npmjs.org/esp-web-tools/latest (30.11.2026)
BIBLIOTEKA = "https://registry.npmjs.org/esp-web-tools/-/esp-web-tools-10.5.2.tgz"
SUMA = "sha512-i5qsHv1bnrb/9gmKEN7qIaDTMOMy6OctrgFVXStrU2s79erY2Z7IKydveNk0eDhQTarfwyR4eXspOUIF6kYawg=="


def biblioteka(cel: Path):
    zapytanie = urllib.request.Request(BIBLIOTEKA, headers={"User-Agent": "tablica-led-budowa/1.0"})
    paczka = urllib.request.urlopen(zapytanie, timeout=60).read()
    suma = "sha512-" + base64.b64encode(hashlib.sha512(paczka).digest()).decode()
    if suma != SUMA:
        raise SystemExit("ESP Web Tools: suma kontrolna inna niż przypięta")
    ile = 0
    with tarfile.open(fileobj=io.BytesIO(paczka), mode="r:gz") as archiwum:
        for wpis in archiwum.getmembers():
            sciezka = PurePosixPath(wpis.name)
            if not wpis.isfile() or sciezka.parts[:3] != ("package", "dist", "web") or ".." in sciezka.parts:
                continue
            plik = cel.joinpath(*sciezka.parts[3:])
            plik.parent.mkdir(parents=True, exist_ok=True)
            plik.write_bytes(archiwum.extractfile(wpis).read())
            ile += 1
    if not (cel / "install-button.js").is_file():
        raise SystemExit(f"ESP Web Tools: brak install-button.js (rozpakowanych plików: {ile})")


def opis_programu(program: bytes, wersja: str, numer: str, opis: str, czas: datetime) -> dict:
    """Treść wersja.json. "wersja" i "numer" czyta portal tablicy; "rozmiar" i "sha256" sprawdza aktualizacja
    z pilota (firmware/logika/aktualizacja.cpp), "czas" i "opis" tylko pokazuje. Starsze programy pomijają nowe pola.
    Plik musi zostać poniżej 1024 B (kOtaReleaseTextMax)."""
    wynik = {"wersja": wersja}
    if numer.isdigit() and 1 <= int(numer) <= 999999999:  # ten sam numer co w programie (wersja.py)
        wynik["numer"] = int(numer)
    wynik["rozmiar"] = len(program)
    wynik["sha256"] = hashlib.sha256(program).hexdigest()
    wynik["czas"] = czas.astimezone(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    opis = " ".join(opis.split())
    while len(opis.encode("utf-8")) > 80:
        opis = opis[:-1]
    if opis:
        wynik["opis"] = opis
    return wynik


def zapisz_opis(cel: Path, program: Path, wersja: str, numer: str):
    """wersja.json obok programu; opis zmian pisze człowiek w firmware/opis_wydania.txt (pierwszy wiersz)."""
    zrodlo = KATALOG / "opis_wydania.txt"
    wiersze = zrodlo.read_text(encoding="utf-8").splitlines() if zrodlo.is_file() else []
    wynik = opis_programu(program.read_bytes(), wersja, numer, wiersze[0] if wiersze else "", datetime.now(timezone.utc))
    cel.write_text(json.dumps(wynik, ensure_ascii=False) + "\n", encoding="utf-8")


def main():
    wersja = os.environ.get("GITHUB_SHA", "")[:7] or "lokalna"
    shutil.rmtree(WYNIK, ignore_errors=True)
    WYNIK.mkdir(parents=True)
    shutil.copyfile(KATALOG / "instalator" / "index.html", WYNIK / "index.html")
    for plik in ("tablica.factory.bin", "tablica.ota.bin", "test_paneli.factory.bin"):
        zrodlo = KATALOG / "dist" / plik
        shutil.copyfile(zrodlo, WYNIK / plik)
        print(f"{plik}: {zrodlo.stat().st_size // 1024} KB")
    for opis, nazwa, plik in (("manifest-tablica.json", "Tablica LED", "tablica.factory.bin"),
                              ("manifest-test.json", "Tablica LED: test paneli", "test_paneli.factory.bin")):
        (WYNIK / opis).write_text(json.dumps({
            "name": nazwa, "version": wersja,
            # Domyślnie ESP Web Tools kasuje pamięć; tu użytkownik decyduje (ustawienia mają zostać).
            "new_install_prompt_erase": True,
            "builds": [{"chipFamily": "ESP32-S3", "parts": [{"path": plik, "offset": 0}]}],
        }, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    zapisz_opis(WYNIK / "wersja.json", WYNIK / "tablica.ota.bin", wersja, os.environ.get("GITHUB_RUN_NUMBER", ""))
    biblioteka(WYNIK / "esp-web-tools")
    print("instalator gotowy:", wersja)


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--probka":
        # Dla testów (tools/testy.py): wersja.json dla udawanego programu, tym samym kodem co w wydaniu.
        katalog = Path(sys.argv[2])
        katalog.mkdir(parents=True, exist_ok=True)
        (katalog / "probka.ota.bin").write_bytes(bytes(i % 251 for i in range(10000)))
        zapisz_opis(katalog / "wersja.json", katalog / "probka.ota.bin", "abc1234", "77")
    else:
        main()
