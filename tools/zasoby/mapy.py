"""Mapy świata i mapa Księżyca jako tablice C++ (core/assets/maps_gen.*, moon_gen.*).

    python tools/zasoby/mapy.py              zapisuje pliki
    python tools/zasoby/mapy.py --sprawdz    kończy błędem, gdy pliki w repo są nieaktualne

Źródła: assets/mapy/128x64/*.png i assets/ksiezyc/moon96.gray8.bin. Mapy mają razem mniej niż
256 kolorów, więc każda dioda to jeden bajt (numer koloru we wspólnej palecie), bez żadnej straty.
"""
import argparse
import json
import sys
from pathlib import Path

from PIL import Image

KORZEN = Path(__file__).resolve().parents[2]
MAPY = KORZEN / "assets" / "mapy" / "128x64"
KSIEZYC = KORZEN / "assets" / "ksiezyc" / "moon96.gray8.bin"
CEL = KORZEN / "core" / "assets"
NAGLOWEK = ("// WYGENEROWANE przez tools/zasoby/mapy.py z katalogu assets/.\n"
            "// Nie edytować ręcznie.\n")
SZEROKOSC, WYSOKOSC, BOK_KSIEZYCA = 128, 64, 96


def bajty(dane, w_wierszu=32):
    return "\n".join("    " + "".join(f"{b}," for b in dane[i:i + w_wierszu])
                     for i in range(0, len(dane), w_wierszu))


def piksele(wariant, nazwa):
    with Image.open(KORZEN / "assets" / "mapy" / wariant / "128x64" / f"{nazwa}.png") as obraz:
        if obraz.size != (SZEROKOSC, WYSOKOSC):
            sys.exit(f"{nazwa}.png: zły rozmiar {obraz.size}")
        rgb = obraz.convert("RGB").tobytes()
    return [tuple(rgb[i:i + 3]) for i in range(0, len(rgb), 3)]


WARIANTY = ("A", "B", "C")  # warianty rzutu mapy, patrz tools/mapy/rzut.py


def mapy():
    nazwy = [f"day_{m:02d}" for m in range(1, 13)] + ["night"]
    obrazy = {}
    ramki = {}
    for w in WARIANTY:
        for n in nazwy:
            obrazy[w, n] = piksele(w, n)
        ramki[w] = json.loads((KORZEN / "assets" / "mapy" / w / "ramka.json").read_text(encoding="utf-8"))
    paleta = sorted({kolor for obraz in obrazy.values() for kolor in obraz})
    if len(paleta) > 256:
        sys.exit(f"mapy mają {len(paleta)} kolorów, a w jednym bajcie mieści się 256")
    numer = {kolor: i for i, kolor in enumerate(paleta)}
    naglowek = (NAGLOWEK + '#pragma once\n#include <cstdint>\n\n#include "../colors.h"\n\n'
                "namespace tablica {\nnamespace gen {\n\n"
                f"constexpr int kMapPixels = {SZEROKOSC} * {WYSOKOSC};\n"
                f"constexpr int kMapVariants = {len(WARIANTY)};\n"
                "// Wspólna paleta wszystkich map.\n"
                "extern const Rgb kMapPalette[];\n"
                "extern const int kMapPaletteSize;\n"
                "// Warianty rzutu, mapy dzienne od stycznia do grudnia i mapa nocna: numery kolorów wiersz po wierszu od góry.\n"
                "extern const uint8_t kDayMaps[kMapVariants][12][kMapPixels];\n"
                "extern const uint8_t kNightMap[kMapVariants][kMapPixels];\n"
                "// Lewe górne rogi dwóch bloków zegara (godzina i data: x, y; dwa miasta: x, y) dla każdego wariantu.\n"
                "extern const int kMapFrame[kMapVariants][4];\n\n"
                "}  // namespace gen\n}  // namespace tablica\n")
    kolory = "\n".join("    rgb(0x%02x%02x%02x)," % k for k in paleta)
    dzienne = "\n".join(
        "{  // wariant " + w + "\n" + "\n".join(
            "{  // " + n + "\n" + bajty([numer[k] for k in obrazy[w, n]]) + "\n}," for n in nazwy[:12]) + "\n},"
        for w in WARIANTY)
    nocne = "\n".join("{  // wariant " + w + "\n" + bajty([numer[k] for k in obrazy[w, "night"]]) + "\n},"
                      for w in WARIANTY)
    ramka = ", ".join("{%d, %d, %d, %d}" % (ramki[w]["gora"]["x"], ramki[w]["gora"]["y"], ramki[w]["dol"]["x"], ramki[w]["dol"]["y"]) for w in WARIANTY)
    kod = (NAGLOWEK + '#include "maps_gen.h"\n\nnamespace tablica {\nnamespace gen {\n\n'
           f"const Rgb kMapPalette[] = {{\n{kolory}\n}};\n"
           f"const int kMapPaletteSize = {len(paleta)};\n\n"
           f"const uint8_t kDayMaps[kMapVariants][12][kMapPixels] = {{\n{dzienne}\n}};\n\n"
           f"const uint8_t kNightMap[kMapVariants][kMapPixels] = {{\n{nocne}\n}};\n\n"
           f"const int kMapFrame[kMapVariants][4] = {{{ramka}}};\n\n"
           "}  // namespace gen\n}  // namespace tablica\n")
    return {"maps_gen.h": naglowek, "maps_gen.cpp": kod}


def ksiezyc():
    dane = KSIEZYC.read_bytes()
    if len(dane) != BOK_KSIEZYCA ** 2:
        sys.exit("moon96.gray8.bin: zły rozmiar")
    naglowek = (NAGLOWEK + "#pragma once\n#include <cstdint>\n\nnamespace tablica {\nnamespace gen {\n\n"
                f"constexpr int kMoonSize = {BOK_KSIEZYCA};\n"
                "// Jasność powierzchni widzianej z Ziemi, północ u góry, wiersz po wierszu.\n"
                "extern const uint8_t kMoonAlbedo[kMoonSize * kMoonSize];\n\n"
                "}  // namespace gen\n}  // namespace tablica\n")
    kod = (NAGLOWEK + '#include "moon_gen.h"\n\nnamespace tablica {\nnamespace gen {\n\n'
           f"const uint8_t kMoonAlbedo[kMoonSize * kMoonSize] = {{\n{bajty(list(dane))}\n}};\n\n"
           "}  // namespace gen\n}  // namespace tablica\n")
    return {"moon_gen.h": naglowek, "moon_gen.cpp": kod}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sprawdz", action="store_true", help="tylko porównaj, nic nie zapisuj")
    args = parser.parse_args()
    pliki = {**mapy(), **ksiezyc()}
    nieaktualne = []
    for nazwa, tresc in pliki.items():
        cel = CEL / nazwa
        if args.sprawdz:
            jest = cel.read_text(encoding="utf-8").replace("\r\n", "\n") if cel.exists() else None
            if jest != tresc:
                nieaktualne.append(nazwa)
        else:
            cel.write_text(tresc, encoding="utf-8", newline="\n")
            print("zapisany", cel.relative_to(KORZEN).as_posix())
    if nieaktualne:
        sys.exit("NIEAKTUALNE: " + ", ".join(nieaktualne) + ". Uruchom: python tools/zasoby/mapy.py")
    if args.sprawdz:
        print("mapy i Księżyc aktualne")


if __name__ == "__main__":
    main()
