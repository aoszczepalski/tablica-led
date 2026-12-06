"""Składa katalog instalatora (firmware/dist/instalator): stronę, pliki programu, opisy dla ESP Web Tools
i samą bibliotekę ESP Web Tools (przypięta wersja, sprawdzona suma). Uruchamiane w GitHub Actions."""
import base64
import hashlib
import io
import json
import os
import shutil
import tarfile
import urllib.request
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
    numer = os.environ.get("GITHUB_RUN_NUMBER", "")  # ten sam numer co w programie (wersja.py)
    opis = {"wersja": wersja}
    if numer.isdigit() and 1 <= int(numer) <= 999999999:
        opis["numer"] = int(numer)
    (WYNIK / "wersja.json").write_text(json.dumps(opis) + "\n", encoding="utf-8")
    biblioteka(WYNIK / "esp-web-tools")
    print("instalator gotowy:", wersja)


if __name__ == "__main__":
    main()
