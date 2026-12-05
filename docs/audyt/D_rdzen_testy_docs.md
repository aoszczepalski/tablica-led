# Audyt D: rdzeń i symulator, testy i CI, dokumentacja

Data: 5.12.2026. Gałąź `audyt-rdzen` (z `firmware`, commit 8ae3e11). Zakres: obszary 5, 6, 7 z zadania. Stały przebieg wszystkich testów na tym commicie: **WSZYSTKO OK** (`tools/testy.py`, ok. 12 minut lokalnie przy obciążonym komputerze: 84 ekrany identyczne co do diody, 33 F5, 15 F7, 32 F8).

Co zrobiłem poza czytaniem kodu: porównałem klatki z WebAssembly z klatkami natywnych testów (skrypt `docs/audyt/zgodnosc_wasm_natywny.mjs`), zmierzyłem czas klatki każdego ekranu na komputerze, wykonałem 35 mutacji kodu na kopii poza repozytorium (tabela w punkcie 6.1), policzyłem rozróżnialność kolorów w symulacji ślepoty barw (Machado 2009, deuteranopia i protanopia, odległość CIELAB), pobrałem historię przebiegów CI przez REST API bez klucza. Czego **nie** da się sprawdzić bez sprzętu, opisałem jako odczyt do wykonania na tablicy.

Skala wagi: **krytyczne** (grozi uszkodzeniem sprzętu lub fałszywymi liczbami na ekranie), **ważne**, **drobne**, **pomysł**. Koszt: mały (do godziny), średni (kilka godzin), duży (dzień i więcej). Nic z poniższych propozycji, które zmieniają wygląd, dane albo zachowanie tablicy, nie zostało wprowadzone. W kodzie nie zmieniłem ani linii (patrz punkt 8: tylko poprawki faktów w dokumentach).

## Spis ustaleń

| Nr | Waga | Temat |
|---|---|---|
| R1 | ważne | WebAssembly nie jest porównywany z żadnym wzorcem, ISS z SGP4 nie jest porównany nigdzie |
| R2 | ważne | Symulator domyślnie 8 bitów, tablica 6 bitów z ditheringiem |
| R3 | ważne | Symulator nie wysyła 15 z 25 poleceń pilota |
| R4 | ważne | Pilot oferuje ekran Heat, którego tablica nie umie zasilić danymi |
| R4a | drobne | Numer wersji symulatora i tablicy różni się, choć rdzeń jest ten sam |
| R5 | ważne | Dziury w golden: lista konkretnych brakujących przypadków |
| R6 | ważne | Kolory: miejsca, gdzie czerwony i zielony są jedynym sygnałem |
| R7 | drobne | Kolory: szarość obok niebieskiego i ledwo odróżnialne pary |
| R8 | pomysł | Wydajność klatki: co policzyć raz |
| T1 | ważne | Wyniki mutacji: co test wykrywa, a co nie |
| T2 | ważne | Test nocy na mapie sprawdza funkcję, której mapa już nie używa |
| T3 | drobne | Testy, które nic nie sprawdzają |
| T4 | ważne | Brakujące testy dla dawnych błędów (pamięć paneli `pamiecp2`, TLS, nadzór) |
| T5 | drobne | CI: czas, stabilność, brak limitów czasu |
| T6 | drobne | Historia git z podwójnymi commitami, wiele starych gałęzi |
| T7 | drobne | Martwy kod i koszt we flashu |
| D1 | ważne | `CLAUDE.md` i inne dokumenty: stan nieaktualny (sprzęt, liczby) |
| D2 | ważne | Odświeżanie danych: dokumenty mówią co 10 minut, jest co 5 |
| D3 | drobne | Pozostałe sprzeczności i martwe odnośniki |
| D4 | ważne | Plik `docs/08_dzienne_10y.md` jest wskazywany, ale nie ma go w repozytorium |
| D5 | pomysł | Porządek dokumentów: czy nowa osoba zrozumie stan w 10 minut |

---

## 5. Rdzeń, wygląd, symulator

### R1. WebAssembly nie jest porównywany z żadnym wzorcem

- **Obszar:** 5, zgodność symulatora z tablicą.
- **Waga:** ważne.
- **Dowód:** testy porównujące z wzorcami golden (`tests/test_ekrany.cpp:116` i następne) działają na kodzie natywnym (g++ w CI, zig lokalnie, `-O1`). Symulator z WebAssembly (`tools/buduj_symulator.py:24`, `-O2`, inna biblioteka matematyczna) sprawdza tylko `tests/sim/dymny.mjs`: czy klatka nie jest pusta (`:78`), czy RGB zgadza się z RGBA (`:76`), czy ekran dnia z danymi różni się od pustego. Ani razu nie porównuje pikseli z wzorcem. Zmierzyłem to: dla 84 przypadków z `przypadki.tsv` te same dane i chwile przez `build/pages/symulator.wasm` dają **72 z 72 klatek identycznych co do diody** z klatkami natywnego testu (Dzień, Księżyc i niebo, Układ). 12 klatek mapy różni się o 120 do 129 diod każda, w pasie x 5 do 90, y 13 do 48, czyli tam, gdzie leży ślad ISS: natywny test podaje mapie uproszczoną orbitę z makiety (`tests/test_ekrany.cpp:18-31`), a WebAssembly liczy SGP4 z danych. Różnica jest więc oczekiwana, ale znaczy też, że **rysowania ISS z prawdziwym SGP4 nie porównuje żaden test z żadnym wzorcem**: `iss_z_przykladowej_orbity` (`tests/test_niebo.cpp:79`) sprawdza tylko położenie i kolory fragmentów.
- **Skutek dla tablicy:** dziś zgodność wynika z tego, że kod jest ten sam, nie z tego, że wynik jest ten sam. Zmiana kompilatora, wersji Emscriptena, poziomu optymalizacji albo biblioteki `libm` (sinus, pow, log przy zmierzchu i krawędzi tarczy Księżyca) może przesunąć pojedyncze diody w symulatorze, a testy będą zielone.
- **Propozycja:** dodać do `tools/testy.py` po kroku „test symulatora w Node” krok z `docs/audyt/zgodnosc_wasm_natywny.mjs` (skrypt działa, wymaga tylko wcześniejszych kroków natywnych i budowy symulatora; dla `mapa_*` porównywać z klatką natywną liczoną z SGP4, czyli wyłączyć w porównaniu pas śladu albo wzorzec mapy liczyć z SGP4 na stałej orbicie z `test_niebo.cpp`). Do tego jeden wzorzec ISS z prawdziwym SGP4 i stałym TLE.
- **Koszt:** mały (skrypt gotowy) do średni (wzorzec ISS). **Ryzyko:** niskie, dochodzi 5 s testu. Gdy WebAssembly ma inne diody niż natywny kod, trzeba będzie świadomie rozstrzygnąć, które jest bliższe ESP32 (patrz niżej, odczyt na tablicy).
- **Czego nie rozstrzygnę bez sprzętu:** czy ESP32 (xtensa gcc, `-Os`, własna `libm` newlib, `-ffp-contract=off` jest w `firmware/platformio.ini:23`) daje te same diody co natywny test. Odczyt na tablicy: wzornik diod (`Screen::kTest`) i dwa ekrany z gradientami (mapa o 21:00, niebo F5) sfotografować przy 100% jasności i porównać z `build/ekrany.png`; albo dodać do Diagnostyki sumę kontrolną bufora `frame` dla wybranej chwili zegara i porównać ją z sumą z testu natywnego dla tej chwili (koszt mały, jedna funkcja w rdzeniu).

### R2. Symulator domyślnie 8 bitów, tablica 6 bitów z ditheringiem

