# F8. Warszawa z samolotami na żywo (specyfikacja do zaprogramowania)

Opracowanie: 01.12.2026, na podstawie makiety `design/finalna/F8_Warszawa.dc.html`, nagrania prawdziwego ruchu nad Okęciem i sprawdzenia źródeł danych tego samego dnia. Decyzje właściciela z 01.12.2026: **tylko darmowe źródła, bez własnego odbiornika, na razie poza planem doby, informacje mają być rzetelne, sprzęt nie może być przeciążony.**

## 0. Najważniejsze w skrócie

- Mapa Warszawy jest stała, wgrana do flasha. Samoloty przychodzą na żywo z **adsb.fi**: jedno zapytanie co 10 s, tylko gdy F8 jest na ekranie.
- Trasy (skąd, dokąd) bierzemy z **adsbdb**, ale miasto pokazujemy tylko wtedy, gdy trasa zgadza się z tym, co samolot robi nad Okęciem. Inaczej pokazujemy sam znak wywoławczy.
- Logika samolotów (filtry, przesuwanie między odczytami, rozpoznanie startu i lądowania, napisy) idzie do **rdzenia C++** i jest testowana na nagraniu. Firmware tylko pobiera i parsuje odpowiedź.
- Symulator na GitHub Pages **nie może** pobierać adsb.fi na żywo, bo serwer nie zezwala na zapytania z innych stron (CORS, sprawdzone). W symulatorze F8 odtwarza nagrania.
- Dwa świadome wyjątki od zasad architektury (CLAUDE.md), zatwierdzone przez właściciela razem z tym zadaniem: (1) tablica pobiera poza `dane.json` także adsb.fi i adsbdb, (2) WiFi jest włączone przez cały czas pokazu F8. Dopisz je do `docs/06_decyzje.md`.

## 1. Etapy pracy

| Etap | Co | Gotowe, gdy |
|---|---|---|
| F8.1 | Mapa i życie miasta w rdzeniu (bez samolotów): teren, ulice, Wisła, mosty, tory, pory dnia, auta, pociągi, odblaski, światła nocne, pogoda, zegar | wzorce golden z makiety identyczne co do diody (pory: świt, dzień, zmierzch, noc; kilka chwil animacji) |
| F8.2 | Model ruchu lotniczego w rdzeniu (punkt 5) i rysowanie samolotów oraz napisów | testy na nagraniu dają wyniki z `tests/f8/oczekiwane.json`, wzorce golden klatek z makiety w trybie `nagranie 01.12` |
| F8.3 | Symulator: F8 do wyboru, odtwarzanie nagrań, wybór nagrania | strona pokazuje nagranie w pętli, zegar ekranu pokazuje godzinę nagrania |
| F8.4 | Firmware: zadanie pobierające, parsowanie adsb.fi v3, trasy z adsbdb, współdzielenie WiFi, ograniczenia z punktu 7 | kompiluje się w workflow; na sprzęcie dopiero w Etapie 6 |
| F8.5 | Narzędzie do nagrań (`tools/f8/nagraj.py`), dokumentacja, podpisy źródeł | nowe nagranie robi się jednym poleceniem |

F8 nie wchodzi do planu doby (decyzja 01.12). Na tablicy: ustawienie `f8Enabled` (domyślnie wyłączone) i w portalu przycisk "pokaż F8 przez 5 min" do prób w Etapie 6. Miejsce w planie wybierze właściciel później.

## 2. Wygląd (z makiety, piksel w piksel)

Wzorzec: `design/finalna/F8_Warszawa.dc.html` (cała logika w `renderVals()`, dane mapy w stałych `MAPA`, `LM`, `DROGI`, `TORY`, `RWY`, palety w `PORY`). Przenosimy logikę 1:1, nie projektujemy od nowa.

