"""Heat mapy: układ treemap (squarify) i skala kolorów zmian. Liczy automat (Python), tablica tylko rysuje.

Obszar mapy to prostokąt na ekranie (domyślnie x 0-110, y 14-63, czyli 111x50 diod). Każda pozycja dostaje prostokąt
całkowitoprzyjęty tak, żeby sąsiednie krawędzie się pokrywały; między kafelkami rysuje się 1 diodę czerni (w rdzeniu).
"""
from __future__ import annotations

import math

# Pole mapy na ekranie 128x64: x od 0, y od 14, szerokość 111, wysokość 50 (kolumna 111-123 wolna, skala x 124-127).
MAPA_X, MAPA_Y, MAPA_W, MAPA_H = 0, 14, 111, 50

# Skala kolorów zmiany dziennej w % (niebieski wzrost, czerwony spadek). Kotwice: (|zmiana|, kolor). Dokładne 0.0 ma własny kolor,
# żeby brak zmiany nie wyglądał na szarość tła. Wartości dobrane do 6 bitów na kanał (rozróżnialne na panelu).
KOLOR_ZERO = (0x3C, 0x30, 0x48)
KOTWICE_WZROST = [(0.0, (0x34, 0x46, 0x5E)), (0.3, (0x34, 0x46, 0x5E)), (1.5, (0x5A, 0xA0, 0xF0)),
                  (4.0, (0x20, 0x60, 0xD8)), (10.0, (0x10, 0x28, 0x7A))]
KOTWICE_SPADEK = [(0.0, (0x76, 0x3E, 0x3E)), (0.3, (0x76, 0x3E, 0x3E)), (1.5, (0xE0, 0x78, 0x78)),
                  (4.0, (0xE0, 0x20, 0x20)), (10.0, (0x6A, 0x0C, 0x0C))]


def kolor_zmiany(zmiana: float) -> tuple[int, int, int]:
    """Kolor kafelka dla zmiany w procentach (symetrycznie do +-10%, powyżej bez dalszych zmian)."""
    if zmiana == 0:
        return KOLOR_ZERO
    kotwice = KOTWICE_WZROST if zmiana > 0 else KOTWICE_SPADEK
    v = min(abs(zmiana), kotwice[-1][0])
    for (v0, c0), (v1, c1) in zip(kotwice, kotwice[1:]):
        if v <= v1:
            t = 0.0 if v1 == v0 else (v - v0) / (v1 - v0)
            return tuple(round(a + (b - a) * t) for a, b in zip(c0, c1))
    return kotwice[-1][1]