- **Obszar:** 5, zgodność wyglądu.
- **Waga:** ważne (dla oceny kolorów przez właściciela).
- **Dowód:** `sim/web/app.js:10` ustawia domyślnie `bity: 8` (opcja „Głębia koloru” w `sim/web/index.html:161`). Tablica ma domyślnie tryb pamięci 1, czyli 6 bitów z podwójnym buforem (`tests/test_firmware.cpp:228-230`). `wygladPanelu` jest włączony (`app.js:11`), ale przy 8 bitach nie widać kwantyzacji ani ditheringu, który na tablicy działa na niebie i F5 (`firmware/src/tablica/main.cpp:514`).
- **Skutek:** podgląd w symulatorze na ustawieniach domyślnych pokazuje delikatniejsze ciemne szarości, beże i gradienty, niż pokaże panel. Właściciel ocenia kolory właśnie tam, gdzie różnice między 8 a 6 bitami są największe (ciemne tła, beż `#b09a7a`, ciepły szary `#b0a690`, morze i szelf na mapie, które zmieniono dla 6 bitów, `docs/01_ekrany.md:380`).
- **Propozycja:** domyślnie 6 bitów w symulatorze (opcja 8 zostaje do porównań) i podpis „jak na tablicy: 6 bitów”.
- **Koszt:** mały. **Ryzyko:** zmienia wygląd podglądu, więc decyzja właściciela.

### R3. Symulator nie wysyła 15 z 25 poleceń pilota

- **Obszar:** 5, różnica w obsłudze ustawień (`sim/api.cpp` kontra `firmware/src/tablica/main.cpp`).
- **Waga:** ważne.
- **Dowód:** `CommandKind` w `core/remote.h` ma 25 rodzajów (do `kHeatBoard`). `sim/api.cpp:186` (`tl_remote`) przyjmuje tylko `kind <= CommandKind::kF8Trial` (10 pierwszych), a `sim/web/rdzen.js:7` zna 10 nazw. Pozostałych 15 poleceń (kino, jasność z suwaka, odblokowanie jasności, zmiana kolorów zmian, maszyna czasu, przypięty kraj, pauza i tempo paska, pokaz) nie da się wywołać w symulatorze, choć `docs/04_symulator.md` i `CLAUDE.md` mówią, że symulator ma „te same polecenia co pilot”.
- **Inne różnice mostu i `main.cpp`, które znalazłem:** symulator nie rysuje ikony braku WiFi ani ekranu z PIN-em pilota (`main.cpp:490-506` dorysowuje je po klatce rdzenia, `sim/api.cpp` nie ma odpowiednika); odświeża automatyczną jasność w każdej klatce, tablica raz na sekundę (`main.cpp:459-461`; wynik ten sam, jeśli regulator liczy z różnicy czasu, `core/light.cpp:10` `kMaxStepSeconds`); stan pilota trzyma jedna globalna `remote` bez blokady, tablica kopię pod blokadą (`remoteGet`). To różnice zamierzone, ale żadna nie jest opisana w `docs/04_symulator.md`.
- **Skutek:** C3 (pokaz, przypięty kraj, pasek), kino i maszynę czasu można zobaczyć dopiero na tablicy; przy ocenie wyglądu nowych funkcji pilota właściciel nie ma podglądu. Rdzeń jest testowany w `tests/test_pilot*.cpp`, więc ryzyko dotyczy podglądu, nie logiki.
- **Propozycja:** rozszerzyć most (`tl_remote` do ostatniego rodzaju, lista nazw w `rdzen.js`) i dodać do `dymny.mjs` po jednym wywołaniu każdego rodzaju. Dołożyć też `s.heatEnabled`, `f8Enabled` jak w tablicy (dziś `sim/api.cpp:74-75` włącza je na stałe).
- **Koszt:** mały do średni. **Ryzyko:** niskie.

### R4. Pilot oferuje ekran Heat, którego tablica nie umie zasilić danymi

- **Obszar:** 5, dane w symulatorze i w firmware.
- **Waga:** ważne (z perspektywy właściciela, który dotknie przycisku).
- **Dowód:** `core/remote.cpp:10` `selectable()` przepuszcza każdy numer ekranu `< kScreenCount` bez sprawdzania `heatEnabled`, a strona pilota ma opcję „Heat mapy” (`firmware/src/tablica/pilot_strona_gen.cpp:60`). W firmware nie ma czytania `heatmapy.json` (`grep parseHeatBoards firmware/` puste, `heatEnabled` nie jest nigdzie ustawiane poza `sim/api.cpp:75`). Zgodnie z `docs/13_heat_mapy.md` pobierania „jeszcze nie ma”.
- **Skutek:** wybranie Heat w pilocie na tablicy pokaże „HEAT / BRAK DANYCH” (`core/screens/heat_screen.cpp:115-118`) na 15 minut albo do odwołania, bez żadnego ostrzeżenia. F8 wybrane z pilota przy `f8Enabled == false` ożyje (`ensureF8` w `firmware/src/tablica/main.cpp:309` tworzy zasoby na żądanie i pobiera samoloty), więc też obchodzi flagę; czy to zamierzone, rozstrzyga właściciel. Dla Heat nie ma takiego mechanizmu.
- **Propozycja:** w `selectable()` odrzucać Heat przy `!heatEnabled` (dla F8 zdecydować, czy flaga ma obowiązywać), albo ukryć opcję na stronie, dopóki firmware nie pobiera pliku. Test w `tests/test_pilot.cpp`.
- **Koszt:** mały. **Ryzyko:** niskie (zmiana zachowania pilota, więc do wiadomości właściciela). Odczyt na tablicy, który to potwierdzi: w pilocie wybrać „Heat mapy” i zobaczyć napis.

### R4a. Numer wersji symulatora i tablicy różni się, choć rdzeń jest ten sam

- **Obszar:** 5, ta sama wersja rdzenia i danych.
- **Waga:** drobne.
- **Dowód:** oba numery to 7 znaków `GITHUB_SHA` (`tools/buduj_symulator.py:50`, `firmware/wersja.py:8`), ale symulator buduje `strona` po każdym pushu na `main` i co 5 minut z budzika, a firmware tylko gdy zmieni się `core/**`, `firmware/**` albo workflow (`.github/workflows/firmware.yml:8`). Commit zmieniający sam dokument (jak `d5e7204` „Stan projektu”) daje nowy numer symulatora, a tablica zostaje przy poprzednim. Dane są wspólne (jeden `dane.json`), tu różnicy nie ma; ustawienia i polecenia różnią się według R2 i R3.
- **Skutek:** porównując „wersja w rogu symulatora” z Diagnostyką tablicy właściciel zobaczy różne skróty przy identycznym rdzeniu i będzie podejrzewał, że tablica nie ma najnowszego kodu.
- **Propozycja:** wypisywać w obu miejscach skrót z `git rev-parse HEAD:core` (drzewo rdzenia, zmienia się tylko przy zmianie kodu rdzenia) obok skrótu commita.
- **Koszt:** mały. **Ryzyko:** niskie.

### R5. Dziury w pokryciu golden

Stan: 164 wzorce (`tests/golden/przypadki.json`): Dzień 32, Mapa 12, Księżyc i niebo 35, Układ 5, F5 33, F7 15, F8 32. **44 z 164 (Dzień i Mapa) to migawki rdzenia, nie makiety** (`tools/golden/generuj.py:274`, `docs/06_decyzje.md:68`), więc wykrywają zmianę, nie błąd; zdanie w `CLAUDE.md` „makiety to wzorzec piksel w piksel” dotyczy już tylko 120 wzorców.

Brakujące przypadki, od najważniejszych:

1. **Heat mapy: zero wzorców.** Cztery plansze (`docs/img/heat_rdzen_0..3.png`) są zapisywane przez test (`tests/test_heat.cpp:100`, `heat_zapisuje_klatki_z_pliku_podgladu`), ale nie porównywane. Brakuje: każdej z 4 plansz, stanu „KURSY Z” w ciepłym szarym po `szara_od_utc`, braku pliku (`HEAT / BRAK DANYCH`), długich nazw kafelków i najmniejszych kafelków bez etykiety. Mutacje M19, M21, M22 (heat) to rozstrzygną (punkt 6.1).
2. **Notowania bez danych** (`BoardData{}`, pierwsze sekundy po zimnym starcie): jedyny test to `litPixels(fb) > 150` (`tests/test_panel.cpp`, `wszystkie_ekrany_bez_danych_i_na_skrajnych_czasach`). `docs/01_ekrany.md:306` opisuje wygląd (czerwona kropka, `! BRAK DANYCH`, `B/D`), a żaden test go nie pilnuje.
2a. **Długie nazwy i pełny pasek:** pasek 20 pozycji z najdłuższymi napisami (`docs/img/pasek_20_pozycji.png` to tylko obraz, nie wzorzec) oraz heat z nazwami kafelków dłuższymi niż kafelek (`drawLabel`, `heat_screen.cpp:44-70`, skracanie do 3 liter) nie mają żadnego sprawdzenia, że napis mieści się w ekranie (poza sanitizerem na Linuksie).
3. **Notowania: ognisko ATH, przypięty kraj z pilota, pasek wstrzymany lub 2x, paleta zmian „cyjan i pomarańcz” (`changePalette=1`).** Test `tests/test_pilot2.cpp:55-70` sprawdza tylko, że ustawienie przechodzi przez `withRemote`; że kolory faktycznie się zmieniają na ekranie, nie sprawdza nic (mutacja M18).
4. **Notowania poza sesją: sobota, niedziela, święto** w trzech stanach koloru ceny (biała, ciepły szary, żółta z datą). `tests/test_notowania_kolor.cpp` sprawdza kolor semantycznie dla wybranych chwil, ale nie ma wzorca całego ekranu; obrazki `docs/img/poza_sesja.png` i `notowania_kolor_ceny.png` są tylko podglądem.
5. **Mapa:** tylko cztery miesiące (styczeń, kwiecień, lipiec, listopad) i trzy godziny. Brak: marca i września (równonoc, linia nocy na kolumnach, `docs/07_rozpoznanie.md` M1), grudnia z lodem, ISS z SGP4 (R1), ISS poza zasięgiem TLE (`kTleMaxAgeDays`, `core/render.cpp:30-33`; mutacja M31), mapy w sezonie świątecznym (ekran zamiast mapy).
6. **Księżyc i niebo:** brak wzorca „brak prognozy na tę noc” (kolumna `--` i `BRAK DANYCH`, `core/screens/sky_screen.cpp:178-183`); jest tylko test semantyczny `niebo_bez_prognozy_nie_zmysla`. Brak stanu „lato, brak nocy astronomicznej” (`NOC ASTR. --`).
7. **Układ:** 5 wzorców (dziś, 6 miesięcy, 5 lat, dwie sekundy). Brak Voyagera z modelu zamiast z danych, „BRAK PLANET”, nocy 22:30 i 6:00.
8. **Wzornik diod (`Screen::kTest`)**: brak wzorca, a to on służy do porównania z panelem.
9. **Wygląd panelu:** wszystkie wzorce są z bufora 8-bitowego rdzenia. Ścieżka 6 bitów z ditheringiem (`previewChannelDithered`, `Panels::show`) jest sprawdzana tylko liczbowo w `tests/test_panel.cpp`. Jeden wzorzec „F5 przy 6 bitach i ditheringu 4x4” (jedyne miejsce, gdzie dithering jest włączony) zamknąłby tę lukę.
10. **Ikona braku WiFi** jest rysowana po klatce rdzenia (`main.cpp:505`), więc golden jej nie widzą; `tests/test_wifi_ikona.cpp:113` ma zero sprawdzeń (tylko zapisuje obrazki).

- **Skutek:** zmiany w Heat, w stanach awarii, w palecie dla daltonisty i w wyglądzie przy 6 bitach przechodzą testy bez wykrycia (część potwierdzona mutacjami).
- **Propozycja:** dodać 8 do 12 przypadków w `tools/golden/generuj.py` jako migawki (`MIGAWKI`), każdy z jednym zdaniem „po co”. Najpierw punkty 1, 2, 3 i 9.
- **Koszt:** średni. **Ryzyko:** niskie; golden zmienia się tylko udokumentowanym mechanizmem `migawki.py`.

### R6. Kolory: miejsca, gdzie czerwony i zielony są jedynym sygnałem

Metoda: symulacja deuteranopii i protanopii (Machado 2009, pełna ciężkość, w przestrzeni liniowej), odległość ΔE w CIELAB, luminancja względna Y. Wartości orientacyjne, nie badanie wzroku. Jasność pomaga: zieleń `#39ff6a` ma Y 0,73, czerwień `#ff3b2f` Y 0,25, czyli kontrast jasności 2,6:1, co w praktyce ratuje większość przypadków, ale nie wszystkie.

| Miejsce | Para | ΔE zwykły / deutan / protan | Czy kolor jest jedynym sygnałem |
|---|---|---|---|
| `core/screens/day_screen.cpp:139` kropka giełdy 2x3 przy kraju | zielona / czerwona | 151 / 25 / 56 | **tak** (otwarta kontra zamknięta, szara = brak kalendarza) |
| `core/screens/sky_screen.cpp:159, 204, 206, 212` wartości CHMURY, WILGOTN., PKT ROSY, SEEING, PRZEJRZ., liczba punktów | zielony / żółty / czerwony / pomarańczowy | zielony i żółty 88 / 31 / 17; pomarańczowy i czerwony 47 / 15 / 31 | **tak** (liczba „85%” sama nie mówi, czy to dobrze; werdykt słowny pod spodem ratuje tylko całość) |
| `core/screens/sky_screen.cpp:155-156` strzałka wschodu i zachodu Księżyca | zielona / pomarańczowa | 106 / 15 / 25 | nie (kierunek strzałki i godzina niosą sens) |
| `core/screens/day_screen.cpp:76-81, 144, 167, 350` zmiana dzienna i miesięczna, strzałki stóp i 10Y | zielony / czerwony | 151 / 25 / 56 | w większości nie: liczba ma znak, strzałka ma kierunek; **tak** dla liter `M W D` na pasku, gdy wartość jest równa zero lub ucięta |
| `core/screens/day_screen.cpp:97-100` faza GPW | zielony `NOTOWANIA` / czerwony `ZAMKNIETA` | 151 / 25 / 56 | nie (słowo) |
| `core/screens/day_screen.cpp:581` kropka błędu danych 2x2 | żółta / czerwona | 75 / 32 / 54 | tak, ale para żółty i czerwony rozróżnia się dobrze; i tak towarzyszy jej tekst w pasku |
| `core/wifi_icon.cpp:18, 40` ikona braku WiFi | pomarańczowy / czerwony | 44 / 15 / 33 | nie (kształt i mruganie) |
| `core/screens/heat_screen.cpp:23-24` kafelki wzrost / spadek | niebieski / czerwony | przy silnych zmianach 125 / 126 / 100 (dobrze); przy słabych `#34465e` kontra `#763e3e` 37 / 32 / 22 | etykieta ze znakiem ratuje tylko kafelki z napisem |

**Dobra wiadomość:** paleta zastępcza „cyjan i pomarańcz” (`kChangeUpAlt` `#8ff0ff`, `kChangeDownAlt` `#ff8a1a`, `day_screen.cpp:74-75`) ma ΔE 109 / 92 / 84, czyli dla zmian dziennych jest bez porównania lepsza (deutan 92 kontra 25). Jest w pilocie (`kChangeColors`, `core/remote.h:78`), ale domyślnie wyłączona (`core/settings.h:38`), nie ma wzorca golden (R5.3) i nie obejmuje kropki giełdy ani ocen na ekranie nieba (te idą stałymi `color::kGreen` i `kRed`).

