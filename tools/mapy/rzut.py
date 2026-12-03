"""Rzut mapy świata na pełny prostokąt 128x64 diod: długość liniowo (0 pośrodku), szerokość geograficzna nieliniowo
po wierszach (ta sama tabela co core/map_projection.cpp):
  * góra mapy to 84 N (wyżej tylko lód morski, poza mapą),
  * 84 N -> 56 S liniowo, 2,8125 stopnia na wiersz,
  * 56 S -> 66 S (Ocean Południowy) ściśnięte do 1,5 wiersza,
  * 66 S -> 90 S liniowo w pozostałych wierszach (Antarktyda wyżej, nad zegarem i miastami).
"""
import numpy as np

W, H = 128, 64
DEG_PER_ROW = 2.8125
# Węzły: położenie y (w wierszach, 0 = góra) i szerokość.
Y_WEZLY = [0.0, 140.0 / DEG_PER_ROW, 140.0 / DEG_PER_ROW + 1.5, float(H)]
LAT_WEZLY = [84.0, -56.0, -66.0, -90.0]


def do_przodu(lon, lat):
    """(długość, szerokość) w stopniach -> (x, y) w diodach jako liczby rzeczywiste (y < 0 powyżej 84 N)."""
    lon, lat = np.asarray(lon, float), np.asarray(lat, float)
    y = np.interp(-lat, [-l for l in LAT_WEZLY], Y_WEZLY)
    y = np.where(lat > 84.0, (84.0 - lat) / DEG_PER_ROW, y)
    return ((lon + 180) % 360) / 360 * W, y


def wstecz(x, y):
    """(x, y) w diodach (rzeczywiste) -> (długość, szerokość, czy_w_mapie); zawsze w mapie."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    return x / W * 360 - 180, np.interp(y, Y_WEZLY, LAT_WEZLY), np.ones(x.shape, bool)
