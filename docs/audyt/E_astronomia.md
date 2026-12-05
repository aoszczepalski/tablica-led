# Audyt E: astronomia i zegary rdzenia kontra źródła zewnętrzne

Pomiar z 5.12.2026 (odczyty zewnętrzne około 12:15 do 12:25 UTC). Kodu rdzenia nie zmieniono. Wszystkie liczby poniżej pochodzą z uruchomienia `tools/audyt/e_astronomia.py` (tabele w drugiej części wygenerował skrypt, bez ręcznego przepisywania).

## Wynik w skrócie

| wielkość | najgorsza różnica w pomiarze | próg widoczności | werdykt |
|---|---|---|---|
| wschód i zachód Słońca (model rdzenia, 30 zdarzeń) | 0,06 min | 1 min | mieści się |
| wschód i zachód Słońca, jak widać na ekranie (siatka 2 min) | do +2 min z konstrukcji (z analizy kodu, nie z pomiaru) | 1 min | do 2 min po faktycznym czasie, nie mieści się w najgorszym razie |
| wschód i zachód Księżyca (model rdzenia, 30 zdarzeń) | 3,36 min (16 z 30 powyżej 1 min, 5 powyżej 2 min, 1 powyżej 3 min) | 1 min | nie mieści się |
| wschód i zachód Księżyca, jak widać na ekranie (siatka 6 min) | dodatkowo do +6 min z konstrukcji (z analizy kodu) | 1 min | nie mieści się |
| faza Księżyca, iluminacja na ekranie nieba (365 dni 2027) | 0,18 punktu procentowego | 1 punkt (napis jest liczbą całkowitą) | mieści się |
| iluminacja według wzoru mapy (tylko jasność śniegu) | 9,26 punktu procentowego | brak progu, nie wyświetla liczby | do oceny przez właściciela |
| planety na niebie F5 (Wenus, Mars, Jowisz, Saturn) | 0,08 st. | 0,9 st. (1 dioda w pionie przy horyzoncie, 2,2 st. w poziomie) | mieści się |
| Słońce i Księżyc na niebie F5 | Słońce 0,004 st., Księżyc 0,21 st. | 0,9 st. | mieści się |
| planety na ekranie Układ (8 planet) | 0,025 diody | 1 dioda | mieści się |
| Słońce na mapie (wzór z `map_screen.cpp`) | długość 4,11 st. (1,46 diody), szerokość 0,97 st. (0,34 diody) | 1 dioda = 2,8125 st. | nie mieści się w długości |
| ISS, SGP4 rdzenia kontra niezależna propagacja (biblioteka `sgp4`) | 0,0011 km | 1 dioda = 2,8125 st. | mieści się |
| ISS, rdzeń kontra publiczne API wheretheiss.at | 0,006 km | 1 dioda | mieści się |
| Voyager 1, model rdzenia kontra Horizons (odległość geometryczna) | od 0,23 do 1,60 mln km (0,0009 do 0,006 proc.) | patrz uwaga niżej | mieści się w rzędzie miliardów km, nie w pokazanych cyfrach |
| Voyager 1, fix z `dane.json` kontra Horizons (delta) | 8 298 km | jak wyżej | mieści się |
| zmiany czasu 18 miast plus Warszawa, 2027 | 0 min w 14 przejściach, 12 stref stałych zgodnych | 1 min | mieści się |

Progi: wschód 1 min i pozycja 1 dioda to progi z zadania. Dioda na niebie F5 w poziomie to 280 st. na 127 diod, czyli 2,2 st. W pionie skala jest nieliniowa (`xmasSkyY`): licząc ze wzoru, przy wysokości 5,7 st. dioda to około 0,9 st., przy 54 st. około 2,7 st. Przyjąłem najostrzejszą wartość 0,9 st. Na mapie dioda to 2,8125 st. (`core/map_projection.h`).

## Metoda