- Kadr 128x64, 1 dioda = 240 m, środek 52,215 N 21,025 E (ok. 31x15 km, od Bemowa po Wawer, na dole Okęcie).
- Rzut (z makiety): `x = 63.5 + (lon - 21.025) * 284.2`, `y = 31.5 + (52.215 - lat) * 460.7`. Sprawdzone na nagraniu: dobieg SEH4WA po przyziemieniu leży na linii pasa 11/29 z makiety z błędem ok. 0,4 diody.
- Pory dnia z wysokości Słońca nad Warszawą: powyżej 6° dzień, poniżej -8° noc, pomiędzy świt (przed południem) albo zmierzch. Rdzeń ma już Słońce.
- Kolory pod daltonizm właściciela (01.12.2026): rodzaje terenu różnią się jasnością, odcienie tylko z osi niebieski-żółty, faktura z bloków 2x2. Nie zmieniać na czerwony/zielony.
- Samoloty: krzyżyk 3x3 z białym środkiem w czarnej obwódce. Odlot turkusowy `#38d8ff`, przylot bursztynowy `#ffb000` (w nocy `#ffd23f`), przelot bez kolorowych ramion (smuga kondensacyjna w dzień), kołowanie jedna przygaszona dioda `#d8d8e0`. W nocy środek miga na czerwono `#ff3020`.
- Ślad: linia przez 3 poprzednie odczyty, coraz słabsza (makieta, tryb nagranie).
- Napisy w lewym górnym rogu, do 2 naraz (y1 i y8), F3 na czarnej podkładce: odlot `LOT1JN →` + miasto, przylot `LOT4KK ←` + miasto. Bez potwierdzonego miasta sam znak i strzałka, a podkładka jest węższa. Zapalają się z mignięciem (pierwsze 1,2 s), gasną między 10 a 12 s. Samolot z napisu ma pulsującą obwódkę w kolorze napisu.
- Prawy górny róg: ikona pogody i temperatura z `dane.json` (jak inne ekrany). Prawy dolny: zegar `HH:MM:SS`, sekundy przyciemnione.
- **Znacznik domu** (pulsująca ramka 3x3): pozycja z ustawień tablicy (portal), nie z kodu. W publicznym repo nie wpisujemy adresu ani współrzędnych domu. W makiecie z pakietu to prop `dom` ("x,y"), pusty = bez znacznika; w testach golden użyj neutralnej pozycji testowej.
- Prąd (model z `power_estimate`, 100% jasności, policzony na makiecie): dzień 3,7 A, świt i zmierzch 2,9 A, noc 2,7 A. Ogranicznik 3,5 A przygasi dzień do ok. 94%. Przy jasności z planu doby to dużo mniej. Do potwierdzenia miernikiem.

## 3. Źródła danych (sprawdzone 01.12.2026)

### Samoloty: adsb.fi (główne)

- `GET https://opendata.adsb.fi/api/v3/lat/52.215/lon/21.025/dist/12`
- **v3, nie v2.** Ścieżka `/v2/lat/.../dist/...` jest oficjalnie przestarzała (README adsb.fi każe używać v3). Moje nagranie było jeszcze z v2; pola samolotów są te same, zmienia się opakowanie.
- Odpowiedź v3: `{"ac":[...], "msg":"No error", "now": <ms UTC>, "total": n, "ctime": <ms>, "ptime": <ms>}`. W v2 lista nazywała się `aircraft`.
- Promień 12 NM: kadr ma półprzekątną ok. 9,2 NM, zapas na samoloty wlatujące w kadr i na podejścia.
- Rozmiar w południe: 13 samolotów, ok. 5 KB bez kompresji, odpowiedź w ok. 50 ms. Przy dużym ruchu szacuję 20-40 samolotów, 10-20 KB.
- Serwer umie gzip (`content-encoding: gzip`, gdy klient o to prosi). **Na tablicy nie prosimy o gzip** (`esp_http_client` nie rozpakowuje sam): 10-20 KB co 10 s to mało.
- Warunki: limit 1 zapytanie na sekundę na publiczne punkty. Tylko użytek osobisty, niekomercyjny. Trzeba podać adsb.fi jako źródło z linkiem do strony głównej. Bez gwarancji, mogą wyłączyć dostęp. Odpowiedzi 400, 401, 403, 404, 429 liczą się do czasowej blokady IP, więc **błędy nie mogą powodować szybkich powtórek**.
- Nasze użycie: 1 zapytanie na 10 s, czyli 10% limitu, tylko w czasie pokazu F8.

Pola, których używamy (reszta pomijana bez kopiowania):

