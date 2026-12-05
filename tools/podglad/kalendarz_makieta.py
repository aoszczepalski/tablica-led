"""Makieta ekranu KALENDARZ: node makieta_kalendarz.js, potem obrazy z diodami (jak heat) w docs/img/kalendarz_*.png.

    python tools/podglad/kalendarz_makieta.py [--przyklad | --wartosci plik.json] [katalog_wyjsciowy] [skala]

Domyslnie (--przyklad) wartosci POP i WYN sa wymyslone (kalendarz_przyklad_wartosci.json, jedyne dozwolone w repo).
--wartosci pozwala podac plik z prawdziwymi wartosciami; taki plik i obrazy z niego trzymac poza repo.

Wymaga node i Pillow. Opis i zalozenia: docs/15_kalendarz_makiety.md.
"""
import json
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

KORZEN = Path(__file__).resolve().parents[2]


def rysuj(px, skala):
    img = Image.new("RGB", (128 * skala, 64 * skala), (12, 12, 14))
    d = ImageDraw.Draw(img)
    for i, kol in enumerate(px):
        if not kol:
            continue
        x, y = i % 128, i // 128
        c = tuple(int(kol[j:j + 2], 16) for j in (1, 3, 5))
        d.ellipse([x * skala + 0.5, y * skala + 0.5, x * skala + skala - 1.5, y * skala + skala - 1.5], fill=c)
    return img


def main():
    arg = sys.argv[1:]
    wartosci = Path(__file__).with_name("kalendarz_przyklad_wartosci.json")
    if "--przyklad" in arg:
        arg.remove("--przyklad")
    if "--wartosci" in arg:
        i = arg.index("--wartosci")
        wartosci = Path(arg[i + 1])
        del arg[i:i + 2]
    cel = Path(arg[0]) if len(arg) > 0 else KORZEN / "docs" / "img"
    skala = int(arg[1]) if len(arg) > 1 else 6
    wyjscie = subprocess.run(["node", str(Path(__file__).with_name("makieta_kalendarz.js")), str(wartosci)], check=True,
                             capture_output=True, text=True, encoding="utf-8").stdout
    for k in json.loads(wyjscie):
        rysuj(k["px"], skala).save(cel / (k["nazwa"] + ".png"))
        print(k["nazwa"])


if __name__ == "__main__":
    main()
