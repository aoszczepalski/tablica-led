"""Obrazek przed i po dla cieniowania morza: python tools/mapy/porownanie_morza.py KATALOG_PRZED
KATALOG_PRZED to kopia dawnego assets/mapy/128x64. Wynik: docs/img/morze_przed_po.png (lipiec i styczeń, 6x)."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw

KORZEN = Path(__file__).resolve().parents[2]
przed = Path(sys.argv[1])
po = KORZEN / "assets" / "mapy" / "128x64"
K = 6
kafle = []
for m in ("07", "01"):
    for nazwa, kat in (("przed", przed), ("po", po)):
        kafle.append((f"{nazwa}, miesiac {m}", Image.open(kat / f"day_{m}.png").convert("RGB").resize((128 * K, 64 * K), Image.NEAREST)))
w, h = 128 * K, 64 * K
out = Image.new("RGB", (2 * w + 30, 2 * (h + 24) + 10), (20, 20, 20))
d = ImageDraw.Draw(out)
for n, (tekst, im) in enumerate(kafle):
    x, y = 10 + (n % 2) * (w + 10), 6 + (n // 2) * (h + 24)
    d.text((x, y), tekst, fill=(220, 220, 220))
    out.paste(im, (x, y + 14))
out.save(KORZEN / "docs" / "img" / "morze_przed_po.png")
