"""Makiety ekranow SPOLKI (WIG20 i MAG 7) z prawdziwymi danymi: PNG z diodami jak heat_rdzen_N.png (6 pikseli na diode).

    python tools/podglad/spolki_makieta.py --przyklad     (dane zmyslone, obrazy do docs/img, jedyna wersja dla publicznego repo)
    python tools/podglad/spolki_makieta.py [dane.json]     (prawdziwe dane z zbierz_spolki.py, obrazy tylko do build/spolki_prywatne)

Dane zbiera tools/podglad/zbierz_spolki.py (plik danych nie jest sledzony w git). Rysuje makieta_spolki.js.
Zapisuje docs/img/spolki_*.png oraz spolki_deutan.png (symulacja deuteranopii, jak kolory_po_deutan.png).
"""
import json
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))
from kolory_przed_po import deutan  # noqa: E402

KROK = 6
WYJSCIE = KORZEN / "docs" / "img"
KLATKI = [
    # piatek po zamknieciu (dane swieze), drugi moment paska i zegara, szary (poniedzialek po zamknieciu), zolty (wtorek po zamknieciu)
    ("spolki_wig20", "wig20", "2026-12-04T17:07:27.4", 0),
    ("spolki_wig20_2", "wig20", "2026-12-04T17:07:52.0", 330),
    ("spolki_wig20_szary", "wig20", "2026-12-07T17:07:14.0", 0),
    ("spolki_wig20_zolty", "wig20", "2026-12-08T17:07:41.0", 0),
    ("spolki_m7", "m7", "2026-12-04T22:03:27.4", 0),
    ("spolki_m7_2", "m7", "2026-12-04T22:03:52.0", 330),
    ("spolki_m7_szary", "m7", "2026-12-07T22:03:14.0", 0),
    ("spolki_m7_zolty", "m7", "2026-12-08T22:03:41.0", 0),
    # migawka z dnia odciecia dywidendy NVDA (2.12.2026): DYW na pasku (dane: zbierz_spolki.py --stan=2026-12-02)
    ("spolki_m7_dyw", "m7", "2026-12-02T22:03:27.4", "NVDA+95"),
]


def na_obraz(a):
    """Tablica (64,128,3) na obraz z okraglymi diodami."""
    img = Image.new("RGB", (128 * KROK, 64 * KROK), (12, 12, 14))
    d = ImageDraw.Draw(img)
    for y in range(64):
        for x in range(128):
            d.ellipse([x * KROK + 0.5, y * KROK + 0.5, x * KROK + KROK - 1.5, y * KROK + KROK - 1.5], fill=tuple(int(v) for v in a[y, x]))
    return img


def piksele(px):
    a = np.zeros((64, 128, 3), dtype=np.uint8)
    for i, kol in enumerate(px):
        if kol:
            a[i // 128, i % 128] = [int(kol[k:k + 2], 16) for k in (1, 3, 5)]
    return a


def main():
    przyklad = "--przyklad" in sys.argv
    argv = [a for a in sys.argv[1:] if not a.startswith("--")]
    katalog = KORZEN / "tools" / "podglad"
    dane = katalog / ("dane_spolki_przyklad.json" if przyklad else "dane_spolki_makieta.json")
    if argv:
        dane = Path(argv[0])
    dyw = dane.with_name(dane.stem + "_dyw.json")
    wyjscie = WYJSCIE if przyklad else KORZEN / "build" / "spolki_prywatne"  # prawdziwe dane nigdy do docs/img
    wyjscie.mkdir(parents=True, exist_ok=True)
    tmp = KORZEN / "build"
    tmp.mkdir(exist_ok=True)
    wej = tmp / "spolki_klatki.json"
    wej.write_text(json.dumps([{"plik": n, "ekran": e, "teraz": t, "pasek": p, **({"dane": str(dyw)} if n.endswith("_dyw") else {})} for n, e, t, p in KLATKI]), encoding="utf-8")
    wynik = subprocess.run(["node", str(KORZEN / "tools" / "podglad" / "makieta_spolki.js"), str(dane), str(wej)],
                           capture_output=True, text=True, check=True, encoding="utf-8")
    klatki = {k["plik"]: k for k in json.loads(wynik.stdout)}
    for nazwa, k in klatki.items():
        na_obraz(piksele(k["px"])).save(wyjscie / (nazwa + ".png"))
        print(nazwa, "dlugosc paska", k["dlugoscPaska"], "szer. kapitalizacji", k.get("szerokoscKap"))
    kafle = [np.array(na_obraz(deutan(piksele(klatki[n]["px"])))) for n in ("spolki_wig20", "spolki_m7")]
    Image.fromarray(np.vstack(kafle)).save(wyjscie / "spolki_deutan.png")


if __name__ == "__main__":
    main()