1. Rdzeń uruchomiony natywnie. Mały program `tools/audyt/e_astronomia_pomiar.cpp` linkuje bez zmian `core/astro.cpp`, `civil_time.cpp`, `sgp4.cpp`, `world_time.cpp`, `sky_view.cpp` (kompilator z pakietu `ziglang`, flagi z `tools/testy.py`: `-std=c++17 -O1 -ffp-contract=off -fno-exceptions -fno-rtti`) i wypisuje wyniki funkcji rdzenia. Symulatora WebAssembly nie uruchamiałem (zgodność WASM z natywnym kodem to osobny temat audytu, R1).
2. Funkcje ekranowe (`sky_screen.cpp`) są wewnętrzne, więc wschód i zachód szukam tym samym sposobem i tymi samymi progami co ekran: Słońce `sunAltitude` przy -0,833 st., Księżyc `moonAltitude` przy +0,13 st. (wysokość geocentryczna). Różnica: ekran szuka na siatce (Słońce co 2 min, Księżyc co 6 min), ja szukam przejścia co 1 min i dopracowuję bisekcją do 1 ms, więc mierzę błąd samego modelu bez kwantyzacji siatki. Iluminację liczę wzorami z `moonState` (ekran nieba) i `moonLight` (mapa).
3. Referencja Słońca i Księżyca: JPL Horizons API (`https://ssd.jpl.nasa.gov/api/horizons.api`, publiczne, bez klucza), obserwator Warszawa 52,23 N, 21,01 E, 0,1 km, tabela co 1 min, elewacja pozorna bez refrakcji (AIRLESS). Wschód i zachód to przejście środka tarczy przez -(0,5667 st. refrakcji + promień tarczy z kolumny Ang-diam), z interpolacją liniową między minutami. To definicja standardowa (górny brzeg tarczy na horyzoncie przy refrakcji 34 minuty łuku), nie funkcja RTS Horizons; błąd interpolacji rzędu 0,01 min.
4. Planety: Horizons, kierunek geocentryczny astrometryczny J2000 (12:00 UTC) dla RA i Dec, oraz azymut i wysokość topocentryczna (20:00 UTC) dla nieba F5; położenie heliocentryczne w ekliptyce (VECTORS, środki ciał 199 do 899, Ziemia 399) dla ekranu Układ. Rdzeń używa elementów Keplera z barycentrów, więc w błędzie siedzi też różnica barycentrum i ciało (Jowisz, Saturn) oraz Ziemia kontra środek masy układu Ziemia i Księżyc.
5. ISS: TLE pobrane publicznym GET z CelesTrak (`celestrak.org/NORAD/elements/gp.php?CATNR=25544&FORMAT=tle`, odpowiedź 200 bez obchodzenia czegokolwiek) oraz TLE z `dane.json` na GitHub Pages. Niezależna propagacja: pakiet `sgp4` 2.27 (Python, WGS72), przeliczenie TEME na szerokość i długość własnym kodem Pythona (GMST wg IAU 1982, elipsoida WGS84). To ten sam wzór GMST co w rdzeniu, więc niezależność dotyczy samego SGP4. Niezależny test całościowy: publiczne API `https://api.wheretheiss.at/v1/satellites/25544` (jedno zapytanie, bez klucza).
6. Voyager: Horizons, obiekt -31, środek Ziemi (500@399): wektor (kolumna RG, odległość geometryczna w chwili t) oraz tabela obserwatora (kolumna delta, odległość z uwzględnieniem czasu światła, tak jak liczy `pipeline/zrodla/niebo.py`). Strony NASA Voyager Mission Status (`voyager.jpl.nasa.gov/mission/status/`) nie udało się odczytać: serwer odpowiedział 403, więc jej nie użyłem i nie obchodziłem blokady.
7. Strefy: `zoneinfo` z pakietem `tzdata` 2026f. Skan co 30 min od 5.12.2026 do końca 2027, dopracowanie bisekcją (IANA do 1 s, rdzeń do 1 ms), dla 18 miast z `core/world_time.cpp` i dla Warszawy (`warsawOffsetMinutes`). Przypisanie IANA: HON Pacific/Honolulu, LA America/Los_Angeles, NY America/New_York, RIO America/Sao_Paulo, LON Europe/London, DUB Asia/Dubai, MALE Indian/Maldives, BANG Asia/Bangkok, HONG Asia/Hong_Kong, SEUL Asia/Seoul, TOK Asia/Tokyo, MELB Australia/Melbourne, KAP Africa/Johannesburg, M.AL (Marsa Alam) Africa/Cairo, AUCK Pacific/Auckland, B.AIR America/Argentina/Buenos_Aires, MOSK Europe/Moscow, DELH Asia/Kolkata.
8. Daty: 21.12.2026 (przesilenie zimowe), 20.03.2027 (równonoc), 21.06.2027 (przesilenie letnie), jak w zadaniu: skrajne długości dnia i różne fazy Księżyca. Do statystyki wschodów dodałem 12 dat, 15. dzień każdego miesiąca 2027, żeby trzy daty nie były jedynym dowodem. Iluminację i Słońce na mapie sprawdziłem w 365 dniach 2027 o 12:00 UTC.
9. Odczyty referencji z dnia 5.12.2026. Odpowiedzi Horizons zapisane w `build/e_cache` (katalog ignorowany przez git).