| Pole | Znaczenie | Uwagi z nagrania |
|---|---|---|
| `hex` | adres Mode-S | klucz samolotu |
| `flight` | znak wywoławczy | ma spacje na końcu, przyciąć; bywa pusty, wtedy hex wielkimi literami |
| `type` | źródło pozycji | `adsb_icao_nt` to pojazdy lotniskowe (TXLU01-05) |
| `category` | kategoria emitera | `C0`-`C3` pojazdy i przeszkody |
| `lat`, `lon` | pozycja | |
| `alt_baro` | wysokość ciśnieniowa, ft | liczba albo napis `"ground"`. **Nie ufać jej nisko**: 01.12 samolot na ziemi miał -225 ft (wysokie ciśnienie) |
| `gs` | prędkość nad ziemią, kt | bywa brak (pojazdy, część MLAT) |
| `track` | kurs, ° | gdy brak, `calc_track` |
| `baro_rate` | prędkość pionowa, ft/min | gdy brak, `geom_rate` |
| `seen_pos` | wiek pozycji, s | |

### Samoloty: zapas

- airplanes.live: `GET https://api.airplanes.live/v2/point/{lat}/{lon}/{nm}`, 1 zapytanie/s, użytek niekomercyjny, bez gwarancji. Format zgodny z ADSBexchange v2. Tylko gdy adsb.fi nie odpowiada przez 3 próby z rzędu.
- adsb.lol: limity "dynamiczne", zapowiedziane klucze tylko dla nadających stacji. Nie używać.
- OpenSky: 400 zapytań na dobę bez konta, za mało. Nie używać.

### Trasy: adsbdb

- `GET https://api.adsbdb.com/v0/callsign/{ZNAK}`: `response.flightroute.origin.icao_code`, `destination.icao_code`, `municipality`. Nieznany znak: 404.
- Limitów nie podają. Pytamy oszczędnie (punkt 7).
- **Warunek:** dane tras (autorzy D. Taylor, J. Mason) nie mogą być kopiowane, publikowane ani wcielane do innych baz bez zgody. Dlatego: trasy tylko w RAM tablicy, nigdy w repo ani w `dane.json`. W testach jawny mock (`tests/f8/trasy_mock.json`).
- Baza bywa nieaktualna. Z 9 sprawdzonych znaków 2 miały trasę sprzeczną z ruchem nad Okęciem. Dlatego reguła z punktu 5.6. Przykłady tras w repo (`tests/f8/trasy_mock.json`, makieta) są zmyślone.
- Pole `callsign_iata` (np. `LO4KK`) to przepisany znak, a nie numer rejsu. Na tablicy pokazujemy znak tak, jak nadaje go samolot.
- hexdb.io ma podobne trasy, ale nie sprawdziłem warunków. Bez sprawdzenia nie używać.

### Miasta

- `tools/f8/lotniska_pl.csv`: ok. 190 lotnisk, kod ICAO → polska nazwa bez polskich znaków (LONDYN, MEDIOLAN, KOPENHAGA). Wygenerować z niego tablicę w rdzeniu.
- Kod spoza słownika: `municipality` z adsbdb wielkimi literami, bez znaków diakrytycznych, najwyżej 14 znaków. To prawdziwa nazwa, tylko angielska.
- Szerokość: pierwszy napis (y1) musi skończyć się przed ramką pogody (ok. x 105 przy temperaturze `-2°`). Przy 6-znakowym znaku to ok. 18 znaków F3 na miasto; ustawiamy bezpieczne 14.

### Symulator i CORS (sprawdzone z prawdziwej strony)

- Ze strony `aoszczepalski.github.io` blokuje wszystko już CSP strony (`connect-src 'self' https://api.github.com`).
- Z obcej strony (example.com) przechodzi tylko adsbdb. adsb.fi, airplanes.live, adsb.lol i hexdb.io są blokowane przez CORS.
- Wniosek: w symulatorze tylko nagrania. Żadnych serwerów pośredniczących (proxy) dla obejścia.

## 4. Nagranie 01.12.2026 (dane testowe)

`tests/f8/nagranie_2026-12-01_1415.json`: 80 odczytów co 10 s, 14:15-14:28 CET, promień 10 NM (v2). Pojazdy TXLU wycięte przy zapisie (316 wierszy). Format opisany w pliku.

