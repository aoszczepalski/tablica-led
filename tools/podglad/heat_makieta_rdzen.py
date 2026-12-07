"""Makieta heat map z RDZENIA (core/screens/heat_screen): plik heatmapy.json -> PNG 128x64 powiekszone, okragle diody.

    python tools/podglad/heat_makieta_rdzen.py PLIK.json KATALOG_WYJSCIA [--przyklad] [--teraz RRRR-MM-DD GG:MM] [--skala 6]

Buduje tools/podglad/heat_render.cpp kompilatorem z pakietu ziglang (jak tools/testy.py) i rysuje kazda plansze rdzeniem.
Prawdziwe dane: KATALOG_WYJSCIA tylko poza repo albo w .gitignore (build/heat_prywatne). Do docs/img tylko wersja --przyklad
(plik mock/heatmapy.json na danych zmyslonych), z napisem PRZYKLAD (dane zmyslone) pod obrazem.
"""
import shutil
import subprocess
import sys
from datetime import datetime
from pathlib import Path

from PIL import Image, ImageDraw

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN / "tools"))
from testy import FLAGI, kompilator  # noqa: E402


def zbuduj(cel):
    zrodla = sorted((KORZEN / "core").rglob("*.cpp"))
    polecenie = kompilator(None) + FLAGI + ["-I", str(KORZEN / "core"), "-o", str(cel),
                                            str(KORZEN / "tools" / "podglad" / "heat_render.cpp")] + [str(z) for z in zrodla]
    subprocess.run(polecenie, check=True, cwd=KORZEN)


def ppm_na_obraz(sciezka, skala):
    dane = Path(sciezka).read_bytes()
    px = dane[dane.index(b"255\n") + 4:]
    img = Image.new("RGB", (128 * skala, 64 * skala), (12, 12, 14))
    d = ImageDraw.Draw(img)
    for i in range(128 * 64):
        x, y = i % 128, i // 128
        d.ellipse([x * skala + 0.5, y * skala + 0.5, x * skala + skala - 1.5, y * skala + skala - 1.5],
                  fill=tuple(px[i * 3:i * 3 + 3]))
    return img


def main():
    argv = [a for a in sys.argv[1:] if not a.startswith("--") and not a[:1].isdigit()]
    przyklad = "--przyklad" in sys.argv
    skala = int(sys.argv[sys.argv.index("--skala") + 1]) if "--skala" in sys.argv else 6
    teraz = datetime.now()
    if "--teraz" in sys.argv:
        i = sys.argv.index("--teraz")
        teraz = datetime.strptime(sys.argv[i + 1] + " " + sys.argv[i + 2], "%Y-%m-%d %H:%M")
    plik, wyjscie = Path(argv[0]), Path(argv[1])
    wyjscie.mkdir(parents=True, exist_ok=True)
    narzedzie = KORZEN / "build" / ("heat_render.exe" if sys.platform == "win32" else "heat_render")
    narzedzie.parent.mkdir(exist_ok=True)
    zbuduj(narzedzie)
    tmp = KORZEN / "build" / "heat_ppm"
    shutil.rmtree(tmp, ignore_errors=True)
    tmp.mkdir(parents=True)
    subprocess.run([str(narzedzie), str(plik), str(tmp), str(teraz.year), str(teraz.month), str(teraz.day),
                    str(teraz.hour), str(teraz.minute)], check=True)
    nazwy = ["sp500", "wig", "stoxx600", "krypto"]
    for i, p in enumerate(sorted(tmp.glob("heat_*.ppm"))):
        img = ppm_na_obraz(p, skala)
        if przyklad:
            plotno = Image.new("RGB", (img.width, img.height + 18), (30, 30, 34))
            plotno.paste(img, (0, 0))
            ImageDraw.Draw(plotno).text((6, img.height + 3), "PRZYKLAD (dane zmyslone, nie notowania)", fill=(255, 176, 0))
            img = plotno
        cel = wyjscie / f"heat_{'przyklad_' if przyklad else ''}{nazwy[i]}.png"
        img.save(cel)
        print(cel)


if __name__ == "__main__":
    main()
