"""Zamrożona seria: ta sama wartość mimo kolejnych sesji rynku (decyzja właściciela 6.12.2026).

Źródło potrafi powtarzać ostatni kurs pod nowymi datami (albo stać, a my oglądamy wciąż tę samą liczbę). Taka wartość
nie jest "bieżąca": na tablicy dostaje regułę wartości starej (szara, a rentowność żółta, z datą ostatniej prawdziwej
zmiany), a Diagnostyka pokazuje ostrzeżenie (pole `kontrola_serii` w dane.json).

- Indeksy, kontrakty i rentowności 10Y: ta sama wartość przez ZAMROZENIE_SESJI kolejne sesje rynku (kalendarz giełdy,
  dni bez sesji się nie liczą). 10Y PL liczy fixingi BondSpot, czyli kolejne daty fixingu w historii pamięci automatu.
- Waluty i kryptowaluty: próg w GODZINACH od chwili, gdy automat pierwszy raz zobaczył tę wartość (`bez_zmiany` w stanie).
  Kryptowaluty handlują całą dobę, a kursy walut (NBP, EBC) to jeden fixing na dzień roboczy.
- Stopy banków centralnych są z tego sprawdzenia WYŁĄCZONE (stoją miesiącami z natury); nie ma tu o nich ani słowa.

Progi to decyzja właściciela (sesje) albo konserwatywna propozycja do potwierdzenia (godziny), uzasadnienie w
docs/03_dane.md, sekcja "Zamrożona seria".
"""
from datetime import datetime, timezone

from . import swiezosc

ZAMROZENIE_SESJI = 3  # indeksy i kontrakty (decyzja właściciela 6.12.2026)
ZAMROZENIE_SESJI_10Y = 4  # rentowności 10Y: 4 sesje, mniej fałszywych alarmów przy prawdziwym bezruchu (decyzja 6.12.2026)
# Propozycja do potwierdzenia (brak danych, które pozwoliłyby wyliczyć próg, więc konserwatywnie):
#  - waluta: najdłuższa zwykła przerwa między fixingami to czwartek przed Wielkanocą do wtorku po niej w kalendarzu
#    TARGET (EBC), 5 dni (120 h); 144 h (6 dni) daje zapas, więc żaden zwykły weekend ani święto nie wywoła ostrzeżenia;
#  - krypto z żywego źródła (CoinGecko): cena handlowana całą dobę nie stoi w miejscu 6 godzin (pipeline pobiera ją
#    co ok. 25 minut), 6 h to ok. 14 kolejnych pobrań z tą samą liczbą;
#  - krypto z zapasu FRED (seria dzienna, jedna liczba na dobę kalendarzową): 72 h, czyli 3 doby bez zmiany.
PROG_GODZIN = {"waluta": 144, "krypto_zywe": 6, "krypto_dzienne": 72}
PRZYCINANIE = 4  # miejsca po przecinku przy porównaniu wartości (pasek zapisuje 4, rentowności 3)


def polacz(historia, szereg):
    """Punkty (data, wartość) rosnąco: historia z pamięci automatu uzupełniona szeregiem ze źródła (szereg wygrywa)."""
    punkty = {d: v for d, v in historia or []}
    punkty.update({d: v for d, v in szereg})
    return sorted(punkty.items())


def bieg_koncowy(punkty):
    """(data początku, liczba punktów) najdłuższego końcowego odcinka z tą samą wartością co ostatni punkt."""
    if not punkty:
        return None, 0
    ostatnia = round(punkty[-1][1], PRZYCINANIE)
    i = len(punkty) - 1
    while i > 0 and round(punkty[i - 1][1], PRZYCINANIE) == ostatnia:
        i -= 1
    return punkty[i][0], len(punkty) - i


def zamrozona_wg_sesji(punkty, gielda, teraz, fixingi=False, prog=None):
    """Data początku zamrożenia (ostatniej prawdziwej zmiany) albo None. `fixingi`: liczymy punkty (kolejne fixingi),
    inaczej sesje giełdy `gielda` od początku odcinka do ostatniej daty (bez giełdy: dni robocze)."""
    od, ile = bieg_koncowy(punkty)
    if od is None or ile < 2:
        return None
    do = punkty[-1][0]
    if fixingi:
        sesji = ile
    elif gielda:
        sesji = sum(1 for d, _, _ in swiezosc.dni_sesji(gielda, teraz.date()) if od <= d <= do)
    else:
        sesji = sum(1 for k in range((do - od).days + 1) if (od.toordinal() + k) % 7 not in (6, 0))
    return od if sesji >= (prog or ZAMROZENIE_SESJI) else None


def bez_zmiany_od(stan, klucz, wartosc, teraz):
    """Chwila (UTC), od której automat widzi tę samą wartość pozycji `klucz`; zapisuje ją w stanie (`bez_zmiany`)."""
    rejestr = stan.dane.setdefault("bez_zmiany", {})
    w = round(wartosc, PRZYCINANIE)
    wpis = rejestr.get(klucz)
    if not wpis or wpis["w"] != w:
        wpis = rejestr[klucz] = {"w": w, "od": teraz.strftime("%Y-%m-%dT%H:%M:%SZ")}
    return datetime.strptime(wpis["od"], "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)


def zamrozona_wg_godzin(stan, klucz, wartosc, teraz, rodzaj):
    """Data (UTC) początku zamrożenia, gdy wartość stoi co najmniej PROG_GODZIN[rodzaj] godzin; inaczej None."""
    od = bez_zmiany_od(stan, klucz, wartosc, teraz)
    return od.date() if (teraz - od).total_seconds() >= PROG_GODZIN[rodzaj] * 3600 else None
