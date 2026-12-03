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


def miesiac_wstecz(d):
    """Ta sama data kalendarzowa miesiąc wcześniej. Ostatni dzień miesiąca daje ostatni dzień poprzedniego
    (średnia miesięczna z 31.10 porównuje się z końcem września); w krótszym miesiącu ostatni dzień."""
    rok, m = (d.year, d.month - 1) if d.month > 1 else (d.year - 1, 12)
    ostatni = (date(rok + (m == 12), m % 12 + 1, 1) - timedelta(days=1)).day
    koniec_miesiaca = (d + timedelta(days=1)).month != d.month
    return date(rok, m, ostatni if koniec_miesiaca else min(d.day, ostatni))


# Najstarszy dopuszczalny punkt odniesienia względem daty sprzed miesiąca: dane dzienne mogą mieć weekend i święta,
# miesięczne nie mogą przeskoczyć brakującego miesiąca (wtedy byłaby to zmiana dwumiesięczna).
ZALEGLOSC_ODNIESIENIA_DNI = {False: 10, True: 20}


def zmiana_miesieczna(szereg, miesieczne, schodkowa=False):
    """Zmiana 1M liczona od DATY OSTATNIEJ WARTOŚCI (nie od dzisiaj): wartość z daty sprzed miesiąca kalendarzowego
    (dane dzienne: ostatnia sesja nie późniejsza niż ta data). Opóźniona rentowność (np. średnia z października,
    oglądana w grudniu) daje więc zmianę październik minus wrzesień. Seria schodkowa (stopy: punkty tylko w dniach
    zmian) nie ma limitu starości punktu odniesienia. None, gdy brak punktu odniesienia."""
    d, v = szereg[-1]
    granica = miesiac_wstecz(d)
    stara = None
    for dd, vv in szereg:
        if dd > granica:
            break
        if schodkowa or (granica - dd).days <= ZALEGLOSC_ODNIESIENIA_DNI[bool(miesieczne)]:
            stara = vv
    if stara is None and not miesieczne:
        # Źródło sięga wstecz tylko na około miesiąc (okno danych): bierzemy najbliższą sesję tuż po granicy.
        for dd, vv in szereg[:-1]:
            if dd > granica:
                if (dd - granica).days <= 3:
                    stara = vv
                break
    return None if stara is None else v - stara


def zmiana_proc_od(szereg, granica, max_dni=10):
    """Zmiana procentowa ostatniej wartości względem ostatniego zamknięcia nie późniejszego niż `granica`.
    None, gdy brak takiego punktu albo jest starszy o więcej niż `max_dni` (dziura w danych)."""
    d, v = szereg[-1]
    stara = None
    for dd, vv in szereg[:-1]:
        if dd > granica:
            break
        if (granica - dd).days <= max_dni:
            stara = vv
    if stara is None or stara == 0:
        return None
    return (v / stara - 1) * 100
