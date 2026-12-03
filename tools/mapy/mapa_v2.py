"""Mapy świata 128x64 (wersja z 3.12.2026): wyspy, lodowce, Arktyka zimą, rzut z tabeli rzut.py.

    python tools/mapy/mapa_v2.py DANE_DIR WARIANT [WARIANT ...]

DANE_DIR to katalog z pobranymi danymi:
    tekstury/earth_atmos_2048.jpg, tekstury/earth_lights_2048.png   (NASA Blue Marble z repozytorium three.js)
    ne/rozpakowane/ne_10m_glaciated_areas.shp                       (Natural Earth, domena publiczna)
Maska lądu: pip install global-land-mask. Wyniki: assets/mapy/<wariant>/128x64/day_MM.png, night.png, ramka.json.

Zasady (decyzje właściciela 3.12.2026):
  * każda dioda to 24x24 próbki z rzutu odwrotnego; ląd, gdy udział lądu > 0,4 albo (> 0,18 i mniej niż dwóch
    sąsiadów lądowych z czterech), co zachowuje wyspy i półwyspy,
  * grupa wysp (maska lądu 0,1 stopnia, rozszerzona o 4 pola) o powierzchni >= 800 km2, która nie ma żadnej diody
    lądu, dostaje jedną,
  * cieśnina Gibraltarska zawsze jest wodą (dioda wody między Europą a Afryką),
  * śnieg całoroczny tylko na lodowcach: >= 15% próbek w lodowcu Natural Earth albo diody ręczne,
  * Arktyka zimą: śnieg na lądzie jaśniejszy od lodu morskiego.
"""
import colorsys
import json
import sys
from pathlib import Path

import numpy as np
import shapefile
from global_land_mask import globe
from PIL import Image, ImageDraw
from scipy import ndimage

sys.path.insert(0, str(Path(__file__).resolve().parent))
import rzut  # noqa: E402

KORZEN = Path(__file__).resolve().parents[2]
W, H, SUB = rzut.W, rzut.H, 24

C = dict(
    desert=(255, 194, 61), red=(222, 102, 40), ochre=(214, 160, 58),
    savanna=(168, 196, 58), prairie=(120, 190, 64), tundra=(138, 150, 104),
    rain=(16, 160, 64), temperate=(60, 176, 74), taiga=(31, 122, 90),
    glacier=(244, 249, 255), snow=(236, 243, 252), snowforest=(196, 218, 210),
    seaice=(128, 168, 212),  # ciemniejszy i bardziej niebieski niż śnieg na lądzie: Arktyka zimą czytelna
    ocean_t=(11, 61, 145), ocean_m=(10, 47, 112), ocean_p=(12, 36, 72), shelf=(22, 84, 168),
    void=(6, 6, 10))

# Lodowce, które musza byc bialym przez caly rok, mimo ze maja mniej niz 15% diody (szerokosc, dlugosc).
RECZNE_LODOWCE = [
    ("Svalbard", 78.5, 17.0), ("Svalbard wsch.", 79.5, 23.0), ("Ziemia Franciszka Jozefa", 80.7, 54.0),
    ("Ziemia Polnocna", 79.5, 98.0), ("Nowa Ziemia pn.", 75.5, 60.0), ("Ellesmere", 80.0, -80.0),
    ("Ellesmere pd.", 78.0, -78.0), ("Devon", 75.3, -87.0), ("Axel Heiberg", 79.5, -90.0),
    ("Baffin wsch.", 68.0, -66.0), ("Baffin wsch. pn.", 70.0, -70.0), ("Vatnajokull", 64.4, -16.8),
    ("Patagonia pn.", -47.0, -73.5), ("Patagonia pd.", -50.0, -73.3), ("Cordillera Darwin", -54.7, -69.0),
    ("St Elias", 60.3, -140.0), ("Karakorum", 36.0, 76.0), ("Kerguelen", -49.4, 69.0),
]
GIBRALTAR = (35.97, -5.6)


def wczytaj_lodowce(sciezka, szer=4096, wys=2048):
    """Maska lodowców Natural Earth w siatce równokątnej (0,088 stopnia na punkt)."""
    obraz = Image.new("L", (szer, wys), 0)
    rysik = ImageDraw.Draw(obraz)
    plik = shapefile.Reader(str(sciezka))
    for ksztalt in plik.shapes():
        punkty = ksztalt.points
        czesci = list(ksztalt.parts) + [len(punkty)]
        for a, b in zip(czesci[:-1], czesci[1:]):
            wielokat = [((lo + 180) / 360 * szer, (90 - la) / 180 * wys) for lo, la in punkty[a:b]]
            if len(wielokat) >= 3:
                rysik.polygon(wielokat, fill=255)
    return np.asarray(obraz) > 0


