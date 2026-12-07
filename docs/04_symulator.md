# 04. Symulator ("wirtualny host") i struktura repo

## Cel

Strona w przeglądarce (również na telefonie), która pokazuje **dokładnie to, co wyświetli tablica**, piksel w piksel, bo używa tego samego kodu C++ co firmware. Służy do projektowania ekranów, zanim przyjdzie sprzęt, i do sprawdzania zmian przed wgraniem ich przez WiFi.

## Wymagania

1. **Ten sam rdzeń.** Rdzeń C++ kompilowany przez Emscripten do WebAssembly. Strona tylko pobiera bufor 128x64 RGB i rysuje go.
2. **Wygląd diod.** Każda dioda jako okrągła kropka na czarnym tle, ok. 8 px na diodę przy oglądaniu na komputerze, z lekką poświatą. Przełącznik "płasko/diody". Opcjonalnie podział na 4 panele (cienka linia) do wyłapania błędów kolejności.
3. **Sterowanie czasem.** Data i godzina do ustawienia (suwak, pola), przyspieszenie (x1, x60, x600), przycisk "teraz". Dzięki temu widać wszystkie fazy sesji, przejście dnia i nocy na mapie, zmiany miesięcy.
4. **Wybór ekranu** i podgląd harmonogramu (co tablica pokazałaby o danej porze, według planu doby z `01_ekrany.md`). Animacje (pasek, miasta co 4 s, licznik Voyagera) mają działać jak na tablicy.
5. **Dane:** prawdziwy `dane.json` z GitHub Pages, `mock/dane.json` albo plik wgrany ręcznie. Wyraźna etykieta, które dane są użyte.
6. **Jasność** (dzienna, nocna) jak w firmware.
7. **Licznik prądu i mocy na żywo**: szacunek z aktualnej klatki (wzór w `02_sprzet.md`), z ostrzeżeniem powyżej ustalonego progu (np. 3,5 A). To bezpiecznik dla projektowania ekranów. Domyślnie działa ogranicznik jak na tablicy (klatki ponad 3,5 A są przyciemniane); po odznaczeniu widać klatkę bez niego i ostrzeżenie.
8. **Zrzut PNG** klatki (do porównań i do pokazania mi).
9. **Responsywność:** na telefonie tablica na całą szerokość, sterowanie pod spodem.
10. Hosting: GitHub Pages w tym samym repo, automatyczny deploy przy każdym pushu na main.

## Proponowana struktura repo

```
/
├─ CLAUDE.md                  ustalenia projektu dla kolejnych sesji
├─ README.md                  co to jest, linki (symulator, dane)
├─ core/                      C++17, zero zależności od Arduino
│   ├─ framebuffer.*          bufor 128x64 RGB888 + prymitywy
│   ├─ fonts/                 czcionki bitmapowe (GFXfont)
│   ├─ assets/                mapy 128x64 jako tablice (generowane skryptem z PNG)
│   ├─ data_model.*           struktury + parser dane.json
│   ├─ market_clock.*         fazy sesji z przedziałów UTC
│   ├─ sun.*                  deklinacja, punkt podsłoneczny, dzień/zmierzch/noc
│   ├─ screens/               dzien, mapa, niebo (Księżyc), uklad (Układ Słoneczny)
│   ├─ astro.*                Słońce, Księżyc, planety (Kepler JPL), SGP4, Voyager
│   ├─ scheduler.*            co pokazać o danej porze, jasność
│   └─ power_estimate.*       szacunek prądu z klatki
├─ firmware/                  PlatformIO, ESP32-S3: HUB75, WiFi, NTP, OTA, portal ustawień, test paneli, instalator
├─ sim/                       Emscripten + strona HTML/JS (canvas)
├─ tests/                     testy rdzenia (natywnie) + golden PNG ekranów
├─ pipeline/                  Python: pobieranie, walidacja, dane.json
├─ .github/workflows/         dane (cron), build symulatora + deploy Pages, testy
├─ mock/dane.json
├─ assets_src/mapy/           PNG z tego pakietu + skrypty generujące
└─ docs/                      ten pakiet + INSTRUKCJA.md
```