def jasnosc(kolor: tuple[int, int, int]) -> float:
    r, g, b = kolor
    return (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255


def tekst_ciemny(kolor: tuple[int, int, int]) -> bool:
    """Czy na tym kolorze etykieta ma być czarna (pastele), a nie biała."""
    return jasnosc(kolor) > 0.45


def _najgorszy(rzad: list[float], bok: float) -> float:
    suma = sum(rzad)
    return max(max(bok * bok * r / (suma * suma), suma * suma / (bok * bok * r)) for r in rzad)


def squarify(pola: list[float], x: float, y: float, w: float, h: float) -> list[tuple[float, float, float, float]]:
    """Klasyczny squarified treemap (Bruls i in.). pola: malejąco, suma = w*h. Zwraca prostokąty w tej samej kolejności."""
    wynik: list[tuple[float, float, float, float]] = []
    reszta = list(pola)
    while reszta:
        bok = min(w, h)
        rzad = [reszta[0]]
        i = 1
        while i < len(reszta) and _najgorszy(rzad + [reszta[i]], bok) <= _najgorszy(rzad, bok):
            rzad.append(reszta[i])
            i += 1
        reszta = reszta[len(rzad):]
        suma = sum(rzad)
        if w >= h:  # rząd jako kolumna po lewej
            szer = suma / h
            yy = y
            for r in rzad:
                wys = r / szer
                wynik.append((x, yy, szer, wys))
                yy += wys
            x += szer
            w -= szer
        else:  # rząd jako wiersz u góry
            wys = suma / w
            xx = x
            for r in rzad:
                szer = r / wys
                wynik.append((xx, y, szer, wys))
                xx += szer
            y += wys
            h -= wys
    return wynik


# Kafelki układamy w przestrzeni węższej o ten współczynnik, więc na ekranie są szersze niż wysokie (napis jest szerszy niż wysoki).
ROZCIAGNIECIE = 2.2
# Najmniejsza widoczna szerokość (bez czarnej linii), przy której F3 mieści choć jednoliterowy skrót z marginesem (heat_screen.cpp).
ETYKIETA_MIN_W = 4


def uloz(pozycje: list[dict], max_pozycji: int = 200, rozciagniecie: float = ROZCIAGNIECIE) -> list[dict]:
    """pozycje: [{'nazwa', 'kap', 'zmiana'}...]. Zwraca kafelki {'nazwa','zmiana','x','y','w','h'} w diodach ekranu.

    Bierze największe max_pozycji i takie, których kafelek ma co najmniej 2 diody pola po odjęciu czarnej linii.
    Krawędzie zaokrąglone wspólnie, więc kafelki nie nachodzą na siebie i nie zostawiają szczelin.
    """
    lista = sorted((p for p in pozycje if p.get('kap') and p['kap'] > 0), key=lambda p: -p['kap'])[:max_pozycji]
    pole_ekranu = MAPA_W * MAPA_H
    while True:
        suma = sum(p['kap'] for p in lista)
        pola = [p['kap'] / suma * pole_ekranu for p in lista]
        if len(lista) <= 1 or pola[-1] >= 4.0:  # 2x2 diody razem z linią to jeszcze 1 dioda koloru
            break
        lista = lista[:-1]
    k = rozciagniecie
    prost = [(x * k + MAPA_X, y, w * k, h) for x, y, w, h in squarify(
        [p / k for p in pola], 0.0, float(MAPA_Y), MAPA_W / k, float(MAPA_H))]
    wynik = []
    for p, (x, y, w, h) in zip(lista, prost):
        x0, y0 = round(x), round(y)
        x1, y1 = round(x + w), round(y + h)
        wynik.append({'nazwa': p['nazwa'], 'zmiana': p['zmiana'], 'x': x0, 'y': y0, 'w': max(1, x1 - x0), 'h': max(1, y1 - y0)})
    return wynik


def plansza_z_ukladu(nazwa: str, dominacja: str, uklad: list[dict], kursy_utc: str | None = None,
                     szara_od_utc: str | None = None, zolta_od_utc: str | None = None,
                     bez_napisu_maly: bool = False, bez_napisow: bool = False) -> dict:
    """Plansza do heatmapy.json (docs/13_heat_mapy.md) z gotowego układu: kafelki [x, y, w, h, zmiana_w_dziesiatych_procenta, "ALIAS"].

    uklad: [{'nazwa', 'zmiana', 'x', 'y', 'w', 'h'}...] (uloz albo układ zamrożony z pamięci automatu). Kolory i podpisy liczy
    tablica, tu tylko prostokąty. bez_napisu_maly: kafelek, na którym rdzeń i tak nie narysuje napisu (widoczne mniej niż 7 wierszy
    albo węższy niż ETYKIETA_MIN_W, `drawLabel` w core/screens/heat_screen.cpp), dostaje pusty alias: plik mniejszy o ok. 6 B na kafelek.
    bez_napisow: plansza bez podpisów (STOXX 600): wszystkie skróty puste, rdzeń nie rysuje wtedy żadnej etykiety.
    """
    plansza: dict = {'nazwa': nazwa}
    if dominacja:
        plansza['dom'] = dominacja
    if kursy_utc:
        plansza['kursy_utc'] = kursy_utc
    if szara_od_utc:
        plansza['szara_od_utc'] = szara_od_utc
    if zolta_od_utc:
        plansza['zolta_od_utc'] = zolta_od_utc
    plansza['k'] = [[t['x'], t['y'], t['w'], t['h'], round(t['zmiana'] * 10),
                     '' if bez_napisow or (bez_napisu_maly and (t['h'] - 1 < 7 or t['w'] - 1 < ETYKIETA_MIN_W)) else t['nazwa']]
                    for t in uklad]
    return plansza


def plansza_do_pliku(nazwa: str, dominacja: str, pozycje: list[dict], kursy_utc: str | None = None,
                     szara_od_utc: str | None = None, max_pozycji: int = 200, bez_napisu_maly: bool = False,
                     zolta_od_utc: str | None = None) -> dict:
    """Jak plansza_z_ukladu, ale układ liczony od zera z pozycji [{'nazwa' (skrót), 'kap', 'zmiana'}...]."""
    return plansza_z_ukladu(nazwa, dominacja, uloz(pozycje, max_pozycji=max_pozycji), kursy_utc, szara_od_utc, zolta_od_utc,
                            bez_napisu_maly)
