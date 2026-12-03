"""Rzut mapy świata na pełny prostokąt 128x64 diod: ta sama matematyka co core/map_projection.cpp.

Wiersze to szerokość geograficzna liniowo (2,8125 stopnia na diodę). Kolumna zależy od długości i wiersza:
każdy wiersz ma tabelę 361 węzłów (co 1 stopień długości, od -180) z położeniem x w diodach razy 256;
między węzłami liniowo. Tabelę liczy `zbuduj(K)` (zapisana do assets/mapy/128x64/kolumny.json, stąd bierze ją
tools/zasoby/mapy.py i rdzeń):
  * poniżej 40 stopni N rzut jak dawniej: długość liniowo (wszystkie wagi równe 1),
  * waga kolumny w wierszu = 1 + K * w(lat) * min(1, d / 6 stopni), w(lat) = smoothstep(40, 62) dla szerokości N,
    d = odległość wzdłuż wiersza (w stopniach długości, przez szew daty) od najbliższego lądu; lądem jest też ląd
    w wierszach +-1,2 stopnia,
  * wagi wygładzone pionowo (gauss, sigma 1 wiersz), położenie kolumny = suma wag znormalizowana do 128.
Nadwyżka miejsca idzie w ocean (Atlantyk Pn., Morze Beringa, Arktyka), lądy na północy są węższe.
"""
import json
from pathlib import Path

import numpy as np

W, H = 128, 64
DEG_PER_ROW = 180.0 / H
NODES = 361
KORZEN = Path(__file__).resolve().parents[2]
PLIK = KORZEN / "assets" / "mapy" / "128x64" / "kolumny.json"
_tabela = None


def _smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def zbuduj(K):
    """Tabela (H, NODES) uint16: x * 256 dla długości -180 + i."""
    from global_land_mask import globe
    from scipy import ndimage

    n_lon, n_lat = 3600, 1800
    lons = -180 + (np.arange(n_lon) + 0.5) * 0.1
    lats = 90 - (np.arange(n_lat) + 0.5) * 0.1
    lon, lat = np.meshgrid(lons, lats)
    land = globe.is_land(np.clip(lat, -89.95, 89.95), lon)
    wagi = np.ones((H, n_lon))
    for r in range(H):
        lat_r = 90 - (r + 0.5) * DEG_PER_ROW
        s = float(_smoothstep(40, 62, lat_r)) if lat_r > 0 else 0.0
        if s == 0.0:
            continue
        pasmo = np.abs(lats - lat_r) <= 1.2
        wiersz = land[pasmo].any(axis=0)
        if wiersz.any():
            trzy = np.tile(wiersz, 3)
            d = ndimage.distance_transform_edt(~trzy)[n_lon:2 * n_lon] * 0.1
        else:
            d = np.full(n_lon, 1e9)
        wagi[r] = 1 + K * s * np.minimum(1.0, d / 6.0)
    wagi = ndimage.gaussian_filter1d(wagi, 1.0, axis=0, mode="nearest")
    suma = np.concatenate([np.zeros((H, 1)), np.cumsum(wagi, axis=1)], axis=1)
    suma = suma / suma[:, -1:] * W
    tab = np.rint(suma[:, ::10] * 256).astype(np.uint16)  # węzły co 1 stopień: 0..3600 co 10
    assert tab.shape == (H, NODES) and (np.diff(tab.astype(int), axis=1) > 0).all()
    return tab


def zapisz(tab, K):
    PLIK.write_text(json.dumps({"K": K, "kolumny": tab.tolist()}) + "\n", encoding="utf-8")


def ustaw(tab):
    global _tabela
    _tabela = np.asarray(tab, dtype=np.int64)


def wczytaj():
    ustaw(json.loads(PLIK.read_text(encoding="utf-8"))["kolumny"])


def do_przodu(lon, lat):
    """(długość, szerokość) w stopniach -> (x, y) w diodach jako liczby rzeczywiste."""
    lon, lat = np.asarray(lon, float), np.asarray(lat, float)
    y = (90 - lat) / DEG_PER_ROW
    row = np.clip(np.floor(y).astype(int), 0, H - 1)
    t = (lon + 180) % 360
    i = np.clip(np.floor(t).astype(int), 0, NODES - 2)
    f = t - i
    x = (_tabela[row, i] * (1 - f) + _tabela[row, i + 1] * f) / 256
    return x, y


def wstecz(x, y):
    """(x, y) w diodach (rzeczywiste) -> (długość, szerokość, czy_w_mapie); zawsze w mapie."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    lat = 90 - y * DEG_PER_ROW
    row = np.clip(np.floor(y).astype(int), 0, H - 1)
    lon = np.zeros_like(x)
    for r in range(H):
        m = row == r
        if m.any():
            lon[m] = np.interp(x[m] * 256, _tabela[r].astype(float), np.arange(NODES)) - 180
    lon = (lon + 540) % 360 - 180
    return lon, lat, np.ones(x.shape, bool)
