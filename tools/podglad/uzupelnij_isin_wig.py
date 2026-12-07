"""Uzupelnia ISIN spolek WIG w prywatnym heat_sklad.json z oficjalnego archiwum notowan GPW (jedno zapytanie).

    python tools/podglad/uzupelnij_isin_wig.py KATALOG_PRYWATNY DATA_SESJI [--nazwy NAZWY.json] [--sprawdz]

KATALOG_PRYWATNY: katalog stanu z heat_sklad.json (nie publiczne repo). DATA_SESJI: RRRR-MM-DD sesji, z ktorej sa kursy odniesienia
(kurs_ref skladu) i ktora ma plik w archiwum. Archiwum GPW podaje skrot nazwy spolki (np. INGBSK) i ISIN, ale nie ticker Yahoo, wiec
dopasowanie robi kurs: pozycja bez ISIN dostaje kandydatow, ktorych kurs zamkniecia rozni sie od kurs_ref o najwyzej 0,5%.
Pozycja z jednym kandydatem czeka na potwierdzenie nazwa (NAZWY.json: {"ALIAS": "NAZWA_Z_ARCHIWUM"}), bo kurs bywa zbiezny przypadkiem;
ISIN trafia do skladu tylko z zgodnym kursem i nazwa podana w NAZWY.json. Tego, czego nie da sie ustalic, nie zgadujemy: pozycja
zostaje bez ISIN (kursy z Yahoo .WA jako zapas). `--sprawdz`: tylko tabela kandydatow, bez zapisu.
Nazwy i ISIN spolek sa publiczne, ale lista pozycji WIG to prywatny sklad, wiec plik NAZWY.json tez trzymamy poza repo.
"""
import json
import sys
from datetime import date
from pathlib import Path

KORZEN = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(KORZEN))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from pipeline import heatmapy  # noqa: E402
from pipeline.siec import Siec  # noqa: E402
from pipeline.spolki_zrodla import pobierz_archiwum  # noqa: E402
from zbuduj_sklad_heat import zapisz_sklad  # noqa: E402

TOLERANCJA = 0.005


def kandydaci(poz, wiersze):
    return [w for w in wiersze if poz[3] > 0 and abs(w["zamkniecie"] / poz[3] - 1) <= TOLERANCJA]


def dopasuj(sklad, wiersze, nazwy):
    """(zmienione: [(alias, nazwa, isin)], nierozstrzygniete: [(alias, [nazwy kandydatow])])."""
    po_nazwie = {w["nazwa"]: w for w in wiersze}
    zmienione, otwarte = [], []
    for poz in sklad["wig"]["poz"]:
        if len(poz) > 4 and poz[4]:
            continue
        kand = kandydaci(poz, wiersze)
        nazwa = nazwy.get(poz[0])
        w = po_nazwie.get(nazwa) if nazwa else None
        if w is not None and w in kand and w["isin"]:
            poz[4:] = [w["isin"]]
            zmienione.append((poz[0], nazwa, w["isin"]))
        else:
            otwarte.append((poz[0], [k["nazwa"] for k in kand]))
    return zmienione, otwarte


def main():
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("katalog")
    ap.add_argument("data")
    ap.add_argument("--nazwy")
    ap.add_argument("--sprawdz", action="store_true")
    a = ap.parse_args()
    sklad_plik = Path(a.katalog) / heatmapy.NAZWA_SKLADU
    sklad = json.loads(sklad_plik.read_text(encoding="utf-8"))
    nazwy = json.loads(Path(a.nazwy).read_text(encoding="utf-8")) if a.nazwy else {}
    arch = pobierz_archiwum(Siec(), date.fromisoformat(a.data))
    zmienione, otwarte = dopasuj(sklad, arch["wiersze"], nazwy)
    for alias, nazwa, isin in zmienione:
        print("ISIN", alias, nazwa, isin)
    for alias, nazwy_k in otwarte:
        print("bez ISIN", alias, nazwy_k)
    if not a.sprawdz and zmienione:
        zapisz_sklad(sklad, sklad_plik)
    z_isin = sum(1 for p in sklad["wig"]["poz"][:sklad["wig"]["limit"]] if len(p) > 4 and p[4])
    print(f"WIG: {z_isin} z {sklad['wig']['limit']} pozycji ma ISIN, {len(otwarte)} bez")


if __name__ == "__main__":
    main()
