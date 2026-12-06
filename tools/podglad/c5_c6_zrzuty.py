"""Zrzuty C5 (napis, odliczanie) i C6 (baner alarmu) z RDZENIA: czcionki, zegar i ekran Notowania z prawdziwego kodu.

    python tools/podglad/c5_c6_zrzuty.py [KATALOG_WYJSCIA]      (domyslnie docs/img)
    python tools/podglad/c5_c6_zrzuty.py --fonty-i-parytet      (zapisuje build/c5_fonty.json i build/c5_parytet.json)

Buduje tools/podglad/c5_c6_render.cpp kompilatorem z pakietu ziglang (jak tools/testy.py). To tylko podglad
propozycji ukladu z docs/20 i docs/21: w rdzeniu nie ma jeszcze ekranu napisu, odliczania ani baneru.
Dane to mock/dane.json (dane zmyslone, 1.12.2026 15:42).
"""
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN / "tools"))
from testy import FLAGI, kompilator  # noqa: E402


def zbuduj(cel):
    zrodla = sorted((KORZEN / "core").rglob("*.cpp"))
    polecenie = kompilator(None) + FLAGI + ["-I", str(KORZEN / "core"), "-o", str(cel),
                                            str(KORZEN / "tools" / "podglad" / "c5_c6_render.cpp")] + [str(z) for z in zrodla]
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
    build = KORZEN / "build"
    build.mkdir(exist_ok=True)
    narzedzie = build / ("c5_c6_render.exe" if sys.platform == "win32" else "c5_c6_render")
    zbuduj(narzedzie)
    if "--fonty-i-parytet" in sys.argv:
        (build / "c5_fonty.json").write_bytes(subprocess.run([str(narzedzie), "--fonty"], check=True, capture_output=True).stdout)
        (build / "c5_parytet.json").write_bytes(subprocess.run([str(narzedzie), "--parytet"], check=True, capture_output=True).stdout)
        print("zapisano build/c5_fonty.json i build/c5_parytet.json")
        return
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    wyjscie = Path(args[0]) if args else KORZEN / "docs" / "img"
    tmp = build / "c5_c6_ppm"
    tmp.mkdir(exist_ok=True)
    subprocess.run([str(narzedzie), str(tmp), str(KORZEN / "mock" / "dane.json")], check=True)
    for p in sorted(tmp.glob("c[56]_*.ppm")):
        ppm_na_obraz(p, 6).save(wyjscie / (p.stem + ".png"))
        print(p.stem)


if __name__ == "__main__":
    main()
