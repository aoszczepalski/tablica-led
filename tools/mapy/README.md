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