## Testy

- Testy jednostkowe rdzenia natywnie (fazy sesji na granicach godzin, zmiany czasu w USA i UE, święta, obliczenia Słońca dla kilku znanych dat, formatowanie liczb).
- **Golden PNG z makiet:** wzorce generuje `tools/podglad/render_png.py` prosto z zatwierdzonych makiet (`design/finalna/*.dc.html`), z zamrożonym czasem i tymi samymi danymi przykładowymi. Rdzeń C++ zasilony tymi samymi danymi (mock) ma dać **identyczne piksele** (dopuszczalna różnica: pojedyncze diody na granicy zmierzchu i krawędzi tarczy Księżyca z powodu zaokrągleń float, do ustalenia progu). Zestaw momentów: dzień 08:45/15:42/16:55/17:02/21:30 z każdym stanem danych, mapa styczeń/kwiecień/lipiec/listopad o 03:00, 12:00, 21:00, Księżyc dla kilku faz i scenariuszy pogody, Układ dziś/+6 mies./+5 lat. Zmiana wyglądu wymaga świadomej aktualizacji wzorca.
- CI: build firmware (bez wgrywania), testy rdzenia, walidacja schematu JSON, build symulatora.

### Porównanie z wzorcami (Etap 3)

- `tests/test_ekrany.cpp` rysuje wszystkie 78 przypadków czterech ekranów i porównuje dioda po diodzie. Dane z liczb makiet tworzy `tests/gen/ekrany.js`. Obie wersje obok siebie: `build/ekrany.png`.
- `tests/test_swieta.cpp` robi to samo dla 33 przypadków ekranu świątecznego (niebo z kodu makiety, `tests/gen/swieta.js`) i sprawdza astronomię rdzenia oraz zachowania z punktu 14 `F5_niebo_geochron.md`.
- `tests/test_mandelbrot.cpp` porównuje 15 przypadków Mandelbrota z makietą liczoną w float (`tools/podglad/makieta_f7.js`) i sprawdza podział na dwa rdzenie, postój oraz kolejność miejsc.
- `tests/test_f8.cpp` porównuje 32 przypadki Warszawy z makietą (`tools/podglad/makieta_f8.js`), `tests/test_f8_ruch.cpp` sprawdza model samolotów na nagraniu i `oczekiwane.json`, `tests/test_f8_siec.cpp` zasady zapytań firmware. Symulator nie pobiera samolotów na żywo (CORS i CSP): odtwarza nagrania z `tests/f8`.
- `tests/test_pilot.cpp` sprawdza polecenia pilota w rdzeniu (nadpisanie planu na czas i do odwołania, następny i poprzedni, jasność, wygaszenie, paleta, próba F8), `tests/test_pilot_siec.cpp` parowanie PIN-em, ciasteczka i adresy. Symulator ma te same polecenia w kontrolkach i przycisk "Steruj tablicą" (przejście na `http://tablica.local`).
- Próg: 0 różnych diod. Gdyby inny kompilator dawał różnice na granicy zmierzchu albo krawędzi tarczy Księżyca, próg ustawiamy świadomie w teście.
- Wzorce mapy zawierają uproszczoną orbitę ISS z makiety, więc test podaje ją mapie zamiast SGP4. SGP4 sprawdzają osobne testy na opublikowanych przykładach.

## Uwagi praktyczne

