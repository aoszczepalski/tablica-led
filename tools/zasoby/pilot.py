"""Wkłada stronę pilota (firmware/pilot/*) do firmware jako stałe w pamięci flash.

  python tools/zasoby/pilot.py            zapisuje firmware/src/tablica/pilot_strona_gen.cpp
  python tools/zasoby/pilot.py --sprawdz  kończy błędem, gdy plik w repo jest nieaktualny

Strona leży we flashu razem z programem (nie w LittleFS): aktualizuje się razem z nim jednym wgraniem,
a kasowanie pamięci przy wgrywaniu nie może jej zgubić.
"""
import struct
import sys
import zlib
from pathlib import Path

KORZEN = Path(__file__).resolve().parents[2]
ZRODLA = KORZEN / "firmware" / "pilot"
CEL = KORZEN / "firmware" / "src" / "tablica" / "pilot_strona_gen.cpp"
ROZMIAR_IKONY = 192

TEKSTY = [
    ("kPilotIndex", "index.html"),
    ("kPilotCss", "pilot.css"),
    ("kPilotJs", "pilot.js"),
    ("kPilotPlanJs", "plan.js"),
    ("kPilotDrawJs", "rysuj.js"),
    ("kPilotTextJs", "napis.js"),
    ("kPilotAlarmsJs", "alarmy.js"),
    ("kPilotUpdateJs", "akt.js"),
    ("kPilotSelfTestJs", "samotest.js"),
    ("kPilotManifest", "manifest.webmanifest"),
]


def ikona_png():
    """Ciemny kwadrat z siatką kolorowych diod, jak tablica z bliska. Bez bibliotek zewnętrznych."""
    n = ROZMIAR_IKONY
    kolory = [(255, 90, 70), (255, 190, 60), (110, 220, 120), (90, 180, 255)]
    wiersze = bytearray()
    krok = n // 8
    for y in range(n):
        wiersze.append(0)  # filtr: brak
        for x in range(n):
            cx, cy = x % krok - krok // 2, y % krok - krok // 2
            blisko = cx * cx + cy * cy <= (krok * 0.34) ** 2
            if blisko and 8 <= x < n - 8 and 8 <= y < n - 8:
                r, g, b = kolory[(x // krok + y // krok) % 4]
            else:
                r, g, b = 11, 15, 20
            wiersze += bytes((r, g, b))

    def fragment(rodzaj, dane):
        crc = zlib.crc32(rodzaj + dane) & 0xFFFFFFFF
        return struct.pack(">I", len(dane)) + rodzaj + dane + struct.pack(">I", crc)

    return (b"\x89PNG\r\n\x1a\n"
            + fragment(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 2, 0, 0, 0))
            + fragment(b"IDAT", zlib.compress(bytes(wiersze), 9))
            + fragment(b"IEND", b""))


def zbuduj():
    wyjscie = ["// WYGENEROWANE przez tools/zasoby/pilot.py z firmware/pilot/. Nie edytować ręcznie.",
               '#include "pilot_strona.h"', ""]
    for nazwa, plik in TEKSTY:
        tekst = (ZRODLA / plik).read_text(encoding="utf-8")
        if ')PILOT"' in tekst:
            raise SystemExit(f"{plik}: zawiera ogranicznik tekstu surowego")
        wyjscie.append(f'const char {nazwa}[] = R"PILOT({tekst})PILOT";')
        wyjscie.append("")
    png = ikona_png()
    wiersze = [", ".join(str(b) for b in png[i:i + 24]) + "," for i in range(0, len(png), 24)]
    wyjscie.append("const unsigned char kPilotIcon[] = {")
    wyjscie += ["    " + w for w in wiersze]
    wyjscie.append("};")
    wyjscie.append(f"const unsigned kPilotIconSize = {len(png)};")
    return "\n".join(wyjscie) + "\n"


if __name__ == "__main__":
    tresc = zbuduj()
    if "--sprawdz" in sys.argv:
        if not CEL.exists() or CEL.read_text(encoding="utf-8") != tresc:
            sys.exit("strona pilota w firmware jest nieaktualna: uruchom python tools/zasoby/pilot.py")
        print("strona pilota aktualna")
    else:
        CEL.write_text(tresc, encoding="utf-8", newline="\n")
        print("zapisano", CEL.relative_to(KORZEN))