Co się w nim dzieje:
- **DLH7KJ (A319) startuje z pasa 15**: na ziemi do odczytu 3, w odczycie 4 rozbieg (-200 ft, 87 kt, transponder już w trybie lotu), od 5 wznosi się 2000-2700 ft/min.
- **SEH4WA (A20N) ląduje na pasie 11**: podejście od odczytu 58 (2425 ft), przyziemienie ok. odczytu 75-76, `ground` od 78.
- LOT66 (B789) na podejściu do 11 od odczytu 73 (nagranie kończy się przed lądowaniem).
- LOT2NU odlatuje (już na 2600 ft w pierwszym odczycie).
- Awionetki (SPCFA, SPGBR, SPACS, SPKOG, SEEOT) krążą nad Bielanami, SPCFA i SPGBR lądują w Babicach. **Nie mogą być pokazane jako odlot ani przylot Okęcia.**
- Śmieci: SPCFA z prędkością 894-950 kt (błąd MLAT) w odczytach 25-29, pozycje sprzed 40-60 s, pojazdy lotniskowe.

`tests/f8/oczekiwane.json`: co rysuje makieta w trybie nagrania (rodzaj każdego samolotu w czasie, napisy od-do). Najważniejsze:
- napis `DLH7KJ →` **bez miasta** (trasa z bazy odrzucona) od 50,5 do 61,5 s,
- napis `SEH4WA ← TESTOWO` (miasto zmyślone na potrzeby testu) od 749,5 do 759,5 s (8 s przed progiem pasa 11 do 4 s po nim),
- żadna awionetka nigdy jako odlot ani przylot.

## 5. Model ruchu lotniczego (rdzeń, przenośny C++)

Wzorzec: funkcja `zNagrania()` w makiecie. Wejście do rdzenia: lista ostatnich odczytów (bufor pierścieniowy 4 odczytów, do 64 samolotów w każdym) z czasem odbioru, trasy z pamięci podręcznej i słownik miast. Wyjście: lista samolotów do narysowania i napisy. Czas wchodzi parametrem, jak wszędzie.

### 5.1 Filtry rzetelności (odrzucamy cały odczyt samolotu)

1. `type == "adsb_icao_nt"` albo kategoria zaczynająca się od `C`.
2. Na ziemi (`alt_baro == "ground"`) i `gs <= 3` kt (stoi).
3. W powietrzu bez `gs` (nie wiadomo, dokąd leci).
4. `gs > 600` kt (niemożliwe nisko nad miastem).
5. `seen_pos > 30` s.
6. Skok: pozycja dalej niż 3 km od tej, którą przewiduje poprzedni odczyt (poprzednia pozycja przesunięta o prędkość i kurs przez czas między odczytami).

### 5.2 Ruch między odczytami

- Pozycja wyświetlana = ostatnia pozycja przesunięta po kursie z prędkością `gs` o wiek pozycji (`seen_pos` + czas od odbioru), **najwyżej 20 s**. Potem samolot gaśnie przez 10 s zamiast lecieć na zgadywanej pozycji.
- Przelicznik: 1 kt = 0,5144 m/s; 1° szerokości = 111 250 m; 1° długości na tej szerokości = 68 200 m.
- Propozycja ponad makietę (do pokazania właścicielowi przez `odstepstwa.js`): gdy przyjdzie nowy odczyt, przez 1,5 s płynnie przesuwaj od pozycji wyświetlanej do nowej, żeby nie było skoku o 1-2 diody na zakrętach.

### 5.3 Rodzaj samolotu

Kolejność sprawdzania:
1. `ground` → **kołowanie**.
2. Nie opada (`baro_rate >= -200`), niżej niż 500 ft, `gs > 40` kt, bliżej niż 4 km od Okęcia → **odlot** (rozbieg z transponderem w trybie lotu).
3. Wznosi się (`baro_rate > 300`), niżej niż 6000 ft, bliżej niż 20 km od Okęcia, kurs od lotniska (±70°) i **wystartował z Okęcia** (5.4) → **odlot**.
4. Opada (`baro_rate < -200`), niżej niż 6000 ft i **jest na podejściu** (5.5) → **przylot**.
5. Inaczej → **przelot**.