- Emscripten w GitHub Actions: gotowa akcja `mymindstorm/setup-emsdk` albo kontener. Wynik (`.wasm` + `.js` + `index.html`) publikować na Pages razem z `dane.json` (albo osobna gałąź `gh-pages`).
- Rdzeń nie może używać `millis()` ani funkcji Arduino. Czas i dane wchodzą parametrami (`render(frame, now_utc, data, settings)`), dzięki czemu symulator może "przewijać czas".
- Te same czcionki i mapy w obu buildach. Mapy konwertować skryptem z `assets_src/` do nagłówków C++ (RGB565 dla firmware, RGB888 albo RGB565 w symulatorze; ważne, żeby wynik w symulatorze odpowiadał temu, co pokaże panel przy danej głębi koloru).
- Opcjonalnie: natywny podgląd na Windows (SDL2) do szybkiej pracy, jeśli Emscripten będzie wolny w iteracji.

## Pilot w symulatorze i nowe ekrany (6.12.2026)

- Adres: `.../tablica-led/pilot/` (obok strony symulatora; podgląd prób: `.../proby/pilot/`). To te same pliki `firmware/pilot/` co na tablicy (`pilot.js` i `pilot.css` kopiowane bez zmian, `index.html` z kilkoma podmienionymi adresami, `tools/buduj_symulator.py`, funkcja `kopiuj_pilota`). Zamiast tablicy odpowiada przejściówka `sim/web/pilot_adapter.js`, która podmienia `fetch` dla `/api/...`.
- Stan (`/api/stan`) składa ten sam kod co w firmware (`firmware/logika/pilot.cpp`, dołączony do WASM), polecenia (`/api/polecenie`) rozbiera `fw::commandFromArgs` i wykonuje `core/remote`, kafle i ich dostępność to tabela `core/screen_choice` (`wyborDost`). W JS nie ma listy ekranów do rysowania ani planu. Eksporty: `tl_pilot_command`, `tl_pilot_status`, `tl_choice_timed`, `tl_choice_id` w `sim/api.cpp`.
- W symulatorze nie ma parowania PIN-em ani diagnostyki sprzętu (pola zerowe, wersja "symulator"). Stan nie przeżywa odświeżenia strony.
- Na głównej stronie lista "Pokazywany ekran" też pochodzi z tabeli rdzenia (wiersze bez danych wyszarzone z powodem), a "Jak długo" to 15 min, 1 h, 3 h albo na stałe. Wzornik diod zostaje osobną pozycją (nie ma go w tabeli).
- Dane (`sim/web/zrodla.js`): z tokenem w tej przeglądarce `dane.json`, `spolki.json` (`?ref=spolki`) i `kalendarz.json` z prywatnego repo (te same adresy co firmware, token tylko w nagłówku Authorization, ten sam wpis w pamięci przeglądarki co na stronie symulatora); bez tokenu publikowane `dane.json` i `kalendarz.json` (dane publiczne), a reszta z przykładowych plików w `mock/`. Baner nad pilotem i zdanie w sekcji Dane mówią wprost, co jest mockiem. Wygląd na iPhonie Safari i Emscripten w CI: niesprawdzone.
- `mock/heatmapy.json` to ZMYSLONY przykład (`"mock": true`): układ kafelków z automatu, zmiany dzienne wyliczone deterministycznie z nazw (`tools/mock/heat_mock.py`), bez prawdziwych kursów. Prawdziwych heat map w symulatorze nie ma, dopóki pipeline ich nie publikuje.
- Odświeżenie strony działa jak restart tablicy: wybór "na stałe" wraca (localStorage `tablica-led-wybor`, tekst `1:identyfikator` jak w NVS, bez F8), tryby 15 min, 1 h, 3 h znikają. Test: `tests/sim/dymny.mjs`. Ze strony głównej usunięto Poprzedni, Następny i Próbę F8 (jak w pilocie).
- Zrzuty (390 px, tylko mock): `docs/img/sim_pilot_kalendarz_tydzien_1h.jpg`, `docs/img/sim_pilot_wig20.jpg`, `docs/img/sim_strona_kalendarz_miesiac.jpg`.
