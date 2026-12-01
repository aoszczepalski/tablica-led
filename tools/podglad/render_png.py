"""Wzorcowy PNG ekranu 128x64 z makiety (1 dioda = 1 piksel, opcjonalnie powiekszony).

python render_png.py ../../design/finalna/F1_Dzien.dc.html '{"godzina":"15:42"}' 2026-12-01T14:42:00Z wynik.png [skala]
Wymaga: node, Pillow. Mapy brane z assets/mapy/128x64.
"""
import json, subprocess, sys, os
from PIL import Image

here = os.path.dirname(os.path.abspath(__file__))
f, props, iso, outp = sys.argv[1:5]
scale = int(sys.argv[5]) if len(sys.argv) > 5 else 1
# Strona F5 "niebo jak geochron" ma inną budowę niż pozostałe makiety i własny program.
renderer = ('render_f5.js' if 'niebo_geochron' in os.path.basename(f)
            else 'makieta_f7.js' if 'Mandelbrot' in os.path.basename(f)
            else 'makieta_f8.js' if 'Warszawa' in os.path.basename(f) else 'render_ref.js')
d = json.loads(subprocess.check_output(['node', os.path.join(here, renderer), f, props, iso]))
img = Image.new('RGB', (128, 64), (0, 0, 0))
if 'noc' in d:
    maps = os.path.join(here, '..', '..', 'assets', 'mapy', '128x64')
    day = Image.open(os.path.join(maps, 'day_%02d.png' % d['miesiac'])).convert('RGB')
    night = Image.open(os.path.join(maps, 'night.png')).convert('RGB')
    for x, k in enumerate(d['noc']):
        for y in range(64):
            if y < k['nT'] or y >= 64 - k['nB']:
                img.putpixel((x, y), night.getpixel((x, y)))
            elif y < k['nT'] + k['tT'] or y >= 64 - k['nB'] - k['tB']:
                r, g, b = day.getpixel((x, y)); img.putpixel((x, y), (r // 2, g // 2, b // 2 + 6))
            else:
                img.putpixel((x, y), day.getpixel((x, y)))
def hexc(c):
    c = c.lstrip('#'); return tuple(int(c[i:i + 2], 16) for i in (0, 2, 4))
def draw(runs, oy=0):
    for r in runs:
        for i in range(int(r['w'])):
            x, y = int(r['x']) + i, int(r['y']) + oy
            if 0 <= x < 128 and 0 <= y < 64: img.putpixel((x, y), hexc(r['c']))
draw(d['piksele'])
if 'pasek' in d: draw(d['pasek']['piksele'], int(d['pasek']['y']))
if scale > 1: img = img.resize((128 * scale, 64 * scale), Image.NEAREST)
img.save(outp)
print(outp)