def probki(wariant):
    """Siatka próbek (SUB x SUB na diodę): długość, szerokość, czy w mapie; kształt (H*SUB, W*SUB)."""
    xs = (np.arange(W * SUB) + 0.5) / SUB
    ys = (np.arange(H * SUB) + 0.5) / SUB
    x, y = np.meshgrid(xs, ys)
    return rzut.wstecz(x, y, wariant)


def na_diody(a):
    """Średnia z bloków SUB x SUB."""
    return a.reshape(H, SUB, W, SUB).mean(axis=(1, 3))


def probka_tekstury(tex, lon, lat):
    th, tw = tex.shape[:2]
    i = np.clip(((lon + 180) / 360 * tw).astype(int), 0, tw - 1)
    j = np.clip(((90 - lat) / 180 * th).astype(int), 0, th - 1)
    return tex[j, i]


def grupy_wysp(wariant):
    """Grupy wysp z maski 0,1 stopnia: lista (powierzchnia km2, ślad diod, średni kolor, id)."""
    n_lon, n_lat = 3600, 1800
    lons = -180 + (np.arange(n_lon) + 0.5) * 0.1
    lats = 90 - (np.arange(n_lat) + 0.5) * 0.1
    lon, lat = np.meshgrid(lons, lats)
    land = globe.is_land(np.clip(lat, -89.95, 89.95), lon)
    szer = np.cos(np.radians(lat)) * 111.19 ** 2 * 0.01
    zlaczone = ndimage.binary_dilation(land, structure=np.ones((3, 3)), iterations=4)
    # Szew daty: łączymy lewy i prawy brzeg (Czukotka, Fidżi).
    etykiety, ile = ndimage.label(zlaczone)
    for j in range(n_lat):
        a, b = etykiety[j, 0], etykiety[j, -1]
        if a and b and a != b:
            etykiety[etykiety == b] = a
    etykiety = np.where(land, etykiety, 0)
    x, y = rzut.do_przodu(lon, lat, wariant)
    return land, etykiety, szer, x, y, lon, lat


def main():
    dane = Path(sys.argv[1])
    warianty = sys.argv[2:] or list(rzut.WARIANTY)
    atmos = np.asarray(Image.open(dane / "tekstury" / "earth_atmos_2048.jpg").convert("RGB")).astype(float)
    swiatla = np.asarray(Image.open(dane / "tekstury" / "earth_lights_2048.png").convert("L")).astype(float)
    lodowce = wczytaj_lodowce(dane / "ne" / "rozpakowane" / "ne_10m_glaciated_areas.shp")
    for wariant in warianty:
        generuj(wariant, atmos, swiatla, lodowce)


