"""Mapa jasności Księżyca 96x96 (widok z Ziemi, północ u góry) z tekstury NASA.

Źródło: three.js examples/textures/planets/moon_1024.jpg (mapa równoodległościowa, długość 0 na środku).
python moon_albedo.py moon_1024.jpg ../../assets/ksiezyc/
"""
import sys, base64
import numpy as np
from PIL import Image, ImageFilter

src, out = sys.argv[1], sys.argv[2].rstrip('/') + '/'
img = Image.open(src).convert('L').filter(ImageFilter.GaussianBlur(7))  # usuwa cieniowanie rzeźby, zostaje albedo
im = np.asarray(img, dtype=np.float64); H, W = im.shape
N, SS = 96, 6
acc = np.zeros((N, N)); cnt = np.zeros((N, N))
for sy in range(SS):
    for sx in range(SS):
        xs = (np.arange(N) + (sx + 0.5) / SS) / N * 2 - 1
        ys = (np.arange(N) + (sy + 0.5) / SS) / N * 2 - 1
        X, Y = np.meshgrid(xs, ys); r2 = X * X + Y * Y; m = r2 < 1
        Z = np.sqrt(np.clip(1 - r2, 0, 1)); lat = np.arcsin(np.clip(-Y, -1, 1)); lon = np.arctan2(X, Z)
        u = ((lon / np.pi * 180 + 180) / 360 * W).astype(int) % W
        v = np.clip(((90 - lat / np.pi * 180) / 180 * H).astype(int), 0, H - 1)
        acc += np.where(m, im[v, u], 0); cnt += m
alb = np.where(cnt > 0, acc / np.maximum(cnt, 1), 0)
vals = alb[cnt > SS * SS * 0.5]
lo, hi = np.percentile(vals, 1), np.percentile(vals, 99.7)
n = np.clip((alb - lo) / (hi - lo), 0, 1)
n = 0.18 + 0.82 * n ** 1.6  # kontrast mórz na diodach
o = np.where(cnt > 0, (n * 254 + 1), 0).astype(np.uint8)
open(out + 'moon96.gray8.bin', 'wb').write(o.tobytes())
open(out + 'moon96.b64', 'w').write(base64.b64encode(o.tobytes()).decode())
Image.fromarray(o).save(out + 'moon96.png')
print('ok')
