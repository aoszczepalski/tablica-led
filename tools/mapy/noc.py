"""Światła miast na mapie nocnej: poziomy 0-3 dla każdej diody 128x64 z NASA Black Marble 2016 (VIIRS).

    python tools/mapy/noc.py BLACKMARBLE.jpg [--podglad PNG]

Źródło (pobrane za zgodą właściciela 4.12.2026, nie w repo): BlackMarble_2016_3km_gray.jpg, 13500x6750,
3,06 MB, https://assets.science.nasa.gov/content/dam/science/esd/eo/images/imagerecords/144000/144897/
(Visible Earth 144897, domena publiczna NASA). Wynik: assets/mapy/128x64/swiatla.png (odcienie szarości 0-3).

Od 5.12.2026 świeci tylko górne ok. 5% diod lądu (UDZIAL_SWIECACYCH), poziom 3 mają tylko metropolie (METROPOLIE).
Poprzednio: dioda dostawała poziom ze średniej jasności 24x24 próbek rzutu mapy (progi dobrane na oko, patrz PROGI), więc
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


# Największe metropolie dostają poziom 3 (ciepła biel). Długość i szerokość w stopniach.
METROPOLIE = {
    "Londyn": (-0.13, 51.5), "Paryz": (2.35, 48.86), "Moskwa": (37.6, 55.75), "Kair": (31.24, 30.04),
    "Delhi": (77.2, 28.6), "Mumbaj": (72.88, 19.07), "Pekin": (116.4, 39.9), "Szanghaj": (121.47, 31.23),
    "Tokio": (139.7, 35.7), "Seul": (126.98, 37.57), "Nowy Jork": (-74.0, 40.7), "Los Angeles": (-118.24, 34.05),
    "Meksyk": (-99.13, 19.43), "Sao Paulo": (-46.63, -23.55), "Buenos Aires": (-58.38, -34.6),
    "Stambul": (28.98, 41.0), "Dzakarta": (106.8, -6.2),
}
# Świeci tylko górny ułamek diod lądu (wg jasności z Black Marble); z nich poziom 2 dostaje górna czwarta.
UDZIAL_SWIECACYCH = 0.05
UDZIAL_POZIOMU_2 = 0.25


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
    prog = np.quantile(top[lad], 1 - UDZIAL_SWIECACYCH)
    swieci = lad & (top >= prog)
    lvl[swieci] = 1
    lvl[swieci & (top >= np.quantile(top[swieci], 1 - UDZIAL_POZIOMU_2))] = 2
    for nazwa, (lon, lat) in METROPOLIE.items():
        x, y = rzut.do_przodu(lon, lat)
        x0, y0 = int(x), int(y)
        kandydaci = [(yy, xx) for yy in range(y0 - 1, y0 + 2) for xx in range(x0 - 1, x0 + 2)
                     if 0 <= yy < H and 0 <= xx < W and lad[yy, xx]]
        if not kandydaci:
            print("uwaga: brak ladu przy", nazwa)
            continue
        yy, xx = max(kandydaci, key=lambda c: top[c])
        lvl[yy, xx] = 3
    print("diod ladu:", int(lad.sum()), "prog jasnosci:", round(float(prog), 2), "poziomy 1/2/3:",
          [int((lvl == k).sum()) for k in (1, 2, 3)])
    Image.fromarray(lvl).save(MAPY / "swiatla.png")
    if a.podglad:
        pal = np.array([[0, 0, 0], [176, 106, 24], [240, 168, 48], [255, 230, 176]], np.uint8)
        Image.fromarray(pal[lvl]).resize((W * 8, H * 8), Image.NEAREST).save(a.podglad)


if __name__ == "__main__":
    main()