- **Skutek:** właściciel, który słabo odróżnia czerwony od zielonego, nie odczyta kropek giełd z pewnością, a oceny nieba tylko po jasności barwy.
- **Propozycja (nic nie zmieniam):** (a) kropka giełdy: kształt w miejsce samego koloru (otwarta pełny kwadrat, zamknięta ramka albo kreska), albo jasność zamiast barwy; (b) oceny nieba: te same trzy kolory, ale ocena słowna lub kreska obok liczby (np. `85% OK`), albo użyć palety niebieski, żółty, pomarańczowy dla ocen (jak F8, `docs/F8_warszawa.md:32`); (c) domyślnie włączyć `changePalette=1` albo zapytać właściciela, której używa; (d) dodać wzorzec golden dla `changePalette=1` (R5.3).
- **Koszt:** mały (a, c, d) do średni (b). **Ryzyko:** zmienia wygląd zatwierdzonych makiet, więc przez `tools/podglad/odstepstwa.js` i za zgodą właściciela.

### R7. Kolory: szarość obok niebieskiego i pary ledwo odróżnialne

| Miejsce | Para | Uwaga |
|---|---|---|
| `core/screens/day_screen.cpp:591, 601-602` etykiety `STOPA`, `10Y`, `ZM. 1M` (`kGray` `#7a7a7a`) obok niebieskich nazw i `core/screens/solar_screen.cpp:222` `VOYAGER 1` w wierszu z zegarem | szary kontra sekundnik `#3a7fc0` | **ta sama luminancja** (Y 0,19 kontra 0,20), różnica tylko w odcieniu, ΔE 40 kontra niebieski `#5ab4ff` 49; to dokładnie przypadek „szarość obok niebieskiego” |
| `core/screens/heat_screen.cpp:25` neutralny `#3c3048` kontra `:23` słaby wzrost `#34465e` | purpura szara kontra szaroniebieski | ΔE **14 zwykły, 8 deutan, 9 protan**, Y 0,04 kontra 0,06: kafelki ±0,3% i 0,0% są prawie nie do odróżnienia |
| `core/colors.h:26` beż `#b09a7a` kontra `:25` ciepły szary `#b0a690` | dwa kolory z tej samej rodziny, użyte w różnych znaczeniach (data kontra „cena o sesję w tyle”) | ΔE 8,7; w praktyce to jeden kolor |
| `core/screens/day_screen.cpp:17, 151` `kFlat` `#4a4a4a` (`BRAK 10Y`, płaskie strzałki) | kontrast z czernią 2,4:1 | ciemniejszy niż próg czytelności dla drobnego tekstu F3 przy niskiej jasności nocnej |
| `core/screens/map_screen.cpp:261` miasta `#8a8a8a` na oceanie (0,53,114) | szary na granacie | ΔE 54, Y 0,25 kontra 0,04: czytelne |

- **Skutek:** drobny, ale właściciel wskazał te dwa przypadki wprost (beż zastąpił szary 5.12).
- **Propozycja:** etykiety `kGray` przesunąć jasnością (np. `#9a9a9a`, Y 0,32) albo ciepłym beżem `kBeige`; słaby wzrost heat zrobić bardziej nasycony (np. `#24509a`: ΔE do neutralnego `#3c3048` 34 / 37 / 33, do słabego spadku `#763e3e` 57 / 62 / 50), albo kreskować kafelek zerowy.
- **Koszt:** mały. **Ryzyko:** zmiana wyglądu, decyzja właściciela; sprawdzić na panelu przy 6 bitach.

### R8. Wydajność klatki per ekran

Pomiary na tablicy (`docs/11_odpornosc.md:167`, 19f6ff7): Notowania średnio 31,3 ms (z tego panele 16,5), Mapa 20,8, F5 37,5; reszty ekranów nikt nie zmierzył w dokumentach (Diagnostyka pokazuje je już od 4.12, `klatkiEkranow`, więc **odczyt do wykonania:** po wieczorze z pełnym planem odczytać z Diagnostyki średnią i najdłuższą klatkę dla Księżyca i nieba, Układu, Heat, F7, F8 i dopisać do `docs/00_stan.md`).

Pomiar rdzenia na komputerze (`bench.cpp` poza repozytorium; średnia z 300 klatek, `-O1`, obciążony komputer, więc liczby zawyżone 2 do 3 razy względem `docs/11_odpornosc.md:144`, ważne są proporcje):

| Ekran | bez pamięci podręcznej | z `RenderCache` (jak tablica) |
|---|---|---|
| Notowania | 0,66 ms | 0,65 ms |
| Mapa dzień / noc | 1,27 / 1,27 ms | 0,07 / 0,08 ms |
| Księżyc i niebo (noc) | 2,97 ms | 0,05 ms |
| Układ | 2,33 ms | 0,06 ms |
| Heat | 0,13 ms | 0,15 ms |
| F5 | 0,35 ms | 0,37 ms |
| F7 Mandelbrot | 1,1 ms | 1,2 ms |
| F8 | 0,17 ms | 0,20 ms |

- **Wniosek:** pamięć podręczna działa (Mapa 18 razy, niebo 56 razy, Układ 40 razy szybciej), a po niej **Notowania są najcięższym zwykłym ekranem rdzenia** (0,65 ms kontra 0,05 do 0,08) i tak samo mierzy to tablica (31 ms kontra 21 ms mapy, a część panelowa to w obu 16 ms). Na ESP32 rdzeń liczy 50 do 100 razy wolniej, więc z 31 ms ok. 15 ms to rysowanie Notowań.
- **Co policzyć raz:** (1) tło i tabela Notowań (nagłówek, 8 do 10 wierszy krajów, stopy, rentowności) zmieniają się najwyżej raz na minutę albo po nowych danych; w klatce zmienia się tylko przewijany pasek i sekundnik. Warstwa w `RenderCache` (jak `map`, `sky`, `solar`) powinna skrócić rysowanie Notowań o większość kosztu (**hipoteza**, rozstrzygnie pomiar: po zmianie porównać `klatkiEkranow` dla Notowań). Test równoważności już istnieje w tej formie (`tests/test_sekundy.cpp:86`). (2) Heat: układ kafelków i etykiety są stałe do nowego pliku, zmienia się tylko zegar; koszt już mały (0,15 ms), więc dopiero gdy Diagnostyka pokaże więcej niż 10 ms. (3) `limitedBrightness` i `estimateAmps` liczą histogram 24 576 wartości każdą klatkę (`core/power_estimate.cpp:19-24`) i w tablicy jeszcze raz dla statusu pilota (`main.cpp:586`, tylko gdy pilot odpytuje); przy `colorBits` i jasności bez zmian i klatce bez zmian można pominąć, ale zysk to ok. 0,3 ms na ESP32, więc nie warto.
- **Stan globalny w `day_screen.cpp`:** `gChangeUp`, `gChangeDown`, `gTickerPaused`, `gTickerSpeed` są ustawiane przy każdym rysowaniu, a pamięć rotacji krajów (`day_screen.cpp:516-518`) jest `static` z kluczem z czasu i świeżości. Dziś jedno wątkowe rysowanie, więc działa; przy rysowaniu z drugiego zadania (np. podgląd w pilocie) byłby wyścig.
- **Koszt:** średni (warstwa Notowań). **Ryzyko:** średnie, bo zmienia ścieżkę rysowania ekranu głównego; zabezpiecza ją test równoważności i golden `dzien_*`.

---

## 6. Testy, CI, repozytorium

### T1. Wyniki mutacji: co test wykrywa, a co nie

Metoda: kopia `core/`, `firmware/logika/` i `tests/` poza repozytorium, jedna celowa zmiana kodu, pełny przebieg testów natywnych (215 testów `TEST`), `WYKRYTA` gdy któryś test pada. Mutacje nie trafiły do żadnego commita.