Powtórzenie: `CXX_PYTHON=<python z ziglang> python tools/audyt/e_astronomia.py` (potrzebne pakiety `requests`, `sgp4`, `tzdata`). Zapisuje `build/e_wyniki.json` i `build/e_tabele.md`.

## Czego nie da się zmierzyć zewnętrznie albo nie zmierzyłem

- USNO i timeanddate: nie czytałem automatycznie (regulaminy i zabezpieczenia antybotowe), nie użyłem.
- Strona NASA Voyager Mission Status: 403, nie odczytana. Nie wiem więc, czy NASA podaje odległość geometryczną, czy z czasem światła. Obie wartości z Horizons podaję obok siebie.
- ISS w datach 2027: TLE wygasa po kilku dniach, więc nie ma zewnętrznej prawdy dla pozycji ISS w marcu czy czerwcu 2027. Zmierzyłem zgodność implementacji (rdzeń kontra niezależna propagacja) i zgodność z API w chwili odczytu (5.12.2026). Dryf rzeczywistej orbity względem wieku TLE nie jest tu zmierzony.
- Siatka wyszukiwania na ekranie (2 min Słońce, 6 min Księżyc) oraz zaokrąglenie do pełnej minuty w `clockText`: oceniłem z kodu, nie przez renderowanie ekranu z `now` w wielu chwilach.
- Wygląd na panelach i czas klatek: poza zakresem (sprzęt).
- Reguły stref liczone w rdzeniu są stałe. Gdy któryś kraj zmieni przepisy (częste w IANA), rdzeń tego nie zobaczy, a baza `tzdata` z chwili pomiaru (2026f) to wiedza z 5.12.2026.
- Pozycje planet porównane dla 4 planet na niebie i 8 w układzie; Merkurego, Urana i Neptuna na niebie F5 rdzeń nie rysuje.

# Tabele z pomiaru (wygenerowane)

### Slonce, wschod i zachod (3 daty)

| data (UTC) | zdarzenie | rdzen UTC | referencja UTC | roznica min | rdzen Warszawa | referencja Warszawa |
|---|---|---|---|---|---|---|
| 2026-12-21 | wschod | 06:42:52 | 06:42:53 | -0.01 | 07:42:52 | 07:42:53 |
| 2026-12-21 | zachod | 14:25:04 | 14:25:05 | -0.01 | 15:25:04 | 15:25:05 |
| 2027-03-20 | wschod | 04:39:29 | 04:39:29 | -0.00 | 05:39:29 | 05:39:29 |
| 2027-03-20 | zachod | 16:48:33 | 16:48:33 | -0.00 | 17:48:33 | 17:48:33 |
| 2027-06-21 | wschod | 02:14:20 | 02:14:23 | -0.04 | 04:14:20 | 04:14:23 |
| 2027-06-21 | zachod | 19:01:05 | 19:01:02 | +0.04 | 21:01:05 | 21:01:02 |

### Ksiezyc, wschod i zachod (3 daty)