Punkt odniesienia lotniska (ARP): 52,1657 N 20,9671 E. Odległość w km: `hypot(dlat * 111.25, dlon * 68.2)`.

### 5.4 Wystartował z Okęcia (1 bit na samolot)

Ustaw, gdy w którymkolwiek odczycie tego samolotu:
- był na ziemi bliżej niż 4 km od ARP, albo
- był niżej niż 1500 ft, wznosił się (`> 300` ft/min) i był bliżej niż 5 km, albo
- w pierwszym odczycie, w którym go widać, był niżej niż 5000 ft, wznosił się, był bliżej niż 15 km i leciał od lotniska (±60°).

Bez tego Cessna wznosząca się nad Bielanami wyglądała jak odlot z Okęcia.

### 5.5 Podejście do pasa i czas do progu

Progi z makiety (`RWY`, w diodach): 11 [41.75, 52.17], 29 [50.46, 56.15], 15 [44.36, 48.88], 33 [51.62, 62.41]. Pary: 11↔29, 15↔33. Kierunek lądowania na pas N: od progu N w stronę progu przeciwnego, kurs liczony w diodach `atan2(dx, -dy)` (11: ok. 115°).

Samolot w pozycji wyświetlanej (x, y) jest na podejściu do pasa N, gdy jednocześnie:
- kurs różni się od kursu pasa najwyżej o 20°,
- odległość w bok od osi pasa najwyżej 2,5 diody (600 m),
- odległość wzdłuż osi do progu od -12 do 70 diod (do ok. 17 km przed progiem i krótko za nim),
- nie jest dużo pod ścieżką 3°: `alt_baro >= wzdluz * 20.6 - 300` (ft; dla `ground` warunek pomijamy).

Czas do progu: `wzdluz * 240 / (gs * 0.5144)` s. Ostatni warunek odrzuca awionetkę, która 12 km na północ leciała akurat wzdłuż przedłużenia pasa 15 na 475 ft.

### 5.6 Napisy

- **Odlot:** od pierwszego odczytu, w którym samolot jest w powietrzu, niżej niż 2500 ft, wznosi się, jest bliżej niż 8 km i leci od lotniska. Wiek napisu liczony od tego odczytu (cofamy się po buforze, dopóki warunek był spełniony). Pokazujemy, dopóki wiek < 12 s.
- **Przylot:** gdy czas do progu jest między 8 a -4 s, wiek napisu = 8 - czas do progu. Działa też na dobiegu po przyziemieniu (`ground` i `gs > 40`, kurs wciąż wzdłuż pasa).
- Gdy napisów jest więcej niż 2, pokazujemy 2 najmłodsze.
- **Miasto (reguła EPWA):** odlot: trasa ma EPWA jako start, pokazujemy cel. Przylot: trasa ma EPWA jako cel, pokazujemy start. W każdym innym przypadku (brak trasy, EPWA po złej stronie, EPWA w ogóle nie ma) sam znak i strzałka. **Nigdy nie zgadujemy.**

### 5.7 Testy rdzenia

- Na nagraniu z pakietu: rodzaje i napisy jak w `oczekiwane.json` (próbkowanie co 1 s, trasy z `trasy_mock.json`).
- Osobno: każdy filtr z 5.1, gaśnięcie po 20 s, odrzucona trasa DLH7KJ i WZZ4109, napis bez miasta, słownik i zapas `municipality`, ograniczenie do 2 napisów, 64 samolotów i 14 znaków miasta.
- Wzorce golden klatek: makieta w trybie `nagranie 01.12`, np. t = 55, 61, 690, 749, 753, 757 s, pory dzień i noc.

## 6. Firmware

### 6.1 Zadanie "samoloty"