| Mutacja | Wynik | Który test wykrył |
|---|---|---|
| M01 ogranicznik pradu: zawsze zwraca zadana jasnosc | wykryta | `tests/test_wytrzymalosc.cpp:216` |
| M02 twardy sufit 4,0 A -> 40 A | wykryta | `tests/test_pilot2.cpp:151` |
| M03 czas letni: ostatnia niedziela o tydzien za wczesnie | wykryta | `tests/test_wytrzymalosc.cpp:268` |
| M04 poczatek sesji blokowej B +1 min | wykryta | `tests/test_wifi_ikona.cpp:131` |
| M05 zielony i czerwony zamienione w zmianach | **PRZEZYŁA** |  |
| M06 kropka giełdy: otwarta czerwona | wykryta | `tests/test_ekrany.cpp:113` |
| M07 swiezosc 10Y: 2 -> 3 dni robocze | wykryta | `tests/test_ekrany.cpp:113` |
| M08 TLE ISS: 3 -> 30 dni swiezosci | wykryta | `tests/test_niebo.cpp:110` |
| M09 PIN pilota: 5 -> 6 prob | **PRZEZYŁA** |  |
| M10 nadzor serwera: 3 -> 4 porazki | wykryta | `tests/test_nadzor_lacza.cpp:82` |
| M11 nadzor serwera: min odstep 10 -> 1 min | wykryta | `tests/test_nadzor_lacza.cpp:85` |
| M12 pilot: przypiecie kraju nie wygasa | wykryta | `tests/test_pilot2.cpp:320` |
| M13 plynny ruch F8: 1,5 s -> 0,1 s | wykryta | `tests/test_f8_ruch.cpp:240` |
| M14 jasnosc wg Slonca: odwrocona noc/dzien | wykryta | `tests/test_swiatlo.cpp:152` |
| M15 plan: poczatek nocy o minute pozniej | wykryta | `tests/test_wytrzymalosc.cpp:184` |
| M16 prog zolty 'stare dane' 3h -> 30h | wykryta | `tests/test_dane.cpp:174` |
| M17 panel: model pradu bezczynnego 0,8 -> 0,1 | wykryta | `tests/test_panel.cpp:56` |
| M05b zielony i czerwony zamienione w zmianach (linia 575-576) | wykryta | `tests/test_ekrany.cpp:113` |
| M18 paleta zmian alt: 'cyjan' = zielony | wykryta | `tests/test_pilot2.cpp:60` |
| M19 heat: slaby wzrost w innym kolorze | wykryta | `tests/test_heat.cpp:44` |
| M20 heat: prog ciemnego tekstu 0,45 -> 0,95 | wykryta | `tests/test_heat.cpp:52` |
| M21 heat: szara etykieta nigdy | wykryta | `tests/test_heat.cpp:83` |
| M22 heat: rotacja plansz stoi | wykryta | `tests/test_heat.cpp:94` |
| M23 niebo: wilgotnosc >90 nie jest czerwona | wykryta | `tests/test_ekrany.cpp:113` |
| M24 niebo: prog oceny 4 -> 5 | wykryta | `tests/test_ekrany.cpp:113` |
| M25 SGP4: promien Ziemi +1 km | wykryta | `tests/test_niebo.cpp:50` |
| M26 dithering: zawsze obciecie progu | wykryta | `tests/test_panel.cpp:91` |
| M27 sprawnosc zasilacza 0,9 -> 0,5 (kalibracja) | wykryta | `tests/test_firmware.cpp:133` |
| M28 JSON: glebokosc 32 -> 2 | wykryta | `tests/test_wytrzymalosc.cpp:164` |
| M29 blok B: koniec wlacznie | wykryta | `tests/test_wifi_ikona.cpp:131` |
| M30 DST: przejscie o 03:00 zamiast 01:00 UTC | wykryta | `tests/test_czas.cpp:37` |
| M31 mapa: kropka ISS zawsze, takze bez TLE | wykryta | `tests/test_niebo.cpp:110` |
| M32 render: wygaszanie uwagi accessDenied w F8 | **PRZEZYŁA** |  |
| M33 pilot: wygasniecie pokazu nie kasuje | **PRZEZYŁA** |  |
| M34 nadzor: restart mDNS przy kazdej zmianie adresu wylaczony | wykryta | `tests/test_nadzor_lacza.cpp:17` |

razem 35, wykryte 31, przezyly 4, pominiete 0

Wykonano 35 mutacji (M05 i M05b to dwa warianty tej samej zmiany). Wykryto 31, przeżyły 4:

- **M05** (zamiana zielony/czerwony w `day_screen.cpp:575`): mutant równoważny, bo inicjalizator jest nadpisywany w linii 575-576. Wariant M05b, który zmienia efektywny kolor, został wykryty przez wzorce golden. Nie jest to luka.
- **M09** (PIN: 5 prób zmienione na 6): **prawdziwa luka**. Test używał `kMaxPinTries - 1`, więc zmiana stałej przechodziła niezauważona. Naprawione jedną linią `CHECK` w `tests/test_pilot_siec.cpp`.
- **M32** (F8: `scene.denied = false` w `render.cpp:51`): **luka**, żaden wzorzec F8 nie ma `accessDenied`, więc żółta temperatura przy braku dostępu nie jest pilnowana (patrz R5). Propozycja: jeden wzorzec F8 z `accessDenied`.
- **M33** (pilot: wygaśnięcie pokazu nie czyści stanu, `remote.cpp:246`): **w większości równoważny**, bo wyświetlanie i tak sprawdza `nowMs < showUntilMs` (`remote.cpp:298`). Różnica tylko w odczycie stanu pilota po godzinie. Drobne.

Mocne strony: ogranicznik prądu, DST, świeżość danych, kolory Heat, paleta alt, ocena nieba, SGP4, dithering, parser JSON i nadzór łącza są pilnowane przez konkretne testy. Najsłabiej pilnowane są ścieżki bez wzorca golden (R5).

### T2. Test nocy na mapie sprawdza funkcję, której mapa już nie używa

- **Obszar:** 6, test, który niczego nie pilnuje.
- **Waga:** ważne.
- **Dowód:** `daylightAt` (`core/screens/map_screen.cpp:182`, deklaracja `map_screen.h:36`) nie jest wołana przez żadne rysowanie; mapa liczy dziś noc płynnie z `smooth(...)` (`map_screen.cpp:99`). Wołają ją tylko testy: `noc_na_mapie_wokol_rownonocy` (`tests/test_niebo.cpp:114-127`, sprawdza trzy klasy dzień, zmierzch, noc na 128x64 diod) pilnuje więc pozostałości po starej mapie. Prawdziwą noc sprawdzają `mapa_noc_ocean_czarny_swiatla_cieple_zmierzch_plynny` (`:265`) i wzorce `mapa_*`, ale **równonoc** (marzec, wrzesień), dla której powstał błąd M1 z `docs/07_rozpoznanie.md`, nie ma już żadnego testu na prawdziwej ścieżce.
- **Skutek:** regres linii nocy wokół równonocy przejdzie testy.
- **Propozycja:** albo przepiąć test na funkcję liczącą `night` z `map_screen.cpp:99` (wyciągnąć ją), albo dodać wzorce `mapa_marzec_*`, `mapa_wrzesien_*` (R5.5) i usunąć `daylightAt`.
- **Koszt:** mały. **Ryzyko:** niskie.

### T3. Testy, które nic nie sprawdzają albo prawie nic

- `tests/test_wifi_ikona.cpp:113` `dzien_pasek_znaczniki_gpw_i_ikona_wifi_podglad`: zero sprawdzeń, tylko zapis obrazków. Zawsze zielony.
- `tests/test_heat.cpp:100` `heat_zapisuje_klatki_z_pliku_podgladu` i `tests/test_sekundy.cpp:219` (podgląd ognia ATH): obrazki do oglądania, sprawdzenie `found >= 0` jest warunkiem technicznym.
- `tests/test_panel.cpp` `wszystkie_ekrany_bez_danych_i_na_skrajnych_czasach`: jeden warunek `litPixels > 150` na każdy ekran. Wykryje pustą klatkę, nie wykryje złego napisu ani złego koloru. Przydatny jako test na sanitizer (Linux), ale nie jako test wyglądu.
- `tests/test_pilot2.cpp:55-70`: `changePalette` tylko przechodzi przez `withRemote` (R5.3).
- Stałe porównywane z tą samą stałą: `kNoWifiIconDelayMs`, `kHeatBoardMs` w testach i kodzie to jedna definicja, więc mutacja stałej w nagłówku nie jest wykrywana tam, gdzie test używa tej samej nazwy. To nie błąd, ale wartości „60 s do ikony”, „15 s plansza” nie są nigdzie przypięte liczbą.
- **Propozycja:** oznaczyć testy podglądowe w nazwie (`podglad_*`) albo wynieść do osobnego pliku, żeby „zielone” nie sugerowało pilnowania; liczby z dokumentów (60 s, 15 s, 4 A) przypiąć literałami w jednym teście.
- **Koszt:** mały. **Ryzyko:** brak.

