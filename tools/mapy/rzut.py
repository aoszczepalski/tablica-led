"""Rzut mapy świata na pełny prostokąt 128x64 diod: liniowy (równokątny), długość 0 pośrodku, wiersze to szerokość
geograficzna (2,8125 stopnia na diodę). Ta sama matematyka co core/map_projection.cpp. Bez wag kolumn, zwężeń
i rozciągania (decyzja właściciela 3.12.2026: rzut jak dawniej).
"""
import numpy as np

W, H = 128, 64
DEG_PER_ROW = 180.0 / H


def do_przodu(lon, lat):
    """(długość, szerokość) w stopniach -> (x, y) w diodach jako liczby rzeczywiste."""
    lon, lat = np.asarray(lon, float), np.asarray(lat, float)
    return ((lon + 180) % 360) / 360 * W, (90 - lat) / DEG_PER_ROW


def wstecz(x, y):
    """(x, y) w diodach (rzeczywiste) -> (długość, szerokość, czy_w_mapie); zawsze w mapie."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    return x / W * 360 - 180, 90 - y * DEG_PER_ROW, np.ones(x.shape, bool)
