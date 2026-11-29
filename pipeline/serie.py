"""Szereg czasowy: lista par (data, wartość) rosnąco według dat."""
import csv
import io
from datetime import date, timedelta

from .siec import BladZrodla


def uporzadkuj(punkty):
    """Sortuje, usuwa powtórzone daty. Pusty szereg to błąd źródła."""
    wynik = sorted(dict(punkty).items())
    if not wynik:
        raise BladZrodla("pusty szereg")
    return wynik


def liczba(tekst):
    """Liczba z tekstu albo None (puste pola, kropki i napisy)."""
    try:
        v = float(str(tekst).strip().replace(",", "."))
    except ValueError:
        return None
    return v if v == v and abs(v) != float("inf") else None


def data_iso(tekst):
    try:
        return date.fromisoformat(str(tekst).strip()[:10])
    except ValueError:
        return None


def miesiac(tekst):
    """"2026-10" na ostatni dzień miesiąca (data, której dotyczy średnia miesięczna)."""
    rok, m = int(tekst[:4]), int(tekst[5:7])
    return date(rok + (m == 12), m % 12 + 1, 1) - timedelta(days=1)


def tabela_csv(tekst, wymagane, separator=","):
    """Wiersze CSV jako słowniki; sprawdza obecność kolumn (strona błędu HTML ich nie ma)."""
    czytnik = csv.DictReader(io.StringIO(tekst.replace("\r", "")), delimiter=separator)
    if not czytnik.fieldnames or any(k not in czytnik.fieldnames for k in wymagane):
        raise BladZrodla(f"brak kolumn {wymagane}")
    return list(czytnik)


def wartosc_przed(szereg, granica):
    """Ostatnia wartość z datą nie późniejszą niż granica albo None."""
    wynik = None
    for d, v in szereg:
        if d > granica:
            break
        wynik = v
    return wynik


def zmiana_miesieczna(szereg, miesieczne):
    """Zmiana w ostatnim miesiącu: dane dzienne względem sesji sprzed co najmniej 30 dni,
    miesięczne względem poprzedniego miesiąca. None, gdy brak punktu odniesienia."""
    d, v = szereg[-1]
    if miesieczne:
        stara = szereg[-2][1] if len(szereg) > 1 else None
    else:
        stara = wartosc_przed(szereg, d - timedelta(days=30))
    return None if stara is None else v - stara