def generuj(wariant, atmos, swiatla, lodowce):
    lon, lat, ok = probki(wariant)
    w_mapie = na_diody(ok.astype(float))
    pustka = w_mapie < 0.5
    ladowe = globe.is_land(np.clip(lat, -89.95, 89.95), lon) & ok
    udzial = na_diody(ladowe.astype(float)) / np.maximum(w_mapie, 1e-9)
    kolor = probka_tekstury(atmos, lon, lat)
    kolor_ladu = np.stack([na_diody(kolor[..., c] * ladowe) / np.maximum(na_diody(ladowe.astype(float)), 1e-9)
                           for c in range(3)], axis=-1)
    lod_probki = probka_tekstury(lodowce.astype(float), lon, lat) > 0.5
    udzial_lodowca = na_diody((lod_probki & ladowe).astype(float)) / np.maximum(w_mapie, 1e-9)
    swiatlo = probka_tekstury(swiatla, lon, lat)
    swiatlo_diody = np.percentile(swiatlo.reshape(H, SUB, W, SUB).transpose(0, 2, 1, 3).reshape(H, W, -1), 90, axis=2)

    # Reguła brzegu: ląd przy udziale > 0,4 albo > 0,18 przy co najwyżej jednym sąsiedzie lądowym z czterech.
    silny = (udzial > 0.4) & ~pustka
    sasiedzi = np.zeros((H, W), int)
    for dj, di in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        przes = np.zeros((H, W), bool)
        jj = slice(max(0, dj), H + min(0, dj)), slice(max(0, di), W + min(0, di))
        src = slice(max(0, -dj), H + min(0, -dj)), slice(max(0, -di), W + min(0, -di))
        przes[src] = silny[jj]
        sasiedzi += przes
    ladu = silny | ((udzial > 0.18) & (sasiedzi < 2) & ~pustka)
    z_progu = int(ladu.sum())

    # Grupy wysp >= 800 km2 bez żadnej diody lądu dostają jedną.
    ziemia, etyk, szer, gx, gy, glon, glat = grupy_wysp(wariant)
    dioda = (np.clip(gy.astype(int), 0, H - 1), np.clip(gx.astype(int), 0, W - 1))
    n = int(etyk.max()) + 1
    powierzchnia = np.bincount(etyk[ziemia], weights=szer[ziemia], minlength=n)
    zajeta = np.bincount(etyk[ziemia], weights=ladu[dioda][ziemia].astype(float), minlength=n)
    sx = np.bincount(etyk[ziemia], weights=gx[ziemia], minlength=n)
    sy = np.bincount(etyk[ziemia], weights=gy[ziemia], minlength=n)
    ile = np.bincount(etyk[ziemia], minlength=n)
    wymuszone = []
    for g in range(1, n):
        if powierzchnia[g] < 800 or zajeta[g] > 0:
            continue
        x = int(np.clip(sx[g] / ile[g], 0, W - 1))
        y = int(np.clip(sy[g] / ile[g], 0, H - 1))
        if pustka[y, x] or ladu[y, x]:
            continue
        maska = (etyk == g)
        rgb = probka_tekstury(atmos, glon[maska], glat[maska]).mean(axis=0)
        kolor_ladu[y, x] = rgb
        ladu[y, x] = True
        wymuszone.append((x, y, powierzchnia[g]))
    # Cieśnina Gibraltarska: woda.
    gx_, gy_ = rzut.do_przodu(GIBRALTAR[1], GIBRALTAR[0], wariant)
    ladu[int(gy_), int(gx_)] = False
    # Lodowce.
    lodowiec = (udzial_lodowca >= 0.15) & ladu
    reczne = []
    for nazwa, la, lo in RECZNE_LODOWCE:
        x, y = rzut.do_przodu(lo, la, wariant)
        x, y = int(x), int(y)
        if pustka[y, x]:
            continue
        if not ladu[y, x]:
            ladu[y, x] = True
            kolor_ladu[y, x] = (200, 210, 220)
        lodowiec[y, x] = True
        reczne.append(nazwa)
    print(f"[{wariant}] lad z progu: {z_progu}, wymuszone wyspy: {len(wymuszone)} grup, "
          f"lodowce: {int(lodowiec.sum())} diod (w tym ręczne: {len(reczne)}), lad razem: {int(ladu.sum())}")

    dlon, dlat, _ = rzut.wstecz(*np.meshgrid(np.arange(W) + 0.5, np.arange(H) + 0.5), wariant)
    biom = np.full((H, W), "ocean", dtype=object)
    biom[pustka] = "void"
    for j in range(H):
        for i in range(W):
            if not ladu[j, i]:
                continue
            if lodowiec[j, i]:
                biom[j, i] = "glacier"
                continue
            r, g, b = kolor_ladu[j, i]
            h, sat, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
            h *= 360
            A = abs(dlat[j, i])
            if v > 0.66 and not (v > 0.82 and sat < 0.10 and A > 55):
                biom[j, i] = "desert"
            elif v > 0.82 and sat < 0.10:
                biom[j, i] = "tundra"
            elif v > 0.44:
                biom[j, i] = "red" if h < 25 else "ochre"
            elif A > 60 and v > 0.25:
                biom[j, i] = "tundra"
            elif v > 0.275:
                biom[j, i] = "savanna" if A < 30 else "prairie"
            else:
                biom[j, i] = "rain" if A < 24 else ("temperate" if A < 50 else "taiga")

    wyjscie = KORZEN / "assets" / "mapy" / wariant / "128x64"
    wyjscie.mkdir(parents=True, exist_ok=True)
    # Udział oceanu w sąsiedztwie (kontynentalność) liczony w diodach.
    R = 6
    oceanu = np.zeros((H, W))
    ocean_mask = (~ladu) & ~pustka
    for j in range(H):
        for i in range(W):
            jj = slice(max(0, j - R), min(H, j + R + 1))
            ii = slice(max(0, i - R), min(W, i + R + 1))
            oceanu[j, i] = ocean_mask[jj, ii].mean()
    NH_ICE = [70, 68, 67, 69, 72, 75, 78, 80, 81, 78, 74, 71]
    SH_ICE = [-68, -70, -69, -66, -64, -62, -60, -59, -58, -59, -62, -65]
    OFF = [0, 0, 3, 10, 18, 30, 40, 40, 28, 14, 5, 1]

    def elipsa(la, lo, cla, clo, rla, rlo):
        return ((la - cla) / rla) ** 2 + ((lo - clo) / rlo) ** 2 <= 1

    def gory(m, la, lo):
        mo = m + 1
        return ((elipsa(la, lo, 33, 88, 5, 13) and mo in (11, 12, 1, 2, 3, 4))
                or (elipsa(la, lo, 46, -114, 8, 6) and mo in (10, 11, 12, 1, 2, 3, 4, 5))
                or (elipsa(la, lo, 46.5, 10, 1.6, 5) and mo in (12, 1, 2, 3))
                or (elipsa(la, lo, -44, -71, 10, 3) and mo in (5, 6, 7, 8, 9, 10)))

    def kolor_oceanu(j, i):
        A = abs(dlat[j, i])
        for dj, di in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            jj, ii = j + dj, i + di
            if 0 <= jj < H and 0 <= ii < W and ladu[jj, ii]:
                return C["shelf"]
        t = min(1, max(0, (A - 10) / 60))
        a, b = np.array(C["ocean_t"]), np.array(C["ocean_p"])
        return tuple(int(x) for x in a * (1 - t) + b * t)

    for m in range(12):
        obraz = np.zeros((H, W, 3), np.uint8)
        for j in range(H):
            for i in range(W):
                la, lo = dlat[j, i], dlon[j, i]
                b = biom[j, i]
                if b == "void":
                    obraz[j, i] = C["void"]
                elif b == "ocean":
                    lod_n = NH_ICE[m] + (8 if -25 <= lo <= 55 else 0)
                    obraz[j, i] = C["seaice"] if (la >= lod_n or la <= SH_ICE[m]) else kolor_oceanu(j, i)
                elif b == "glacier":
                    obraz[j, i] = C["glacier"]
                else:
                    linia = 40 + 18 * oceanu[j, i] + (8 if -15 <= lo <= 45 else 0) + OFF[m]
                    sniezy = (la >= linia and linia < 78) or gory(m, la, lo)
                    obraz[j, i] = (C["snowforest"] if b in ("taiga", "temperate") else C["snow"]) if sniezy else C[b]
        Image.fromarray(obraz).save(wyjscie / f"day_{m + 1:02d}.png")
    noc = np.zeros((H, W, 3), np.uint8)
    for j in range(H):
        for i in range(W):
            if pustka[j, i]:
                noc[j, i] = C["void"]
            elif not ladu[j, i]:
                noc[j, i] = (4, 8, 22)
            else:
                k = np.clip((swiatlo_diody[j, i] - 70) / 120, 0, 1)
                noc[j, i] = tuple(int(a * (1 - k) + c * k) for a, c in zip((26, 30, 46), (255, 206, 96)))
    Image.fromarray(noc).save(wyjscie / "night.png")

    ramka = wybierz_ramke(ladu, pustka, wymuszone)
    (wyjscie.parent / "ramka.json").write_text(json.dumps(ramka, indent=1) + "\n")
    print(f"[{wariant}] ramka zegara: {ramka}")