- Osobne zadanie FreeRTOS na rdzeniu 0 (jak `fetchTask`), stos ok. 12 KB. Działa tylko, gdy ekran F8 jest widoczny albo zaczyna się za mniej niż 20 s (żeby pierwsze samoloty były od razu).
- Pętla: zapytanie, parsowanie, przekazanie odczytu do rdzenia pod muteksem, przerwa do pełnych 10 s od początku poprzedniego zapytania. **Nigdy częściej niż co 10 s**, także po błędzie.
- Jedno połączenie HTTPS utrzymywane między zapytaniami (`esp_http_client` bez `cleanup` między `perform`, `keep_alive_enable`), weryfikacja certyfikatu przez `esp_crt_bundle_attach` jak w `siec.cpp`. Po zakończeniu F8 zamknąć połączenie.
- Nagłówki: `User-Agent: tablica-led-esp32` (bez danych właściciela), bez `Accept-Encoding: gzip`.
- Timeout 8 s. Odpowiedź większa niż 64 KB: przerwać i traktować jako błąd.
- Parsowanie strumieniowe `JsonReader` z rdzenia (nie buduje drzewa), tylko pola z tabeli w punkcie 3, od razu do stałej tablicy 64 rekordów. Gdy samolotów jest więcej, bierzemy 64 najbliższe (`dst`).
- Błędy: 429 albo 5xx → następne zapytanie po 30 s, potem 60, 120, najwyżej 600 s. 403 → koniec zapytań do końca tego pokazu F8 (możliwa blokada IP, nie pogarszać). 3 kolejne błędy sieci → zapas airplanes.live na resztę pokazu.
- Bez danych: samoloty po prostu gasną (punkt 5.2), mapa działa dalej. Propozycja dla właściciela: mała szara kropka błędu, jak na F1.

### 6.2 Trasy

- Pytamy adsbdb tylko o samoloty, które mogą dostać napis: kołujące na Okęciu (`ground`, `gs > 3`), na podejściu (5.5, czas do progu < 180 s), w rozbiegu i świeżo po starcie.
- Pytamy z wyprzedzeniem: przylot ma 1-3 min podejścia, odlot kołuje kilka minut, więc miasto jest znane, zanim pojawi się napis.
- Najwyżej 1 zapytanie na 3 s, najwyżej 40 na godzinę pokazu. Osobne połączenie, ale **nigdy dwa TLS naraz** z tego zadania (szczyt pamięci jak przy `dane.json`).
- Pamięć podręczna w RAM: 128 znaków, ważność 6 h, wynik 404 też zapamiętany ("brak"). **Zero zapisów do flasha.**

### 6.3 WiFi

- Dziś WiFi jest włączane tylko na czas pobierania `dane.json`, a `fetchTask` wyłącza je po każdym pobraniu. F8 potrzebuje WiFi przez cały pokaz.
- Zrób jednego właściciela WiFi z licznikiem użytkowników: `wifiAcquire()` / `wifiRelease()`. Wyłącza się dopiero, gdy nikt go nie potrzebuje.
- Pobieranie `dane.json` i zapytania o samoloty serializuj muteksem: nigdy dwie sesje TLS naraz.
- Moc nadawania jak w `02_sprzet.md` (np. 8,5 dBm), jeśli w Etapie 6 wyjdą zakłócenia.

### 6.4 Rysowanie

- Warstwa mapy dla bieżącej pory liczona raz przy zmianie pory i trzymana w PSRAM (24 KB). W każdej klatce: kopia warstwy, auta, pociągi, odblaski, okna, samoloty, napisy, zegar.
- Odświeżanie: 10 klatek/s jak inne ekrany (makieta odświeża 6-7 razy na sekundę).
- Ogranicznik prądu jak dla każdej klatki.

## 7. Bezpieczeństwo sprzętu ("nie zajechać płytki")