### T4. Brakujące testy dla błędów, które już mieliśmy

| Błąd z historii | Test dziś | Luka | Propozycja |
|---|---|---|---|
| Stare 0 w NVS (`pamiecp`) wymuszało 8 bitów, poprawka kluczem `pamiecp2` (748fafc, `firmware/src/wspolne/pamiec.cpp:68, 115`) | `tests/test_firmware.cpp:228-238` sprawdza tylko domyślne `panelMemory == 1` | nazwa klucza i migracja są w kodzie Arduino (`Preferences`), którego komputer nie uruchamia; nikt nie przypilnuje, że klucz `pamiecp2` zostaje, a `pamiecp` nie jest czytany | wynieść nazwy kluczy i regułę „stary klucz ignorowany” do `firmware/logika/konfiguracja` i dodać test z atrapą magazynu |
| Pamięć wewnętrzna przy pobraniu, bufory mbedTLS w PSRAM (5947106, b5d7e5c, `firmware/src/tablica/tls_pamiec.cpp`) | `pobieranie_50_razy_bez_wzrostu_pamieci` (`tests/test_wytrzymalosc.cpp:293`) liczy parser na komputerze | TLS i alokator tylko na sprzęcie | odczyt na tablicy: Diagnostyka, pole „Bufory TLS w PSRAM”, „po zwolnieniu” 33 do 34 KB po każdym pobraniu przez godzinę (`docs/11_odpornosc.md:167`); zapas do alarmu: wpis w dzienniku, gdy minimum spadnie poniżej 20 KB |
| Nadzór pilota: restart serwera, mDNS, dziennik awarii | 13 testów w `tests/test_nadzor_lacza.cpp` | mutacje M10 i M11 (progi 3 porażek, odstęp 10 minut) opisane w tabeli powyżej | patrz tabela |
| GPW: RANGE bez dzisiejszej świecy, tryb DAY (a827e85) | `pipeline/testy/test_automat.py:425` (pełny, pusty, wczorajszy DAY) | pokryte | brak luki |
| Kolejność dni rentowności US (publikacja Treasury po zamknięciu) | `pipeline/testy/test_swiezosc.py:30` i `test_okna_otwarcia.py` | pokryte dla środy, piątku i okna +2; brak przypadku „wartość z czwartku, odczyt w poniedziałek rano” i zmiany czasu (ostatnia niedziela marca, gdy USA ma już czas letni, a Europa jeszcze nie, przez trzy tygodnie) | dodać 2 przypadki z `swiezosc.rentownosc` w marcu i listopadzie |
| Zacięcie 6 s przez `delay(6000)` ekranu z adresem (interpretacja pomiaru) | brak (to było `main.cpp`) | opisane jako „wyjaśnione” w `docs/11_odpornosc.md:171`, nie ma testu, że ten czas nie wlicza się do statystyki klatek | pomiar w Diagnostyce wystarczy, test nie opłaca się |

- **Waga:** ważne tylko dla wiersza 1 (cicha regresja zmienia głębię koloru całej tablicy), reszta drobne.
- **Koszt:** mały (wiersz 1, 5). **Ryzyko:** niskie.

### T5. CI: czas, stabilność, limity

Dane z REST API GitHuba bez klucza (5.12.2026, ostatnie 100 przebiegów każdego workflow):

| Workflow | Przebiegów łącznie | Sukces | Mediana | P90 | Maks | Uwagi |
|---|---|---|---|---|---|---|
| `testy` | 170 | 92 z 100 | 2,1 min | 2,6 min | 3,2 min | uruchamiany po każdym pushu na każdą gałąź (58 firmware, 39 main) |
| `firmware` | 106 | 93 z 100 | 2,0 min | 2,4 min | 3,9 min | tylko gdy zmienia się `core/**` albo `firmware/**` |
| `strona` | 1021 | 99 z 100 | 0,5 min | 1,9 min | 3,2 min | 95 z 100 przebiegów to `workflow_dispatch` z cron-job.org, odstęp mediana 5,0 min |
| `proby` | 6 | 5 z 6 | 0,9 min | 0,9 min | 0,9 min | |

- **Niestabilne testy: brak.** Żaden commit nie ma jednocześnie przebiegu zielonego i czerwonego (`testy`, `firmware`), brak ponowień (`run_attempt` zawsze 1). 8 niepowodzeń `testy` i 7 `firmware` to prawdziwe błędy w commitach na gałęziach (np. 2.12 „diag”, 3.12 „Pakiet 3.12”, 4.12 „Pilne: nowy nadzor”), poprawiane następnym commitem.
- **Czas:** 2 minuty na przebieg jest świetnym wynikiem, ale lokalnie `tools/testy.py` trwa ok. 12 minut (import `pandas` i `exchange_calendars` w testach automatu, budowa symulatora; dominują import `pandas` w testach automatu i budowa symulatora w `tools/testy.py`), więc „po jednym przebiegu naraz” jest rozsądne.
- **Cache:** `testy.yml` nie ma `cache: pip` (`strona.yml` ma), każdy przebieg instaluje Pillow i `pipeline/requirements.txt` od zera. Oszczędność 15 do 30 s.
- **Brak limitów czasu:** `testy.yml` nie ma `timeout-minutes` (domyślnie 360 minut), `firmware.yml` ma 40, `strona.yml` 5 i 20, `proby.yml` 20. Zawieszony test (np. sieć w teście automatu) spaliłby 6 godzin. Brak `concurrency` z `cancel-in-progress`, więc po szybkich dwóch pushach starszy przebieg dobiega do końca.
- **Propozycja:** `timeout-minutes: 15` w `testy`, `cache: pip` w `testy`, `concurrency` z anulowaniem starszych przebiegów na tej samej gałęzi. Komentarze w `strona.yml:3-4` i `pipeline/okna_otwarcia.py:5` mówią „co 10 minut” (D2); to same komentarze.
- **Koszt:** mały. **Ryzyko:** niskie.

### T6. Historia git z podwójnymi commitami, wiele starych gałęzi

- **Dowód:** prawie każdy commit z 3 do 5.12 występuje dwa razy z różnymi skrótami (`e7255ce` i `e45321b`, `b8b2bb0` i `9ed7016`, `8c978b6` i `748fafc`, `d6ec2c1` i `3e983bf`, `8b4a3ef` i `e95f5df`, `a827e85` i `9a1570b` i inne), bo zmiany idą `cherry-pick` między `firmware` a `main`. `origin/main` (d5e7204) jest o 35 commitów za `origin/firmware` (8ae3e11). Lokalnie leży 24 gałęzie (`w3` do `w12`, `wydanie412`, `wydanie412b`, `pakiet-3-12` i inne); zdalnych jest 8 (`origin/dane`, `firmware`, `main`, `mapa-morze`, `mapa-noc`, `mapa-noc-po-morzu`, `proby`, `wydanie`).
- **Skutek:** każda zmiana uruchamia CI dwa razy (stąd 58 i 39 przebiegów `testy` na dwóch gałęziach), trudno stwierdzić, co jest w wydaniu, a `docs/00_stan.md` musi to opisywać słowami. Ryzyko konfliktu przy scalaniu dokumentów (te same pliki zmieniane na obu gałęziach).
- **Propozycja:** jedna gałąź robocza i `merge --ff-only` do `main` zamiast `cherry-pick` (lub nazwany znacznik wydania); lokalne gałęzie `w*` i `wydanie412*` skasować po sprawdzeniu, że są w `main` lub `firmware` (`git branch --merged`).
- **Koszt:** mały. **Ryzyko:** niskie, ale to praca na historii, więc dopiero po decyzji właściciela (w planie jest i tak czyszczenie historii na koniec projektu).

