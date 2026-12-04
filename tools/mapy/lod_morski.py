"""Lód morski z NSIDC Sea Ice Index: mediana miesięczna zasięgu (krawędź 15 % koncentracji), oba bieguny.

Dane (pobrane za zgodą właściciela 4.12.2026, nie w repo): noaadata.apps.nsidc.org/NOAA/G02135/{north,south}/monthly/
shapefiles/shp_median/median_extent_{N,S}_MM_1981-2010_polyline_v4.0.zip, rozpakowane do KATALOG/nsidc/x_{N,S}_MM/.
(Wersji 1991-2020 w tym katalogu nie ma, jest tylko 1981-2010.) Linie są w rzucie biegunowym stereograficznym NSIDC
(elipsoida Hughes 1980, równoleżnik 70, południk -45 na północy i 0 na południu).
"""
from pathlib import Path

import numpy as np
import shapefile
from PIL import Image, ImageChops, ImageDraw

A = 6378273.0
F = 1 / 298.279411123064
E = np.sqrt(2 * F - F * F)
BOK_KM = 10.0
ZAKRES = 5.0e6  # metry od bieguna w każdą stronę


def _t(phi):
    s = np.sin(phi)
    return np.tan(np.pi / 4 - phi / 2) / ((1 - E * s) / (1 + E * s)) ** (E / 2)


def _m(phi):
    return np.cos(phi) / np.sqrt(1 - E * E * np.sin(phi) ** 2)


def do_rzutu(lon, lat, polnoc):
    """(długość, szerokość) w stopniach -> (x, y) w metrach w rzucie NSIDC."""
    lon, lat = np.asarray(lon, float), np.asarray(lat, float)
    phi = np.radians(lat if polnoc else -lat)
    phi_c = np.radians(70.0)
    rho = A * _m(phi_c) * _t(phi) / _t(phi_c)
    lam = np.radians(lon - (-45.0 if polnoc else 0.0))
    return rho * np.sin(lam), (-rho * np.cos(lam) if polnoc else rho * np.cos(lam))


def z_rzutu(x, y, polnoc):
    """Odwrotność do_rzutu (wzory Snydera 21-34 i 3-5): metry -> (długość, szerokość) w stopniach."""
    rho = np.hypot(x, y)
    phi_c = np.radians(70.0)
    t = rho * _t(phi_c) / (A * _m(phi_c))
    chi = np.pi / 2 - 2 * np.arctan(t)
    e2, e4, e6, e8 = E ** 2, E ** 4, E ** 6, E ** 8
    phi = (chi + (e2 / 2 + 5 * e4 / 24 + e6 / 12 + 13 * e8 / 360) * np.sin(2 * chi)
           + (7 * e4 / 48 + 29 * e6 / 240 + 811 * e8 / 11520) * np.sin(4 * chi)
           + (7 * e6 / 120 + 81 * e8 / 1120) * np.sin(6 * chi) + 4279 * e8 / 161280 * np.sin(8 * chi))
    lam = np.arctan2(x, -y) if polnoc else np.arctan2(x, y)
    lon = (np.degrees(lam) + (-45.0 if polnoc else 0.0) + 540) % 360 - 180
    lat = np.degrees(phi) * (1 if polnoc else -1)
    return lon, lat


BINY = 720  # kierunki od bieguna, co 0,5 stopnia


def _krawedz(katalog, polnoc, miesiac):
    """Dla każdego kierunku od bieguna: odległość (m) najdalszego punktu linii mediany zasięgu. Lód to wszystko bliżej
    bieguna niż ta odległość (na północy i południu linia okrąża biegun); kierunek bez linii to brak lodu."""
    litera = "N" if polnoc else "S"
    plik = katalog / f"x_{litera}_{miesiac:02d}" / f"median_extent_{litera}_{miesiac:02d}_1981-2010_polyline_v4.0.shp"
    daleko = np.zeros(BINY)
    for ksztalt in shapefile.Reader(str(plik)).shapes():
        punkty = np.array(ksztalt.points)
        czesci = list(ksztalt.parts) + [len(punkty)]
        for a, b in zip(czesci[:-1], czesci[1:]):
            odcinek = punkty[a:b]
            for p, q in zip(odcinek[:-1], odcinek[1:]):
                kroki = max(2, int(np.hypot(*(q - p)) / 4000))
                t = np.linspace(0, 1, kroki)[:, None]
                xy = p * (1 - t) + q * t
                az = (np.degrees(np.arctan2(xy[:, 0], xy[:, 1])) + 360) % 360
                rho = np.hypot(xy[:, 0], xy[:, 1])
                idx = np.minimum((az / 360 * BINY).astype(int), BINY - 1)
                np.maximum.at(daleko, idx, rho)
    return daleko


def maski(katalog, lon, lat):
    """lon, lat: tablice (H, W) środków diod. Zwraca (12, H, W) bool: lód morski w danym miesiącu (generator
    używa go tylko na diodach oceanu)."""
    katalog = Path(katalog)
    wynik = np.zeros((12,) + lon.shape, bool)
    for polnoc in (True, False):
        pole = lat >= 0 if polnoc else lat < 0
        x, y = do_rzutu(lon, lat, polnoc)
        az = (np.degrees(np.arctan2(x, y)) + 360) % 360
        idx = np.minimum((az / 360 * BINY).astype(int), BINY - 1)
        rho = np.hypot(x, y)
        for m in range(12):
            wynik[m] |= pole & (rho <= _krawedz(katalog, polnoc, m + 1)[idx])
    return wynik
