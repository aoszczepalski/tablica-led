"""Rzut mapy świata na 128x64 diod: ta sama matematyka co core/map_projection.cpp.

Wiersze to szerokość geograficzna liniowo (2,8125 stopnia na diodę). Kolumna zależy od długości i
szerokości:  u = 0.5 + 0.5 * g(t) * k(lat),   t = (lon - lon0) / 180 w [-1, 1),
  k(lat) = 1 - c * (1 - cos(lat))      (przy biegunach mapa się zwęża, c = 0 daje pełny prostokąt),
  g(t)   = t                           (liniowo)  albo
  g(t)   = 0.5 * (t + sin(pi t / 2))   (rozciągnięty środek: Atlantyk szerszy, brzegi mapy, czyli Pacyfik
                                        z Alaską i Czukotką, ściśnięte dwa razy).
Diody poza mapą (przy biegunach, gdy c > 0) to "pustka".
"""
import numpy as np

W, H = 128, 64
DEG_PER_ROW = 180.0 / H

# nazwa: (c, rozciągnięcie środka, długość środka mapy)
WARIANTY = {
    "A": (0.35, False, 0.0),
    "B": (0.35, True, -10.0),
    "C": (0.0, True, -10.0),
}


def _g(t, stretch):
    return 0.5 * (t + np.sin(np.pi * t / 2)) if stretch else t


def _g_inv(g, stretch):
    if not stretch:
        return g
    lo, hi = np.full_like(g, -1.0), np.full_like(g, 1.0)
    for _ in range(40):
        mid = (lo + hi) / 2
        low = _g(mid, True) < g
        lo = np.where(low, mid, lo)
        hi = np.where(low, hi, mid)
    return (lo + hi) / 2


def _k(lat, c):
    return 1 - c * (1 - np.cos(np.radians(lat)))


def do_przodu(lon, lat, wariant):
    """(długość, szerokość) w stopniach -> (x, y) w diodach jako liczby rzeczywiste."""
    c, stretch, lon0 = WARIANTY[wariant]
    lon, lat = np.asarray(lon, float), np.asarray(lat, float)
    t = ((lon - lon0 + 540) % 360 - 180) / 180
    u = 0.5 + 0.5 * _g(t, stretch) * _k(lat, c)
    return u * W, (90 - lat) / DEG_PER_ROW


def wstecz(x, y, wariant):
    """(x, y) w diodach (rzeczywiste) -> (długość, szerokość, czy_w_mapie)."""
    c, stretch, lon0 = WARIANTY[wariant]
    x, y = np.asarray(x, float), np.asarray(y, float)
    lat = 90 - y * DEG_PER_ROW
    g = (x / W - 0.5) * 2 / _k(lat, c)
    ok = np.abs(g) < 1
    t = _g_inv(np.clip(g, -1, 1), stretch)
    lon = (lon0 + 180 * t + 540) % 360 - 180
    return lon, lat, ok