### T7. Martwy kod i koszt we flashu

- **Rzuty A/B/C/K/H mapy i stare style ISS:** już usunięte (`65d7d29` „warianty A/B/C usunięte”, `794d790` „rzut liniowy”, `de1059a` „ISS tylko magenta”). W `core/` nie ma po nich śladu; `docs/img/mapa_rzut_k4_k6.png`, `mapa_warianty_rzutu.png`, `mapa_k4_siatka_diagnoza.png` zostały w historii, nie w drzewie.
- **Nieużywane w kodzie produkcyjnym:** `daylightAt` (T2), stałe `kHeatMapX` (`core/screens/heat_screen.h:15`) i `kSupplyVolts` (`core/power_estimate.h:10`), nigdzie niewołane. Zero kosztu we flashu (stałe), ok. 100 bajtów (funkcja).
- **Zasoby w flashu** (`core/assets/*_gen.*`): mapy 12 miesięcy po 8192 bajty = 98 304 B plus mała paleta i światła (2048 B), Księżyc 96x96 = 9216 B, mapa i drogi F8 ok. 8192 B plus tablice linii (`f8_gen.cpp` 5 223 punktów), czcionki i symbole ok. 14 KB źródła. Razem rzędu 130 do 150 KB, **4 do 5% z 3,3 MB partycji aplikacji** (`firmware/partycje.csv`). Nic do odchudzania.
- **Skrypty narzędziowe:** `tools/mapy/{feat,biomes}.py` są wołane tylko według `tools/mapy/README.md` (kroki ręczne), bez testu; jeśli mapy nie będą generowane od nowa, można je zostawić jako dokumentację.
- **Plik `tools/podglad/swiezosc_podglad.py`:** nie jest wołany z żadnego miejsca w repozytorium (sprawdzone `grep`); do oceny, czy potrzebny.
- **Waga:** drobne. **Koszt:** mały. **Ryzyko:** niskie.

---

## 7. Dokumentacja

### D1. `CLAUDE.md` i inne dokumenty: stan nieaktualny

Poprawiłem w tej gałęzi (tylko fakty, commit w punkcie 8) i opisuję resztę.

| Gdzie | Było | Prawda | Stan |
|---|---|---|---|
| `CLAUDE.md` Etap 5 | „Na sprzęcie nieuruchomiony” | działa na tablicy od początku grudnia (`docs/00_stan.md`: wersja 9ed7016, Diagnostyka, 280 zapytań pilota) | poprawione |
| `CLAUDE.md` Sprzęt | „Następny: wgranie programu tablicy i Etap 6” | program wgrany, trwa Etap 6 | poprawione |
| `CLAUDE.md` pilot | „Na sprzęcie nieuruchomione” | działa (pomiary w `docs/11_odpornosc.md`) | poprawione |
| `CLAUDE.md` makiety z 29.11 | „teraz 78, 33 dla F5 i 15 dla F7” | 84 + 33 + 15 + 32 (F8) = 164, w tym 44 migawki | poprawione |
| `docs/01_ekrany.md:268` | pilot „na sprzęcie nieuruchomiony (zasilacza jeszcze nie ma)” | działa | poprawione |
| `README.md:7` | firmware „na sprzęcie nie był jeszcze uruchamiany” | działa | poprawione |
| `docs/04_symulator.md:78` | „wszystkie 78 przypadków czterech ekranów” | 84 | poprawione |
| `docs/06_decyzje.md` (pakiet 3.12, punkt Mapa) | „jeszcze niezrobiona” | zrobiona 3 do 5.12 (`tools/mapy/mapa_v2.py`) | poprawione |
| `docs/00_stan.md:7` | „Ostatnie wydanie na main: dbb889e … Instalator pokazuje dbb889e” | `origin/wydanie` ma commit „instalator d5e7204” (5.12 10:2x), `main` to d5e7204 | **do poprawy przez właściciela stanu** (nie zmieniałem: zależy, co właściciel wgrywa) |
| `CLAUDE.md` „Czeka na decyzję właściciela: zmiana ekranu zwykła czy z wygaszeniem” | nie ma śladu rozstrzygnięcia w `docs/06_decyzje.md`; w symulatorze jest przełącznik `wygaszenie` (`sim/web/index.html:168`), na tablicy `fadeMs` | do potwierdzenia, czy otwarte | niezmienione |
| `docs/01_ekrany.md:242` F8 | „firmware tylko się kompiluje, na sprzęcie nieuruchomione” | nie mam dowodu ani za, ani przeciw (00_stan o F8 milczy); jeśli F8 był na tablicy, zdanie jest nieaktualne | niezmienione, do potwierdzenia |
| `docs/11_odpornosc.md:198` | „Na sprzęcie nieuruchomione” (blok 14 dób) | dotyczy bloku sprzed pierwszych pomiarów | niezmienione |
| `docs/INSTRUKCJA.md` rozdział 12 | USB-C kontra micro-USB, zakres napięcia | **już poprawione** (`INSTRUKCJA.md:202` „micro-USB (nie USB-C)”, `:208` zakres 4,75 do 5,5 V, 5,33 V mieści się, zapas 0,17 V) | zgodne z `02_sprzet.md:11, 108` |

### D2. Odświeżanie danych: dokumenty mówią co 10 minut, jest co 5

- **Dowód:** odstępy między przebiegami `strona` z `workflow_dispatch` (95 z ostatnich 100 przebiegów, 5.12.2026 3:20 do 11:10 UTC): mediana 4,98 min, 75 odstępów po 5 min, 10 po 4, 8 po 6. Dokumenty: `docs/03_dane.md:24`, `docs/09_odswiezanie.md:3, 22, 104-105` (tam nawet „żeby trafić bliżej punktów, można ustawić budzenie co 5 minut”), `README.md:29` oraz komentarze w `.github/workflows/strona.yml:4` i `pipeline/okna_otwarcia.py:5`.
- **Skutek:** instrukcja naprawy (`docs/09_odswiezanie.md`) każe właścicielowi sprawdzać budzik z błędnym interwałem; przy diagnozie „dane starsze niż 45 minut” zły punkt odniesienia.
- **Poprawione w dokumentach** (03_dane, 09_odswiezanie, README). Zostają komentarze w `strona.yml:3-4` i `okna_otwarcia.py:5` (nie ruszałem plików kodu, to drobiazg dla właściciela tych plików).
- **Koszt:** zrobione. **Ryzyko:** brak.

### D3. Pozostałe sprzeczności i martwe odnośniki

- `docs/03_dane.md:122` tabela źródeł mówiła „NASDAQ, NIKKEI: FRED”, a sekcja `:224` i `pipeline/plan_zrodel.py:153-155` mówią Yahoo (od 4.12.2026): **poprawione** (wiersz opisuje teraz Yahoo z zapasem FRED). Wiersz `:33` (FRED „bez klucza brak SPX, NASDAQ, NIKKEI”) jest przy tym też nieaktualny (SPX i NASDAQ idą z Yahoo): zostawiony, bo to dziedzina audytu danych.
- `docs/03_dane.md:12` diagram: tablica „co 30 min”; od okien po otwarciu (`docs/09_odswiezanie.md:99-106`) pyta co 5 minut wokół terminów. Dopisać „(5 minut w oknach po otwarciu rynków)”.
- `docs/04_symulator.md` sekcja „Proponowana struktura repo” (`sun.*`, `assets_src/mapy/`, `.github/workflows/dane`) opisuje plan z briefu, nie stan. Zaznaczyć „historyczne” albo zaktualizować (rdzeń ma `astro.*`, `sky_view`, `sky_rating`, `remote`, `light`, `heat_data`, …).
- `docs/01_ekrany.md:115` wskazuje `assets/mapy/128x64/day_MM.png`: istnieje (`day_01..12.png`), więc zgodne.
- `START_TUTAJ.md` (103 linie) jest briefem z 29.11.2026 (np. „Sprzęt przyjdzie później niż kod”, „cztery ekrany”); `README.md` ma tyle samo linii, ale opisuje stan. Nowa rozmowa, która zacznie od `START_TUTAJ.md`, dostanie obraz sprzed tygodnia.
- `CLAUDE.md` odnosi się do `.github/workflows/symulator.yml` (nie ma; zastąpiony przez `strona.yml`, zdanie „zastąpił” jest historyczne, w porządku).
- **Waga:** drobne. **Koszt:** mały. **Ryzyko:** brak.

