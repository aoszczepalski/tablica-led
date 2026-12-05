"""Jednorazowy generator mini-arkuszy XLS do testow (pipeline/testy/spolki/*.xls). Wymaga xlwt (NIE jest w
requirements: wyniki sa w repo). Uklad kolumn jest budowany wg OPISU archiwum GPW (docs/14_spolki_makiety.md), nie z
prawdziwego pliku; liczby sa zmyslone.

    pip install xlwt==1.3.0
    python pipeline/testy/spolki/zrob_xls.py
"""
from datetime import datetime
from pathlib import Path

import xlwt

KATALOG = Path(__file__).parent
NAGLOWEK = ["Nazwa", "Kod ISIN", "Waluta", "Kurs otwarcia", "Kurs maksymalny", "Kurs minimalny", "Kurs zamknięcia",
            "Zmiana kursu %", "Wolumen", "Obrót (w tys.)", "Wartość otwartych pozycji"]
WIERSZE = [  # nazwa, ISIN, otwarcie, max, min, zamkniecie, zmiana %, wolumen, obrot
    ("PKOBP", "PLPKO0000016", 63.0, 64.0, 62.5, 63.4, 0.4, 1200000, 76000),
    ("PKNORLEN", "PLPKN0000018", 88.9, 89.0, 87.5, 88.15, -0.8, 800000, 70500),
    ("ZABKA", "LU2910446546", 24.6, 24.6, 24.6, 24.6, 0.0, 0, 0),
]


def arkusz(nazwa, dzien):
    ksiazka = xlwt.Workbook()
    ark = ksiazka.add_sheet("Arkusz1")
    ark.write(0, 0, "Archiwum notowan GPW - akcje (dane przykladowe do testow)")
    ark.write(1, 0, "Data sesji")
    ark.write(1, 1, dzien.strftime("%d-%m-%Y"))
    for j, n in enumerate(NAGLOWEK):
        ark.write(3, j, n)
    for i, (nz, isin, o, mx, mn, z, zm, w, ob) in enumerate(WIERSZE, start=4):
        for j, v in enumerate([nz, isin, "PLN", o, mx, mn, z, zm, w, ob, 0]):
            ark.write(i, j, v)
    ksiazka.save(str(KATALOG / nazwa))


if __name__ == "__main__":
    arkusz("archiwum_2026-12-04.xls", datetime(2026, 12, 4))