| data (UTC) | zdarzenie | rdzen UTC | referencja UTC | roznica min | rdzen Warszawa | referencja Warszawa |
|---|---|---|---|---|---|---|
| 2026-12-21 | zachod | 03:41:59 | 03:41:05 | +0.91 | 04:41:59 | 04:41:05 |
| 2026-12-21 | wschod | 11:38:20 | 11:38:26 | -0.09 | 12:38:20 | 12:38:26 |
| 2027-03-20 | zachod | 03:47:35 | 03:46:46 | +0.82 | 04:47:35 | 04:46:46 |
| 2027-03-20 | wschod | 14:29:06 | 14:28:33 | +0.55 | 15:29:06 | 15:28:33 |
| 2027-06-21 | zachod | 04:04:13 | 04:06:12 | -1.98 | 06:04:13 | 06:06:12 |
| 2027-06-21 | wschod | 20:50:56 | 20:50:02 | +0.89 | 22:50:56 | 22:50:02 |

### Podsumowanie 15 dat (3 glowne + 15 dzien kazdego miesiaca 2027)

| cialo | zdarzen sparowanych | max abs min | srednia abs min | ponad 1 min | ponad 2 min | ponad 3 min | bez pary |
|---|---|---|---|---|---|---|---|
| Slonce | 30 | 0.06 | 0.02 | 0 | 0 | 0 | 0 |
| Ksiezyc | 30 | 3.36 | 1.21 | 16 | 5 | 1 | 0 |

### Faza Ksiezyca (iluminacja, 12:00 UTC)

| data | referencja Horizons % | rdzen ekran nieba % | roznica pp | rdzen mapa % | roznica pp | wiek (ulamek miesiaca) |
|---|---|---|---|---|---|---|
| 2026-12-21 | 90.51 | 90.29 | -0.21 | 91.91 | +1.40 | 0.4082 |
| 2027-03-20 | 95.27 | 95.07 | -0.20 | 94.12 | -1.15 | 0.4220 |
| 2027-06-21 | 94.57 | 94.51 | -0.06 | 95.07 | +0.49 | 0.5713 |

Caly 2027, 365 dni o 12:00 UTC: wzor ekranu nieba max 0.18 pp (srednio 0.05), wzor mapy max 9.26 pp (srednio 2.51).

### Polozenie planet, Slonca i Ksiezyca (kierunek, stopnie)

| data | cialo | geocentrycznie (12:00 UTC) odleglosc katowa st. | niebo F5 (20:00 UTC) odleglosc katowa st. |
|---|---|---|---|
| 2026-12-21 | WENUS | 0.0013 | 0.0036 |
| 2026-12-21 | MARS | 0.0034 | 0.0023 |
| 2026-12-21 | JOWISZ | 0.0361 | 0.0318 |
| 2026-12-21 | SATURN | 0.0770 | 0.0755 |
| 2026-12-21 | SLONCE | 0.0047 | 0.0035 |
| 2026-12-21 | KSIEZYC | 0.0686 | 0.0640 |
| 2027-03-20 | WENUS | 0.0035 | 0.0080 |
| 2027-03-20 | MARS | 0.0029 | 0.0046 |
| 2027-03-20 | JOWISZ | 0.0360 | 0.0305 |
| 2027-03-20 | SATURN | 0.0684 | 0.0730 |
| 2027-03-20 | SLONCE | 0.0033 | 0.0009 |
| 2027-03-20 | KSIEZYC | 0.1954 | 0.2129 |
| 2027-06-21 | WENUS | 0.0045 | 0.0094 |
| 2027-06-21 | MARS | 0.0044 | 0.0054 |
| 2027-06-21 | JOWISZ | 0.0320 | 0.0345 |
| 2027-06-21 | SATURN | 0.0706 | 0.0719 |
| 2027-06-21 | SLONCE | 0.0029 | 0.0012 |
| 2027-06-21 | KSIEZYC | 0.1536 | 0.1566 |

### Polozenie planet na ekranie Uklad (heliocentrycznie, 12:00 UTC)

