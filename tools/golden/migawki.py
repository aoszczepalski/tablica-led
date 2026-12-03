"""Migawki golden: wzorce rodzin dzien_* i mapa_* pochodzą z rdzenia C++, nie z makiet.

    python tools/golden/migawki.py     przepisuje build/wyniki/ekran_<nazwa>.ppm (zapisuje je test ekranów)
                                       do tests/golden/ekrany/<nazwa>.png

Świadoma aktualizacja po zmianie wyglądu zatwierdzonej przez właściciela: najpierw
python tools/testy.py (zgłosi różnice), potem ten skrypt, potem ponownie testy.
"""
import json
import sys
from pathlib import Path

from PIL import Image

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN / "tools" / "golden"))
from generuj import MIGAWKI, EKRANY, MANIFEST  # noqa: E402

WYNIKI = KORZEN / "build" / "wyniki"


def main():
    lista = json.loads(MANIFEST.read_text(encoding="utf-8"))
    n = 0
    for p in lista:
        if not p["nazwa"].startswith(MIGAWKI):
            continue
        ppm = WYNIKI / f"ekran_{p['nazwa']}.ppm"
        if not ppm.exists():
            sys.exit(f"brak {ppm}: uruchom najpierw tools/testy.py")
        with Image.open(ppm) as obraz:
            obraz.convert("RGB").save(EKRANY / (p["nazwa"] + ".png"))
        n += 1
    print(f"zapisane migawki: {n}")


if __name__ == "__main__":
    main()
