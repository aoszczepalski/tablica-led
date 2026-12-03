"""Porównanie 8 bitów, 6 bitów bez ditheringu i 6 bitów z ditheringiem 4x4 (core/panel_model.cpp, ditheredCode)
na kolor (opcja pamięci paneli, docs/11_odpornosc.md, punkt 5).
Te same wzorce golden przepuszczone przez wzór z core/panel_model.cpp (panelDuty, previewChannel).
Użycie: python tools/podglad/glebia_koloru.py  ->  docs/img/glebia_koloru_8_vs_6.png"""
import math
import os
import numpy as np
from PIL import Image, ImageDraw

ROOT = os.path.join(os.path.dirname(__file__), '..', '..')
EKRANY = os.path.join(ROOT, 'tests', 'golden', 'ekrany')
PRZYKLADY = [('dzien_0845_ok', 'Dzien (notowania)'), ('mapa_lipiec_1200', 'Mapa'), ('swieta_niebo_2412_0800_wschod', 'Niebo F5 (wschod)'), ('swieta_niebo_2412_1130_poludnie', 'Niebo F5 (poludnie)'), ('niebo_00d_pogodnie', 'Ksiezyc i niebo (F3)')]

def duty(v, bits):
    l = v * 100.0 / 255.0
    lin = l / 903.3 if l <= 8.0 else ((l + 16.0) / 116.0) ** 3
    steps = (1 << bits) - 1
    return math.floor(lin * steps + 0.5) / steps

def preview(img, bits, brightness):
    lut = []
    for v in range(256):
        lin = duty(v, bits) * brightness / 100.0
        enc = 12.92 * lin if lin <= 0.0031308 else 1.055 * lin ** (1 / 2.4) - 0.055
        lut.append(math.floor(enc * 255.0 + 0.5))
    return np.array(lut, dtype=np.uint8)[img]

BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])

def preview_dither(img, bits, brightness):
    """Jak ditheredCode: gamma w ulamkach przed obcieciem, prog z macierzy Bayera 4x4 zalezny od (x, y)."""
    mx = (1 << bits) - 1
    lin = np.array([(v * 100.0 / 255.0) / 903.3 if v * 100.0 / 255.0 <= 8.0 else ((v * 100.0 / 255.0 + 16.0) / 116.0) ** 3 for v in range(256)]) * mx
    h, w = img.shape[:2]
    thr = (BAYER[np.arange(h)[:, None] % 4, np.arange(w)[None, :] % 4] + 0.5) / 16.0
    code = np.minimum(np.floor(lin[img] + thr[:, :, None]), mx)
    l = code / mx * brightness / 100.0
    enc = np.where(l <= 0.0031308, 12.92 * l, 1.055 * np.power(l, 1 / 2.4) - 0.055)
    return np.floor(enc * 255.0 + 0.5).astype(np.uint8)

def main():
    zoom = 4
    rows = []
    for brightness, etykieta in ((100, 'jasnosc 100%'), (30, 'jasnosc 30% (noc)')):
        for nazwa, opis in PRZYKLADY:
            path = os.path.join(EKRANY, nazwa + '.png')
            if not os.path.exists(path):
                continue
            src = np.array(Image.open(path).convert('RGB'))
            a, b, c = preview(src, 8, brightness), preview(src, 6, brightness), preview_dither(src, 6, brightness)
            diff = np.abs(a.astype(int) - c.astype(int))
            wzmocnione = np.clip(diff * 8, 0, 255).astype(np.uint8)
            tiles = [Image.fromarray(x).resize((src.shape[1] * zoom // 2, src.shape[0] * zoom // 2), Image.NEAREST) for x in (a, b, c, wzmocnione)]
            h, w = tiles[0].height, tiles[0].width
            row = Image.new('RGB', (w * 4 + 30, h + 20), (20, 20, 20))
            d = ImageDraw.Draw(row)
            d.text((4, 4), f'{opis}, {etykieta}: 8 bitow | 6 bitow | 6 bitow z ditheringiem 4x4 | roznica 8 vs dithering x8 (najwieksza {int(diff.max())}/255, srednia {diff.mean():.2f})', fill=(255, 255, 255))
            for i, t in enumerate(tiles):
                row.paste(t, (i * (w + 10), 20))
            rows.append(row)
    out = Image.new('RGB', (rows[0].width, sum(r.height for r in rows)))
    y = 0
    for r in rows:
        out.paste(r, (0, y)); y += r.height
    dst = os.path.join(ROOT, 'docs', 'img', 'glebia_koloru_8_vs_6.png')
    out.save(dst)
    print('zapisano', dst, out.size)

main()