def wybierz_ramke(ladu, pustka, wymuszone):
    """Dwa bloki zegara: górny 38x14 (godzina, data, sekundy) i dolny 37x13 (dwa miasta). Każdy blok szuka
    miejsca bez lądu osobno (dolny nie może zachodzić na górny); Antarktyda (szerokość poniżej -62) może być pod ramką. Najpierw minimalizujemy diody lądu "dużego"
    (z progu udziału albo lodowiec), potem maleńkich wysp z reguły 800 km2, na końcu odległość od starego
    miejsca (0, 29) i (0, 43). Zwraca położenia lewych górnych rogów."""
    male = np.zeros((H, W), bool)
    for x, y, _ in wymuszone:
        male[y, x] = True
    duze = ladu & ~male
    duze[54:, :] = False  # Antarktyda (szerokość poniżej -62) nie liczy się jako zasłonięty ląd

    def najlepszy(szer, wys, stary, zajete=None):
        wynik = None
        for y in range(0, H - wys + 1):
            for x in range(0, W - szer + 1):
                if zajete is not None:
                    gx, gy, gw, gh = zajete
                    if x < gx + gw and gx < x + szer and y < gy + gh and gy < y + wys:
                        continue
                d = int(duze[y:y + wys, x:x + szer].sum())
                m = int(male[y:y + wys, x:x + szer].sum())
                klucz = (d, m, abs(x - stary[0]) + abs(y - stary[1]))
                if wynik is None or klucz < wynik[0]:
                    wynik = (klucz, x, y)
        return wynik

    g = najlepszy(38, 14, (0, 29))
    d = najlepszy(37, 13, (g[1], g[2] + 14), (g[1], g[2], 38, 14))  # jak najbliżej górnego bloku
    return {"gora": {"x": g[1], "y": g[2]}, "dol": {"x": d[1], "y": d[2]},
            "duzy_lad_pod_ramka": g[0][0] + d[0][0], "male_wyspy_pod_ramka": g[0][1] + d[0][1]}


if __name__ == "__main__":
    main()
