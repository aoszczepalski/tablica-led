"""Klatka PPM 128x64 z rdzenia (build/heat_N.ppm) na PNG z okrągłymi diodami.

    python tools/podglad/ppm_na_png.py wejscie.ppm wyjscie.png [skala]
"""
import sys

from PIL import Image, ImageDraw


def main():
    wej, wyj = sys.argv[1], sys.argv[2]
    skala = int(sys.argv[3]) if len(sys.argv) > 3 else 6
    dane = open(wej, "rb").read()
    poczatek = dane.index(b"255\n") + 4
    px = dane[poczatek:]
    img = Image.new("RGB", (128 * skala, 64 * skala), (12, 12, 14))
    d = ImageDraw.Draw(img)
    for i in range(128 * 64):
        x, y = i % 128, i // 128
        c = tuple(px[i * 3:i * 3 + 3])
        d.ellipse([x * skala + 0.5, y * skala + 0.5, x * skala + skala - 1.5, y * skala + skala - 1.5], fill=c)
    img.save(wyj)


if __name__ == "__main__":
    main()