| data | planeta | blad polozenia AU | blad dlugosci st. | blad na ekranie w diodach |
|---|---|---|---|---|
| 2026-12-21 | MERKURY | 0.00003 | -0.0036 | 0.0006 |
| 2026-12-21 | WENUS | 0.00002 | +0.0012 | 0.0002 |
| 2026-12-21 | ZIEMIA | 0.00003 | -0.0018 | 0.0006 |
| 2026-12-21 | MARS | 0.00009 | -0.0023 | 0.0013 |
| 2026-12-21 | JOWISZ | 0.00325 | +0.0264 | 0.0089 |
| 2026-12-21 | SATURN | 0.01211 | +0.0737 | 0.0247 |
| 2026-12-21 | URAN | 0.00505 | -0.0003 | 0.0077 |
| 2026-12-21 | NEPTUN | 0.00447 | -0.0086 | 0.0039 |
| 2027-03-20 | MERKURY | 0.00003 | -0.0038 | 0.0007 |
| 2027-03-20 | WENUS | 0.00006 | +0.0037 | 0.0009 |
| 2027-03-20 | ZIEMIA | 0.00005 | -0.0020 | 0.0006 |
| 2027-03-20 | MARS | 0.00005 | -0.0002 | 0.0008 |
| 2027-03-20 | JOWISZ | 0.00346 | +0.0313 | 0.0095 |
| 2027-03-20 | SATURN | 0.01210 | +0.0734 | 0.0246 |
| 2027-03-20 | URAN | 0.00459 | -0.0010 | 0.0066 |
| 2027-03-20 | NEPTUN | 0.00420 | -0.0080 | 0.0038 |
| 2027-06-21 | MERKURY | 0.00003 | -0.0035 | 0.0006 |
| 2027-06-21 | WENUS | 0.00008 | -0.0064 | 0.0013 |
| 2027-06-21 | ZIEMIA | 0.00003 | +0.0010 | 0.0004 |
| 2027-06-21 | MARS | 0.00017 | +0.0051 | 0.0022 |
| 2027-06-21 | JOWISZ | 0.00369 | +0.0357 | 0.0102 |
| 2027-06-21 | SATURN | 0.01211 | +0.0731 | 0.0246 |
| 2027-06-21 | URAN | 0.00412 | -0.0015 | 0.0056 |
| 2027-06-21 | NEPTUN | 0.00392 | -0.0074 | 0.0038 |

### Slonce na mapie (wzor z map_screen.cpp, caly 2027, 12:00 UTC)

Blad dlugosci: max 4.11 st. (dzien roku 307), srednio 1.80 st.; blad szerokosci max 0.97 st. (dzien 287). Jedna dioda to 2.8125 st. Slonce z astro.cpp (uzywane przez ekran nieba i jasnosc): dlugosc max 0.0069 st., szerokosc max 0.0035 st.

### ISS (SGP4), rdzen kontra biblioteka sgp4 w Pythonie (ta sama TLE)

| TLE | odstep od odczytu min | rdzen szer., dl. | sgp4 (Python) szer., dl. | roznica km | roznica diod |
|---|---|---|---|---|---|
| celestrak | -90 | -16.4029, -78.0719 | -16.4029, -78.0719 | 0.0004 | 0.000001 |
| celestrak | -45 | 20.3685, 86.8973 | 20.3686, 86.8973 | 0.0004 | 0.000001 |
| celestrak | +0 | -24.7170, -108.7906 | -24.7170, -108.7906 | 0.0004 | 0.000001 |
| celestrak | +45 | 28.5147, 55.6979 | 28.5147, 55.6979 | 0.0004 | 0.000001 |
| celestrak | +90 | -32.5515, -140.5843 | -32.5515, -140.5843 | 0.0004 | 0.000001 |
| celestrak | +360 | -49.7610, 112.4752 | -49.7610, 112.4752 | 0.0004 | 0.000002 |
| celestrak | +1440 | 22.4673, 67.5154 | 22.4673, 67.5154 | 0.0004 | 0.000001 |
| dane.json | -90 | -16.3993, -78.0695 | -16.3993, -78.0695 | 0.0010 | 0.000002 |
| dane.json | -45 | 20.3643, 86.9005 | 20.3643, 86.9005 | 0.0010 | 0.000003 |
| dane.json | +0 | -24.7133, -108.7875 | -24.7133, -108.7875 | 0.0010 | 0.000002 |
| dane.json | +45 | 28.5105, 55.7021 | 28.5105, 55.7021 | 0.0011 | 0.000003 |
| dane.json | +90 | -32.5478, -140.5801 | -32.5478, -140.5801 | 0.0011 | 0.000003 |
| dane.json | +360 | -49.7591, 112.4850 | -49.7591, 112.4850 | 0.0010 | 0.000005 |
| dane.json | +1440 | 22.4569, 67.5248 | 22.4569, 67.5248 | 0.0010 | 0.000003 |

