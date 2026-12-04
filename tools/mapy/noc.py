"""Światła miast na mapie nocnej: poziomy 0-3 dla każdej diody 128x64 z NASA Black Marble 2016 (VIIRS).

    python tools/mapy/noc.py BLACKMARBLE.jpg [--podglad PNG]

Źródło (pobrane za zgodą właściciela 4.12.2026, nie w repo): BlackMarble_2016_3km_gray.jpg, 13500x6750,
3,06 MB, https://assets.science.nasa.gov/content/dam/science/esd/eo/images/imagerecords/144000/144897/
(Visible Earth 144897, domena publiczna NASA). Wynik: assets/mapy/128x64/swiatla.png (odcienie szarości 0-3).

Dioda dostaje poziom ze średniej jasności 24x24 próbek rzutu mapy (progi dobrane na oko, patrz PROGI), więc
sznury nadmorskie, Nil i drogi (wąskie, ale jasne) nie giną w średniej z ciemnego otoczenia. Progi poziomów
są w tym pliku. Światło dostają tylko diody lądu (mapa dzienna: nie ocean, nie lód morski).
"""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import klasy  # noqa: E402
import rzut  # noqa: E402

KORZEN = Path(__file__).resolve().parents[2]
MAPY = KORZEN / "assets" / "mapy" / "128x64"
W, H, SUB = rzut.W, rzut.H, 24
# Progi dla średniej jasności z próbek (0-255 w obrazie Black Marble, skala rozciągnięta przez NASA): poziom 1, 2, 3.
PROGI = (2.5, 9.0, 25.0)


def maska_ladu():
    with Image.open(MAPY / "day_01.png") as im:
        rgb = np.asarray(im.convert("RGB"))
    return np.array([[klasy.klasa(*map(int, p)) in (klasy.LAND, klasy.SNOW) for p in row] for row in rgb])


def poziomy(tekstura):
    xs = (np.arange(W * SUB) + 0.5) / SUB
    ys = (np.arange(H * SUB) + 0.5) / SUB
    lon, lat, _ = rzut.wstecz(*np.meshgrid(xs, ys))
    th, tw = tekstura.shape
    i = np.clip(((lon + 180) / 360 * tw).astype(int), 0, tw - 1)
    j = np.clip(((90 - lat) / 180 * th).astype(int), 0, th - 1)
    blok = tekstura[j, i].astype(float).reshape(H, SUB, W, SUB).transpose(0, 2, 1, 3).reshape(H, W, -1)
    blok.sort(axis=2)
    return blok.mean(axis=2)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("zrodlo")
    ap.add_argument("--podglad")
    a = ap.parse_args()
    Image.MAX_IMAGE_PIXELS = None
    tex = np.asarray(Image.open(a.zrodlo).convert("L"))
    top = poziomy(tex)
    lad = maska_ladu()
    lvl = np.zeros((H, W), np.uint8)
    for k, p in enumerate(PROGI, 1):
        lvl[(top >= p) & lad] = k
    print("diod ladu:", int(lad.sum()), "poziomy 1/2/3:", [int((lvl == k).sum()) for k in (1, 2, 3)])
    Image.fromarray(lvl).save(MAPY / "swiatla.png")
    if a.podglad:
        pal = np.array([[0, 0, 0], [110, 60, 10], [230, 140, 30], [255, 220, 120]], np.uint8)
        Image.fromarray(pal[lvl]).resize((W * 8, H * 8), Image.NEAREST).save(a.podglad)


if __name__ == "__main__":
    main()
