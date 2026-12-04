"""Klasy kolorów map dziennych (ocean, lód morski, śnieg i lodowce, ląd, pustka poza mapą).

Mapa nocna jest liczona w rdzeniu z mapy dziennej danego miesiąca (core/screens/map_screen.cpp), więc rdzeń
musi wiedzieć, co jest czym. Rozpoznanie po odcieniu i nasyceniu, bez listy kolorów, żeby zmiana palety oceanu
(np. głębokość morza) niczego nie psuła, dopóki ocean jest nasyconym błękitem.
"""
import colorsys

OCEAN, LAND, SNOW, ICE, VOID = 0, 1, 2, 3, 4


def klasa(r, g, b):
    h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
    if v < 0.06:
        return VOID
    if 0.54 <= h <= 0.70 and s >= 0.55:
        return OCEAN
    if 0.54 <= h <= 0.70 and 0.30 <= s < 0.55 and v < 0.8:
        return ICE
    return SNOW if s < 0.14 and v > 0.7 else LAND