Rdzen z TLE CelesTrak kontra wheretheiss.at w chwili 2026-12-05T12:21:40+00:00: rdzen -24.7170, -108.7906; wheretheiss.at -24.7170, -108.7906; roznica 0.006 km (0.00002 diody).

### Voyager 1, odleglosc od Ziemi (km)

| chwila UTC | Horizons geometryczna (wektor, RG) | Horizons z czasem swiatla (delta) | rdzen model | model minus RG | model minus delta | fix z dane.json | fix minus delta |
|---|---|---|---|---|---|---|---|
| 2026-12-05T12:00 | 25934381089 | 25932921410 | 25934606404 | +225315 | +1684994 | 25932929708 | +8298 |
| 2026-12-21T12:00 | 25954946058 | 25953485086 | 25955415197 | +469139 | +1930111 | poza 7 dni | - |
| 2027-03-20T12:00 | 25941257744 | 25939797195 | 25942854959 | +1597215 | +3057764 | poza 7 dni | - |
| 2027-06-21T12:00 | 25981669553 | 25980207444 | 25983146176 | +1476623 | +2938732 | poza 7 dni | - |

### Zegary 18 miast (plus Warszawa), zmiany czasu od 5.12.2026 do konca 2027

| miasto | strefa IANA | zmiana | moment wg IANA UTC | moment wg rdzenia UTC | roznica min |
|---|---|---|---|---|---|
| HON | Pacific/Honolulu | brak zmian (stale UTC-10.00 h) | - | - | zgodne |
| LA | America/Los_Angeles | -480->-420 min | 2027-03-14T10:00:00+00:00 | 2027-03-14T10:00:00+00:00 | +0 |
| LA | America/Los_Angeles | -420->-480 min | 2027-11-07T09:00:00+00:00 | 2027-11-07T09:00:00+00:00 | +0 |
| NY | America/New_York | -300->-240 min | 2027-03-14T07:00:00+00:00 | 2027-03-14T07:00:00+00:00 | +0 |
| NY | America/New_York | -240->-300 min | 2027-11-07T06:00:00+00:00 | 2027-11-07T06:00:00+00:00 | +0 |
| RIO | America/Sao_Paulo | brak zmian (stale UTC-3.00 h) | - | - | zgodne |
| LON | Europe/London | 0->60 min | 2027-03-28T01:00:00+00:00 | 2027-03-28T01:00:00+00:00 | +0 |
| LON | Europe/London | 60->0 min | 2027-10-31T01:00:00+00:00 | 2027-10-31T01:00:00+00:00 | +0 |
| DUB | Asia/Dubai | brak zmian (stale UTC+4.00 h) | - | - | zgodne |
| MALE | Indian/Maldives | brak zmian (stale UTC+5.00 h) | - | - | zgodne |
| BANG | Asia/Bangkok | brak zmian (stale UTC+7.00 h) | - | - | zgodne |
| HONG | Asia/Hong_Kong | brak zmian (stale UTC+8.00 h) | - | - | zgodne |
| SEUL | Asia/Seoul | brak zmian (stale UTC+9.00 h) | - | - | zgodne |
| TOK | Asia/Tokyo | brak zmian (stale UTC+9.00 h) | - | - | zgodne |
| MELB | Australia/Melbourne | 660->600 min | 2027-04-03T16:00:00+00:00 | 2027-04-03T16:00:00+00:00 | +0 |
| MELB | Australia/Melbourne | 600->660 min | 2027-10-02T16:00:00+00:00 | 2027-10-02T16:00:00+00:00 | +0 |
| KAP | Africa/Johannesburg | brak zmian (stale UTC+2.00 h) | - | - | zgodne |
| M.AL | Africa/Cairo | 120->180 min | 2027-04-29T22:00:00+00:00 | 2027-04-29T22:00:00+00:00 | +0 |
| M.AL | Africa/Cairo | 180->120 min | 2027-10-28T21:00:00+00:00 | 2027-10-28T21:00:00+00:00 | +0 |
| AUCK | Pacific/Auckland | 780->720 min | 2027-04-03T14:00:00+00:00 | 2027-04-03T14:00:00+00:00 | +0 |
| AUCK | Pacific/Auckland | 720->780 min | 2027-09-25T14:00:00+00:00 | 2027-09-25T14:00:00+00:00 | +0 |
| B.AIR | America/Argentina/Buenos_Aires | brak zmian (stale UTC-3.00 h) | - | - | zgodne |
| MOSK | Europe/Moscow | brak zmian (stale UTC+3.00 h) | - | - | zgodne |
| DELH | Asia/Kolkata | brak zmian (stale UTC+5.50 h) | - | - | zgodne |
| WAW | Europe/Warsaw | 60->120 min | 2027-03-28T01:00:00+00:00 | 2027-03-28T01:00:00+00:00 | +0 |
| WAW | Europe/Warsaw | 120->60 min | 2027-10-31T01:00:00+00:00 | 2027-10-31T01:00:00+00:00 | +0 |

