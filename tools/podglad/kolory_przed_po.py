"""Podglad przed i po zmianach kolorow dla osoby slabo rozrozniajacej barwy (docs/06_decyzje.md, 5.12.2026).

    python tools/podglad/kolory_przed_po.py [commit_przed]     (domyslnie 8ae3e11)

"Przed" to wzorce golden z podanego commitu (git show), "po" to wzorce z katalogu roboczego. Kazda dioda jest
okraglym punktem (szesc pikseli na diode). Zapisuje docs/img/kolory_przed_*.png, kolory_po_*.png oraz
kolory_po_deutan.png (te same ekrany w symulacji deuteranopii, Machado 2009, pelna ciezkosc). Warianty nocne
(zestaw "noc") maja jasnosc 25% i 6 bitow na kanal wg core/panel_model.cpp. To symulacja: wygladu na prawdziwych
panelach nie zastapi.
"""
import io
import math
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

KORZEN = Path(__file__).resolve().parents[2]
EKRANY = KORZEN / "tests" / "golden" / "ekrany"
WYJSCIE = KORZEN / "docs" / "img"
KROK = 6

ZESTAWY = {
    "dzien": [("dzien_1542_ok", 100), ("dzien_2130_ok", 100)],
    "niebo": [("niebo_00d_pogodnie", 100), ("niebo_00d_pochmurno", 100)],
    "uklad": [("uklad_dzis", 100)],
    "noc": [("dzien_2130_ok", 25), ("niebo_00d_pochmurno", 25), ("uklad_dzis", 25)],
}

DEUTAN = np.array([[0.367322, 0.860646, -0.227968], [0.280085, 0.672501, 0.047413], [-0.011820, 0.042940, 0.968881]])


def wczytaj(nazwa, commit):
    if commit is None:
        return np.array(Image.open(EKRANY / (nazwa + ".png")).convert("RGB"))
    dane = subprocess.check_output(["git", "show", f"{commit}:tests/golden/ekrany/{nazwa}.png"], cwd=KORZEN)
    return np.array(Image.open(io.BytesIO(dane)).convert("RGB"))


def sw_na_lin(v):
    v = v / 255.0
    return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)


def lin_na_sw(v):
    v = np.clip(v, 0, 1)
    return np.floor(np.where(v <= 0.0031308, 12.92 * v, 1.055 * v ** (1 / 2.4) - 0.055) * 255 + 0.5).astype(np.uint8)


def jasnosc_6_bitow(obraz, procent):
    """Ten sam wzor co tools/podglad/glebia_koloru.py: 6 bitow na kanal i jasnosc w procentach."""
    def duty(v):
        l = v * 100.0 / 255.0
        lin = l / 903.3 if l <= 8.0 else ((l + 16.0) / 116.0) ** 3
        return math.floor(lin * 63 + 0.5) / 63
    tabela = np.array([lin_na_sw(np.array(duty(v) * procent / 100.0)) for v in range(256)], dtype=np.uint8)
    return tabela[obraz]


def deutan(obraz):
    lin = sw_na_lin(obraz.astype(float)) @ DEUTAN.T
    return lin_na_sw(lin)


def diody(obraz):
    h, w = obraz.shape[:2]
    wynik = Image.new("RGB", (w * KROK, h * KROK), (12, 12, 12))
    rysik = ImageDraw.Draw(wynik)
    for y in range(h):
        for x in range(w):
            kolor = tuple(int(c) for c in obraz[y, x])
            if kolor == (0, 0, 0):
                kolor = (22, 22, 22)
            rysik.ellipse([x * KROK, y * KROK, x * KROK + KROK - 2, y * KROK + KROK - 2], fill=kolor)
    return wynik


def zloz(obrazy):
    szer = max(o.width for o in obrazy)
    wynik = Image.new("RGB", (szer, sum(o.height + 8 for o in obrazy)), (60, 60, 60))
    y = 0
    for o in obrazy:
        wynik.paste(o, (0, y))
        y += o.height + 8
    return wynik


def main():
    przed = sys.argv[1] if len(sys.argv) > 1 else "8ae3e11"
    WYJSCIE.mkdir(parents=True, exist_ok=True)
    po_deutan = []
    for zestaw, lista in ZESTAWY.items():
        for etykieta, commit in (("przed", przed), ("po", None)):
            klatki = []
            for nazwa, jasnosc in lista:
                obraz = wczytaj(nazwa, commit)
                if jasnosc != 100:
                    obraz = jasnosc_6_bitow(obraz, jasnosc)
                klatki.append(diody(obraz))
                if etykieta == "po" and zestaw != "noc":
                    po_deutan.append(diody(deutan(obraz)))
            cel = WYJSCIE / f"kolory_{etykieta}_{zestaw}.png"
            zloz(klatki).save(cel)
            print(cel.relative_to(KORZEN))
    cel = WYJSCIE / "kolory_po_deutan.png"
    zloz(po_deutan).save(cel)
    print(cel.relative_to(KORZEN))


if __name__ == "__main__":
    main()