### D4. Plik `docs/08_dzienne_10y.md` jest wskazywany, ale nie ma go w repozytorium

- **Dowód:** odwołują się do niego `CLAUDE.md:21`, `docs/03_dane.md:63`, `docs/06_decyzje.md:31`, `docs/10_prywatne_repo.md:104`, `pipeline/plan_zrodel.py:4, 40`. `git ls-files docs/08*` jest puste, `git log --all -- docs/08_dzienne_10y.md` puste: plik istnieje tylko jako niezatwierdzony w głównym katalogu roboczym właściciela.
- **Skutek:** na GitHubie i w każdym nowym klonie odnośnik prowadzi donikąd, a to w tym pliku są podobno zakazy publikowania źródeł (`docs/10_prywatne_repo.md:104`: „Prywatne miejsce rozwiązuje tylko zakazy publikowania (`08_dzienne_10y.md`)”). Nowa rozmowa nie zna uzasadnienia, dlaczego pewne kraje są bez dziennych danych. (Zgodnie z zadaniem nie dodałem tego pliku.)
- **Propozycja:** decyzja właściciela: zatwierdzić plik (jeśli nie zawiera niczego, czego nie wolno publikować), albo przenieść treść do prywatnego repo i w dokumentach zostawić zdanie „szczegóły w prywatnym repo”.
- **Waga:** ważne. **Koszt:** mały. **Ryzyko:** średnie (dotyka zakazów publikacji, więc nie ruszać bez właściciela).

### D5. Czy nowa osoba z samych dokumentów zrozumie stan w 10 minut

**Dziś: raczej nie.** Powody: (1) `CLAUDE.md` (85 linii, 12,9 KB) w sekcji „Stan prac” miesza 25 punktów chronologicznych (etapy, decyzje, pomiary, historia) i część jest nieaktualna; (2) stan jest rozproszony w czterech miejscach (`CLAUDE.md`, `docs/00_stan.md`, `docs/06_decyzje.md`, `docs/01_ekrany.md` z akapitami „Stan:”), a każde z nich mówi coś trochę innego (D1); (3) brak jednego spisu: 16 plików w `docs/` o numeracji z dziurą (08), plus `etap0/`, `pilot2/`, `img/`; (4) `docs/01_ekrany.md` ma 411 linii z decyzjami z różnych dni obok specyfikacji; (5) `START_TUTAJ.md` konkuruje z `README.md`.

**Proponowany porządek** (nic nie przenosiłem):

1. `CLAUDE.md`: tylko zasady pracy, architektura, pułapki, „czego nie robić” i **10 linii stanu** z odesłaniem do `docs/00_stan.md`. Historię etapów (dziś 25 punktów) przenieść do `docs/00_stan.md` jako „Dziennik etapów” lub do `docs/archiwum/etapy.md`.
2. `docs/00_stan.md` jako jedyne miejsce na „co działa, co wgrane, co czeka”, z datą i skrótem commita na górze; wpis w czasie każdego wydania.
3. Nowy `docs/README.md` (spis, 15 linii): kolejność czytania w 10 minut: `README.md` (co to jest), `docs/00_stan.md` (stan), `CLAUDE.md` (zasady), `docs/01_ekrany.md` (wygląd), `docs/03_dane.md` i `docs/09_odswiezanie.md` (dane), `docs/INSTRUKCJA.md` (montaż), `docs/11_odpornosc.md` (pomiary na sprzęcie).
4. Do `docs/archiwum/`: `START_TUTAJ.md` (brief z 29.11), `docs/07_rozpoznanie.md` (Etap 0, `CLAUDE.md` każe go czytać, więc zostawić z nagłówkiem „stan: M1 do M9 załatwione”), `docs/etap0/`, `docs/pilot2/ocena.md` po zakończeniu Pilota 2.0, `docs/F5_niebo_geochron.md` i `docs/F8_warszawa.md` jako specyfikacje (zostają, ale w spisie jako „specyfikacje ekranów”).
5. `docs/01_ekrany.md`: oddzielić „specyfikację ekranu” od „dziennika decyzji z datą” (każdy ekran: tabela stałych + lista decyzji); dziś decyzje z 3, 4, 5.12 są dopisane na końcu pliku (linie 350 do 411).
6. Numeracja: dziura 08 zniknie po D4; nowe pliki numerować dalej (14, 15) albo nazwami.

- **Koszt:** średni (kilka godzin, głównie przenosiny). **Ryzyko:** niskie, ale dotyka `CLAUDE.md`, więc po rozmowie z właścicielem.

---

## 8. Co zmieniłem w repozytorium

Tylko dokumenty i dodatek w `docs/audyt/`, jeden commit lokalny na gałęzi `audyt-rdzen` (bez push): poprawki faktów w `CLAUDE.md`, `README.md`, `docs/01_ekrany.md`, `docs/03_dane.md`, `docs/04_symulator.md`, `docs/06_decyzje.md`, `docs/09_odswiezanie.md` (D1 do D3), ten raport i skrypt `docs/audyt/zgodnosc_wasm_natywny.mjs` (R1, nie podpięty do testów). Kodu tablicy nie zmieniałem. Jedyna zmiana w testach: `tests/test_pilot_siec.cpp`, jedna linia `CHECK(kMaxPinTries == 5 && kPinDigits == 6);` w teście `pilot_zle_pin_i_przerwa_po_pieciu_probach`, bo mutacja M09 (5 prób zmienione na 6) przeżyła (T1).

## 9. Pięć najważniejszych ustaleń

1. **R1: symulator rysuje inaczej niż tablica na mapie.** WASM kontra natywny: 72 z 84 klatek identycznych, 12 klatek mapy różni się o 120-129 diod (ślad ISS). Ścieżka ISS z SGP4 nie ma żadnego wzorca golden. Koszt naprawy: mały (dodać wzorzec z TLE).
2. **T1/M09: testy łapią 31 z 35 mutacji, ale PIN pilota miał tautologiczny test.** Naprawione. Zostaje luka w F8 z `accessDenied` (M32).
3. **R6/R7: kolor jako jedyny sygnał.** Kropka giełdy (`day_screen.cpp:139`), oceny nieba (`sky_screen.cpp:159,204,206,212`) i zielony/czerwony w zmianach odróżnia się tylko barwą (ΔE przy deuteranopii nawet 25). Szary `#7a7a7a` i sekundnik `#3a7fc0` mają tę samą luminancję. Propozycja: kształt lub znak oprócz koloru, `#24509a` dla słabego wzrostu w Heat. To zmiana wyglądu, decyzja właściciela.
4. **R2/R3/R4: symulator nie jest tablicą.** Symulator domyślnie 8 bitów, tablica 6 bitów z ditheringiem; symulator przyjmuje 10 z 25 poleceń pilota; Heat jest w pilocie, ale firmware nie ma parsera planszy i pokaże BRAK DANYCH. Ekran Heat nie ma żadnego wzorca (R5).
5. **D1/D2/D4: dokumenty nieaktualne.** Cron co 5 minut, nie 10 (poprawione w 7 plikach); `docs/00_stan.md:7` wskazuje stare wydanie; `docs/08_dzienne_10y.md` jest wskazywany z 5 miejsc, a nie ma go w repo. Nowa osoba nie zrozumie stanu w 10 minut bez `docs/README.md` (propozycja w D5).