# Wnioski

1. Słońce i strefy czasowe: bez uwag. Model Słońca myli się najwyżej o 0,06 min (około 4 s), a 14 przejść czasu w 2027 co do minuty zgodnych z IANA.
2. Księżyc, wschód i zachód: model myli się do 3,4 min (średnio 1,2 min), a ekran dokłada do 6 min kwantyzacji siatki (z analizy kodu). Wzór jest uproszczony (około 0,2 st. błędu pozycji Księżyca, widać w tabeli kierunków: 0,07 do 0,21 st.), a próg 0,13 st. na wysokości geocentrycznej zastępuje paralaksę. Jeśli napis ma być dokładny do minuty, trzeba dokładniejszego wzoru lub drobniejszej siatki; zmiany nie robiłem. Faza (%) jest dokładna.
3. Słońce na mapie: wzór `map_screen.cpp` pomija równanie czasu (±16 min, czyli ±4 st. długości) i używa uproszczonej deklinacji. Błąd długości do 4,11 st. (1,46 diody, najwięcej w dniu 307 roku, początek listopada), średnio 1,8 st. (0,64 diody). Znacznik Słońca i linia nocy przesuwają się o tyle samo. Funkcja `sunPosition` z `astro.cpp` jest dokładna do 0,007 st., ale mapa jej nie używa. To odstępstwo względem makiety, więc wymaga decyzji właściciela (zasada: zmiany tylko przez `tools/podglad/odstepstwa.js`).
4. Voyager: odległość ma dwie definicje różniące się o około 1,46 mln km (RG kontra delta). Model z rdzenia wpada między nimi lub nieco powyżej (0,23 do 1,60 mln km nad RG, do 3,06 mln km nad delta). Ekran pokazuje wszystkie cyfry w km (`groupedKm`), więc przy modelu ostatnie około 6 cyfr jest nieistotne; przy fixie z `dane.json` (do 7 dni) zgodność z delta wynosi 8,3 tys. km w chwili pomiaru. Nie wiem, której definicji używa NASA na stronie statusu (403).
5. Odczyt iluminacji mapy (`moonLight` z fazy średniej) odbiega do 9,3 punktu procentowego, ale wpływa tylko na jasność śniegu w nocy. Czy to widoczne, trzeba obejrzeć w symulatorze.
6. Poprzedni audyt (`audyt_2026-12.md`) pisał, że astronomia nie była porównana z zewnętrznym źródłem. Ten pomiar tę lukę zamyka dla Słońca, Księżyca, planet, ISS (implementacja), Voyagera i stref. Nie sprawdzałem punktu R1 (zgodność WASM i natywna).