| Zasób | Obciążenie przez F8 | Zabezpieczenie |
|---|---|---|
| Sieć | 1 zapytanie na 10 s, 5-20 KB, ok. 0,5-2 KB/s, do ok. 7 MB na godzinę pokazu | stały odstęp, wykładnicze wydłużanie po błędach, nic nie leci szybciej |
| Limity serwerów | 10% limitu adsb.fi, adsbdb kilkadziesiąt zapytań na godzinę | 403 kończy zapytania do końca pokazu |
| Pamięć wewnętrzna | jedna sesja TLS (rzędu 40 KB, zmierzyć), tyle samo co dziś przy `dane.json` | nigdy dwie sesje naraz; mierzyć `heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)`; nowe połączenie tylko przy bieżącej wolnej pamięci co najmniej 36 KB i największym bloku co najmniej 20 KB (audyt C-01), inaczej czekać i zapisać to w dzienniku |
| PSRAM | odpowiedź do 64 KB, warstwa mapy 24 KB, stałe tablice samolotów i tras | brak przydzielania w każdej klatce |
| Flash | zero zapisów w czasie pokazu | trasy tylko w RAM |
| CPU | parsowanie kilku KB co 10 s (milisekundy), rysowanie: kopia warstwy i kilkaset diod | |
| Panele i zasilacz | dzień 3,7 A przy 100%, ogranicznik 3,5 A | jak każdy ekran |
| Radio i panele | WiFi przez cały pokaz, a biblioteka ostrzega przed zakłóceniami na płytkach S3 | sprawdzić w Etapie 6: miganie paneli, zrywanie WiFi, przy problemach niższy `i2sspeed` i mniejsza moc nadawania |
| Bufor DMA | musi zostać w pamięci wewnętrznej | z PSRAM biblioteka daje tylko ok. 13 MHz i miganie |

Do sprawdzenia na sprzęcie (Etap 6), napisać wprost, że jeszcze nie sprawdzone: czas klatki, najmniejsza wolna pamięć wewnętrzna w czasie pokazu F8, stabilność WiFi obok paneli przez godzinę, prąd w dzień, czy certyfikaty adsb.fi i adsbdb przechodzą przez pakiet certyfikatów (adsb.fi stoi za Cloudflare; adsbdb sprawdzić).

## 8. Symulator

- F8 do wyboru jak inne ekrany. Źródło samolotów: nagrania z repo (lista do wyboru), odtwarzane w pętli. Zegar ekranu pokazuje godzinę nagrania (czas CET), żeby było widać, który odczyt leci.
- JS tylko wczytuje plik nagrania i przekazuje odczyty do rdzenia (`sim/api.cpp`). Żadnego rysowania ani logiki samolotów w JS.
- Pod tablicą podpis: "Samoloty: adsb.fi" z linkiem https://adsb.fi oraz "Mapa: © OpenStreetMap" z linkiem do praw autorskich OSM.

## 9. Narzędzie do nagrań (`tools/f8/nagraj.py`)

- Uruchamiane lokalnie (z komputera właściciela, nie z GitHub Actions): co 10 s zapytanie v3 o promień 12 NM, zapis surowych odpowiedzi i wersji skróconej (format z pakietu, bez pojazdów `adsb_icao_nt`). Domyślnie 15 min, najwyżej 60.
- Opcjonalnie trasy z adsbdb dla znaków z nagrania, ale **tylko do pliku lokalnego poza repo** (`.gitignore`), bo warunek adsbdb.
- Warto mieć więcej nagrań: wieczór (więcej ruchu, noc), poranek, wiatr z zachodu (start i lądowanie na 29 i 33 zamiast 11 i 15), mgła.
- Na koniec projektu, przy porządkowaniu danych osobowych: zdecydować, czy nagrania zostają w publicznym repo (dane adsb.fi są do użytku osobistego). Dopisz do tej listy w CLAUDE.md.

## 10. Podpisy źródeł

- adsb.fi wymaga podania źródła i linku do strony głównej: strona symulatora, README, portal ustawień tablicy.
- OpenStreetMap (ODbL): "© OpenStreetMap" przy mapie w symulatorze i README.
- Na samej tablicy makieta podpisu nie ma. Jeśli chcesz go dodać (np. szare `ADSB.FI` F3 w lewym dolnym rogu), to odstępstwo: pokaż właścicielowi w symulatorze.

## 11. Pliki w pakiecie

- `design/finalna/F8_Warszawa.dc.html`: makieta z trybem `samoloty: nagranie 01.12` (domyślny) i `symulacja`. Znacznik domu z propa `dom`, bez adresu. W stałej `REC` nagranie i 4 próbki tras do testu reguły.
- `design/finalna/F7_Mandelbrot.dc.html`: makieta Mandelbrota (osobna wiadomość).
- `tests/f8/nagranie_2026-12-01_1415.json`, `tests/f8/trasy_mock.json`, `tests/f8/oczekiwane.json`.
- `tools/f8/lotniska_pl.csv`: słownik miast.
- `podglad/`: klatki z odtwarzania nagrania i porównanie trybów.
