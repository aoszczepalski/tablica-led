"""Zmyslony przyklad heatmapy.json (mock/heatmapy.json): uklad kafelkow zostaje, zmiany dzienne sa wymyslone.

    python tools/mock/heat_mock.py mock/heatmapy.json

Zmiana kazdego kafelka to deterministyczna liczba z nazwy planszy i skrotu spolki (crc32), bez zadnych kursow.
Plik dostaje "mock": true i opis; nie ma pola "podglad". Skroty spolek to prawdziwe tickery (jak w mock/spolki.json),
liczby nie sa notowaniami. Wynik nie zalezy od poprzednich zmian w pliku, wiec skrypt mozna uruchamiac wielokrotnie.
"""
import json
import sys
import zlib
from pathlib import Path


def zmiana10(plansza, alias):
    h = zlib.crc32(f"{plansza}|{alias}".encode("utf-8"))
    r = (h % 2001) / 1000 - 1  # -1..1
    # Rozklad z ogonami: wiekszosc kafelkow blisko zera, kilka mocnych (do +-10%).
    return round(r * abs(r) * 100 * (1 + (h >> 11) % 3 * 0.35))


def main(sciezka):
    p = Path(sciezka)
    dane = json.loads(p.read_text(encoding="utf-8"))
    wynik = {"wersja": dane["wersja"], "mock": True,
             "UWAGA": "MOCK: uklad kafelkow jak w pipeline/heat.py, zmiany dzienne i udzialy WYMYSLONE, nie sa notowaniami.",
             "wygenerowano_utc": dane["wygenerowano_utc"], "plansze": []}
    for pl in dane["plansze"]:
        nowa = dict(pl)
        if nowa.get("dom"):
            nowa["dom"] = nowa["dom"].split()[0] + " 30%"
        nowa["k"] = [[x, y, w, h, zmiana10(pl["nazwa"], a), a] for x, y, w, h, _, a in pl["k"]]
        wynik["plansze"].append(nowa)
    p.write_text(json.dumps(wynik, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main(sys.argv[1])
