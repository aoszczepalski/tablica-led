# Generowanie map świata

Gotowe mapy są w `assets/mapy/`. Te skrypty są potrzebne tylko do poprawek kolorów albo reguł.

Źródła:
- tekstury NASA Blue Marble z repozytorium three.js: `examples/textures/planets/earth_atmos_2048.jpg` (kolory) i `earth_lights_2048.png` (światła miast),
- maska lądu: `pip install global-land-mask`.

Kroki:

```
python feat.py earth_atmos_2048.jpg ./atmos        # cechy (średni kolor lądu) dla każdej diody 128x64
python biomes.py ./atmos earth_lights_2048.png ./maps   # 12 map day_MM.png + night.png (1024x512, 8x)
```

Zasady w `biomes.py`:
- typ krajobrazu z jasności/odcienia zdjęcia + szerokości geograficznej (pustynia, czerwona ziemia, step, sawanna, preria, las tropikalny, las liściasty, tajga, tundra, lód),
- ocean: gradient od tropików do biegunów, płycizny przy brzegu jaśniejsze,
- lód morski: miesięczna granica szerokości dla Arktyki (z poprawką na Atlantyk/Barentsa) i Antarktyki,
- śnieg na lądzie: granica zależna od miesiąca i "kontynentalności" (udział oceanu w promieniu 6 diod), poprawka na Golfsztrom dla Europy, elipsy gór (Tybet, Góry Skaliste, Alpy, południowe Andy),
- noc: ciemny ląd + światła miast (90. percentyl jasności z tekstury świateł).

Wersje 128x64 w `assets/mapy/128x64/` to te same obrazy zmniejszone 8x (każdy blok 8x8 ma jeden kolor, więc konwersja jest bezstratna).

## Mapy od 3.12.2026 (`mapa_v2.py`, `rzut.py`)

Dane (pobrane za zgodą właściciela 3.12.2026, nie w repo): tekstury NASA z three.js, lodowce Natural Earth 1:10m
(`ne_10m_glaciated_areas`, domena publiczna), maska lądu `global-land-mask`. Zależności: `requirements-dev.txt`.

```
python tools/mapy/mapa_v2.py KATALOG_Z_DANYMI           # assets/mapy/128x64/*.png
python tools/zasoby/mapy.py                             # core/assets/maps_gen.* (mapy)
```

Rzut (dlugosc liniowo, szerokosc nieliniowo po wierszach: gora 84 N, Ocean Poludniowy scisniety) jest w `rzut.py` i `core/map_projection.cpp`, te same wezly.
Zasady: 24x24 probki na diode, wyspy (udzial lądu > 0,4 albo > 0,18 przy mniej niz dwoch ladowych sasiadach),
grupy wysp >= 800 km2 dostaja diode, Gibraltar to woda, całoroczny śnieg tylko na lodowcach (>= 15% probek albo
diody reczne `RECZNE_LODOWCE`), lod morski ciemniejszy od sniegu na ladzie. Zegar i miasta maja stale miejsce
(`core/screens/map_screen.cpp`), test `mapa_zegar_nie_zaslania_ziemi_ognistej`.

Ocean (4.12.2026): jednolita głęboka woda plus płycizny z batymetrii ETOPO 2022 (plik `batymetria/etopo2022_15s_krok24.nc` w katalogu danych: NOAA NCEI przez ERDDAP coastwatch.pfeg.noaa.gov, zbiór ETOPO_2022_v1_15s, co 24. punkt, 26 MB, pobrane 4.12.2026 za zgodą właściciela; nie w repo). Obrazek przed i po: `python tools/mapy/porownanie_morza.py KATALOG_Z_DAWNYMI_MAPAMI`.

## Noc od 4.12.2026 (`noc.py`, `klasy.py`)

Mapa nocna nie jest już osobnym obrazem (`kNightMap`, `night.png` zostaje tylko dla makiet w `tools/podglad`). Rdzeń liczy noc z mapy dziennej
danego miesiąca (ocean, lód, śnieg, ląd rozpoznaje `klasy.py`) i z poziomów świateł miast:

```
python tools/mapy/noc.py BlackMarble_2016_3km_gray.jpg   # assets/mapy/128x64/swiatla.png (poziomy 0-3)
python tools/zasoby/mapy.py                              # core/assets/maps_gen.*
```

Źródło świateł (pobrane za zgodą właściciela 4.12.2026, nie w repo): `BlackMarble_2016_3km_gray.jpg`, 13500x6750, 3,06 MB,
https://assets.science.nasa.gov/content/dam/science/esd/eo/images/imagerecords/144000/144897/BlackMarble_2016_3km_gray.jpg (Visible Earth 144897).
