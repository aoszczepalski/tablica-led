"""Jednorazowy generator mini-arkuszy XLS do testow (pipeline/testy/spolki/*.xls). Wymaga xlwt (NIE jest w
requirements: wyniki sa w repo). Uklad kolumn jak w prawdziwym pliku archiwum GPW (sprawdzony 5.12.2026 na pliku z
4.12.2026: naglowek w pierwszym wierszu, kolumna Data z tekstem RRRR-MM-DD w kazdym wierszu, bez tytulu nad tabela);
nazwy, ISIN-y i liczby sa zmyslone.

    pip install xlwt==1.3.0
    python pipeline/testy/spolki/zrob_xls.py
"""
from datetime import datetime
from pathlib import Path

import xlwt

KATALOG = Path(__file__).parent
NAGLOWEK = ["Data", "Nazwa", "ISIN", "Waluta", "Kurs otwarcia", "Kurs max", "Kurs min", "Kurs zamknięcia", "Zmiana",
            "Wolumen", "Liczba Transakcji", "Obrót", "Liczba otwartych pozycji", "Wartość otwartych pozycji",
            "Cena nominalna"]
WIERSZE = [  # nazwa, ISIN, otwarcie, max, min, zamkniecie, zmiana %, wolumen, liczba transakcji, obrot
    ("PKOBP", "PLPKO0000016", 63.0, 64.0, 62.5, 63.4, 0.4, 1200000, 5000, 76000),
    ("PKNORLEN", "PLPKN0000018", 88.9, 89.0, 87.5, 88.15, -0.8, 800000, 4000, 70500),
    ("ZABKA", "LU2910446546", 24.6, 24.6, 24.6, 24.6, 0.0, 0, 0, 0),
]


def arkusz(nazwa, dzien):
    ksiazka = xlwt.Workbook()
    ark = ksiazka.add_sheet("Worksheet")
    for j, n in enumerate(NAGLOWEK):
        ark.write(0, j, n)
    for i, (nz, isin, o, mx, mn, z, zm, w, lt, ob) in enumerate(WIERSZE, start=1):
        for j, v in enumerate([dzien.strftime("%Y-%m-%d"), nz, isin, "PLN", o, mx, mn, z, zm, w, lt, ob, 0.0, 0.0, 0.0]):
            ark.write(i, j, v)
    ksiazka.save(str(KATALOG / nazwa))


if __name__ == "__main__":
    arkusz("archiwum_2026-12-04.xls", datetime(2026, 12, 4))
