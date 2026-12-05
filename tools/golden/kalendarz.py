"""Wzorce golden ekranu KALENDARZ: PNG 128x64 prosto z makiety tools/podglad/makieta_kalendarz.js.

    python tools/golden/kalendarz.py             zapisuje tests/golden/kalendarz/ (świadoma aktualizacja wzorca)
    python tools/golden/kalendarz.py --sprawdz   porównuje repo z makietą i z konwerterem, niczego nie zmienia

Makieta ma wpisane na stałe 27 zdarzeń grudnia 2026; rdzeń czyta kalendarz.json z konwertera (pipeline/kalendarz.py)
z tego samego YAML bez pozycji, których makiety nie pokazują (POMIN), z wartościami przykładowymi POP i WYN.
Test rdzenia: tests/test_kalendarz.cpp (przypadki.tsv: nazwa, widok, czas warszawski, zegar ekranu w ms).
"""
import argparse
import json
import subprocess
import sys
from pathlib import Path

from PIL import Image

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN))
from pipeline import kalendarz  # noqa: E402

KATALOG = KORZEN / "tests" / "golden" / "kalendarz"
MAKIETA = KORZEN / "tools" / "podglad" / "makieta_kalendarz.js"
YAML = KORZEN / "mock" / "kalendarz_2026-12.yaml"
WARTOSCI = KORZEN / "tools" / "podglad" / "kalendarz_przyklad_wartosci.json"
# Pozycje YAML, których makieta nie ma (decyzja właściciela: nie pokazane w makietach): RPP, konferencja NBP, HICP, PKB EZ.
POMIN = ("rpp_12", "nbp_konf_12", "ez_hicp_flash_11", "ez_hicp_final_11", "ez_hicp_flash_12", "ez_pkb_q3")
TERAZ = "2026-12-05T10:00:00Z"
# nazwa makiety, widok (0 dzień, 1 tydzień, 2 miesiąc), dzień, godzina, minuta, sekunda, zegar ekranu w ms
PRZYPADKI = (
    ("kalendarz_dzien", 0, 9, 13, 22, 40, 0),
    ("kalendarz_dzien_odliczanie", 0, 10, 12, 15, 5, 0),
    ("kalendarz_dzien_miganie_a", 0, 10, 14, 30, 10, 0),
    ("kalendarz_dzien_miganie_b", 0, 10, 14, 30, 11, 0),
    ("kalendarz_dzien_po_publikacji", 0, 4, 15, 0, 20, 0),
    ("kalendarz_dzien_strona1", 0, 17, 12, 41, 15, 0),
    ("kalendarz_dzien_strona2", 0, 17, 12, 41, 21, 6000),
    ("kalendarz_tydzien", 1, 10, 12, 15, 5, 0),
    ("kalendarz_tydzien_17_a", 1, 16, 9, 5, 12, 0),
    ("kalendarz_tydzien_17_b", 1, 16, 9, 5, 18, 6000),
    ("kalendarz_tydzien_swieta", 1, 22, 9, 5, 12, 0),
    ("kalendarz_miesiac", 2, 16, 9, 5, 12, 0),
    ("kalendarz_miesiac_b", 2, 16, 9, 5, 18, 6000),
    ("kalendarz_miesiac_c", 2, 16, 9, 5, 24, 12000),
)


def rysunki():
    wyjscie = subprocess.run(["node", str(MAKIETA), str(WARTOSCI)], check=True, capture_output=True, text=True,
                             encoding="utf-8").stdout
    return {k["nazwa"]: k["px"] for k in json.loads(wyjscie)}


def obraz(px):
    img = Image.new("RGB", (128, 64), (0, 0, 0))
    dane = [(0, 0, 0) if not k else tuple(int(k[j:j + 2], 16) for j in (1, 3, 5)) for k in px]
    img.putdata(dane)
    return img


def plik_json():
    dane = kalendarz.czytaj_yaml(YAML.read_text(encoding="utf-8"))
    dane["zdarzenia"] = [p for p in dane["zdarzenia"] if p["id"] not in POMIN]
    wartosci = json.loads(WARTOSCI.read_text(encoding="utf-8"))
    from datetime import datetime
    teraz = datetime.fromisoformat(TERAZ.replace("Z", "+00:00"))
    return kalendarz.na_tekst(kalendarz.zbuduj(dane, wartosci, teraz, mock=True))


def tabela():
    return "".join(f"{n}\t{w}\t2026\t12\t{d}\t{g}\t{m}\t{s}\t{z}\n" for n, w, d, g, m, s, z in PRZYPADKI)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sprawdz", action="store_true")
    args = ap.parse_args()
    rys = rysunki()
    brak = [p[0] for p in PRZYPADKI if p[0] not in rys]
    if brak:
        sys.exit(f"makieta nie rysuje: {brak}")
    zle = []
    KATALOG.mkdir(parents=True, exist_ok=True)
    for p in PRZYPADKI:
        cel = KATALOG / (p[0] + ".png")
        nowy = obraz(rys[p[0]])
        if args.sprawdz:
            if not cel.exists() or list(Image.open(cel).convert("RGB").getdata()) != list(nowy.getdata()):
                zle.append(cel.name)
        else:
            nowy.save(cel)
    for nazwa, tekst in (("zdarzenia.json", plik_json()), ("przypadki.tsv", tabela())):
        cel = KATALOG / nazwa
        if args.sprawdz:
            if not cel.exists() or cel.read_text(encoding="utf-8") != tekst:
                zle.append(nazwa)
        else:
            cel.write_text(tekst, encoding="utf-8", newline="\n")
    if zle:
        sys.exit("wzorce kalendarza niezgodne z makieta albo konwerterem: " + ", ".join(zle))
    print("kalendarz: %d wzorcow %s" % (len(PRZYPADKI), "zgodnych" if args.sprawdz else "zapisanych"))


if __name__ == "__main__":
    main()
