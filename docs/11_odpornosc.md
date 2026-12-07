# Odporność na awarie: przegląd z 2.12.2026

Przegląd kodu, bez sprzętu. Co jest sprawdzone testem na komputerze, a co wymaga prób na tablicy, napisane przy każdym punkcie.

## 1. WiFi znika na dobę

- Zadanie pobierania (`fetchTask` w `firmware/src/tablica/main.cpp`) działa na osobnym rdzeniu. Brak sieci nie zatrzymuje rysowania: pętla ekranu nie czeka na WiFi.
- Próby: po błędzie za 2, 5, 10 minut, potem co zwykły odstęp (`minutesToNextFetch`, test `tests/test_firmware.cpp`). Każda próba to najwyżej 25 s na połączenie i 15 s na zegar, potem tablica wraca do rysowania. Bez czasu z sieci (po restarcie) próba co minutę, więc tablica ruszy sama, gdy router wróci po awarii prądu.
- Zegar chodzi dalej bez sieci (zegar systemowy), czas letni liczy rdzeń lokalnie. Przy samym braku sieci godzina się nie psuje.
- Dane starzeją się według istniejących reguł: żółte oznaczenia i ostrzeżenia o wieku danych (`ostrzezenia_o_wieku_danych`, `swiezosc_rentownosci_liczona_w_dniach`). Dane nie znikają. Dodatkowo test wytrzymałościowy (`tests/test_wytrzymalosc.cpp`) przepuszcza doby bez odświeżenia danych, doby bez żadnych danych i dane sprzed tygodnia, sprawdzając limit prądu w każdej klatce.
- Pilot trzyma WiFi stale. Ponowne łączenie po zaniku routera robi biblioteka WiFi (automatyczne ponowne łączenie jest domyślnie włączone w Arduino-ESP32). **Niesprawdzone na sprzęcie:** czy po dobie bez routera tablica sama wraca do sieci i czy pilot znów odpowiada. Test: wyłącz router na kilka godzin, włącz, sprawdź `tablica.local` bez restartu.
- F8 na żywo bez sieci: zadanie samolotów kończy próbę (`plan.result(-1...)`), ekran pokazuje się bez samolotów i etykiet, nic się nie wiesza (logika w `firmware/logika/f8_siec`, testy `tests/test_f8_siec.cpp`).

## 2. dane.json przestaje się aktualizować

- Przyczyny: automat na GitHubie stanął, token wygasł, GitHub niedostępny. Tablica odróżnia: token odrzucony (kropka i żółty komunikat, `accessDenied`) od chwilowego błędu (ponawianie jak wyżej).
- Ostatni dobry plik leży we flashu (`/dane.json`, zapis przez plik tymczasowy i zmianę nazwy, więc przerwany zapis nie niszczy starego pliku). Po restarcie tablica rysuje od razu ostatnie dane, nie czeka na sieć.
- Zepsuty albo pusty plik z sieci nigdy nie zastępuje dobrych danych (`parseBoardData` zwraca błąd, `uszkodzony_plik_nie_psuje_dobrych_danych`, `wytrzymalosc_zepsute_i_puste_pliki_nie_zmieniaja_danych`).
- **Znaleziona i naprawiona luka:** plik z poprawną wersją, ale z polem `stopy` o złym typie (np. napis zamiast listy) był przyjmowany jako dane i kasował wszystkie kraje. Teraz jest odrzucany (`core/data_model.cpp`, test w `tests/test_wytrzymalosc.cpp`).
- Pilot pokazuje godzinę danych, godzinę ostatniej próby i jej wynik oraz (nowa sekcja Diagnostyka) czas ostatniego błędu pobierania.

## 3. Zanik zasilania w trakcie aktualizacji (OTA)

- Partycje: dwa sloty programu (`app0`, `app1`) i `otadata` (`firmware/partycje.csv`). Nowy program trafia do nieaktywnego slotu. Przełączenie na niego następuje dopiero po zakończeniu pobierania i sprawdzeniu obrazu (`Update.end(true)` i `esp_https_ota` robią to w tej kolejności). Zanik prądu w środku pobierania zostawia działający stary program. To wynika z dokumentacji ESP-IDF, **nie było sprawdzone na sprzęcie**.
- Ustawienia (partycja `nvs`) i dane (`spiffs` z LittleFS) leżą poza slotami programu, więc aktualizacja ich nie dotyka.
- **Samoczynny powrót do poprzedniej wersji (dodany 2.12.2026, decyzja właściciela):** po aktualizacji OTA bootloader uruchamia nową wersję w stanie "do sprawdzenia". Jeśli program zrestartuje się (awaria, watchdog, zanik prądu) zanim sam się potwierdzi, bootloader wraca do poprzedniej wersji.
  - Domyślnie Arduino-ESP32 potwierdza nową wersję od razu przy starcie (`esp32-hal-misc.c`, `verifyRollbackLater()` zwraca `false`), więc powrót praktycznie nie działał. Teraz `verifyRollbackLater()` zwraca `true` (`firmware/src/tablica/main.cpp`), a potwierdzenie (`esp_ota_mark_app_valid_cancel_rollback`) robi pętla programu dopiero po spełnieniu wszystkich warunków z `firmware/logika/potwierdzenie` (testy `tests/test_potwierdzenie.cpp`): 5 minut pracy, sterownik paneli wystartował, narysowano co najmniej 1000 klatek (pętla ekranu żyje) i od startu połączył się WiFi i serwer danych odpowiedział (także odpowiedzią o tokenie, bo to dowodzi, że WiFi działa).
  - **Czy włączone w bibliotekach:** źródła przypiętego Arduino-ESP32 3.3.13 mają ten mechanizm pod `CONFIG_APP_ROLLBACK_ENABLE`, a konfiguracja wspólna bibliotek (`esp32-arduino-lib-builder`, gałąź release/v5.5, `configs/defconfig.common`) ma `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`. W `main.cpp` jest `#error`, gdy `CONFIG_APP_ROLLBACK_ENABLE` nie jest zdefiniowane, a kompilacja w GitHub Actions (2.12.2026, commit 8abc03d) przeszła, czyli **po stronie programu rollback w bibliotekach pioarduino 55.03.313 jest włączony**. Strony bootloadera nie da się sprawdzić z kompilacji programu (bootloader jest gotowym plikiem z tych samych bibliotek i dostaje tę samą opcję, ale tego nie oglądałem). Bootloader jest wgrywany instalatorem z kabla (przy aktualizacji przez WiFi się nie zmienia), więc tablica musi mieć bootloader z tej samej serii bibliotek: wgrany pierwszy raz z instalatora spełnia to. **Czy bootloader na płytce naprawdę wraca, sprawdza dopiero test na sprzęcie** (`docs/INSTRUKCJA.md`, rozdział 8).
  - Skutek uboczny (zamierzony): przez 5 minut po aktualizacji każdy restart, także ręczny (BOOT 3 s, wyciągnięcie wtyczki), cofa wersję. Bez WiFi w ogóle (router wyłączony) wersja nie potwierdza się i po restarcie wróci stara. Odliczanie i stan widać w Diagnostyce pilota.
  - Aktualizacja kablem z instalatora wgrywa program bez stanu "do sprawdzenia", więc ta ochrona jej nie dotyczy.

## 4. Zanik zasilania w trakcie zapisu ustawień

- Pamięć ustawień (NVS) zapisuje każdy klucz osobno, każdy klucz jest zabezpieczony sumą. Przerwany zapis nie daje śmieci w pojedynczej wartości.
- **Znaleziona i naprawiona luka:** nazwa sieci, hasło i token zapisywały się trzema osobnymi kluczami. Zanik prądu między nimi dawał np. nową sieć ze starym hasłem i tablica nie łączyła się z WiFi, a naprawić to można tylko portalem. Teraz zapisują się jednym kluczem `siec` z sumą kontrolną (`packCredentials` w `firmware/logika/konfiguracja.cpp`). Wpis ucięty albo uszkodzony jest odrzucany i program używa poprzedniej wersji (starych kluczy albo poprzedniego wpisu). Test: `siec_i_token_w_jednym_wpisie_odporne_na_przerwany_zapis` obcina wpis w każdym miejscu i zmienia każdy znak.
- Pozostałe ustawienia (jasność, limit prądu, okno dnia, F8, pilot, układ paneli) przy przerwanym zapisie mogą być częściowo nowe, częściowo stare. Każda wartość jest sama poprawna i przechodzi przez `sanitized()`, więc mieszanka nie psuje działania (najwyżej trzeba zapisać ustawienia jeszcze raz). Nie robiłem jednego bloku na wszystko, bo to większa zmiana formatu bez potrzeby.
- Sparowane telefony pilota (`pilotsp`) to jeden klucz, więc zapis jest atomowy.
- Zapis danych (`/dane.json`) opisany w punkcie 2.

## 5. Pobieranie danych nie działa na sprzęcie: pamięć wewnętrzna i TLS (3.12.2026)

**Objaw (pierwszy test na sprzęcie z tokenem, wersja c28fe2c, pilot włączony):** "Dane z godziny brak. Ostatnie sprawdzenie 12:14: błąd pobierania" (to stan "błąd", nie "brak dostępu", więc nie token). Wolna pamięć wewnętrzna 32 KB, najmniej od startu 19 KB po minucie pracy. Dziennik przy starcie: "Panele: 8 bitow na kolor, wolna pamiec wewnetrzna 123876 B".

**Przyczyna: nie ustalona.** Bez dziennika z tablicy nie da się jej wskazać, a dotąd tablica nie zapisywała powodu błędu. Z liczb właściciela wynika coś ważnego: wolna pamięć spadła najniżej do 19 KB, czyli **pula wewnętrzna się nie wyczerpała** (handshake zjadł najwyżej ok. 13 KB poniżej tego, co było wolne w spoczynku). To nie wyklucza braku pamięci, bo mogło zabraknąć jednego dużego, ciągłego bloku (bufor rekordu TLS ma do ok. 16,6 KB). Kandydaci, od najbardziej do najmniej prawdopodobnych (kolejność to ocena, nie pomiar):

1. **Brak dużego ciągłego bloku pamięci wewnętrznej** na rekord TLS (fragmentacja po WiFi, pilocie i stosach zadań).
2. **Odpowiedź HTTP inna niż 200, 304, 401, 403, 404**: np. 400 (zły nagłówek `X-GitHub-Api-Version`), 429 albo 5xx. Wszystkie dają "błąd pobierania". Kod wersji API `2026-03-10` z `siec.cpp` nie był sprawdzony na prawdziwym serwerze z tablicy.
3. Błąd weryfikacji certyfikatu, DNS albo limit czasu 15 s przy słabym sygnale (-69 dBm to słaby sygnał).

**Co zużywa pamięć wewnętrzną (ustalone z kodu i konfiguracji bibliotek, nie z pomiaru):**

- Bufory DMA paneli: `double_buff = true` (`firmware/src/wspolne/panele.cpp`) podwaja bufory DMA; to prawdopodobnie największy pojedynczy odbiorca (rząd kilkudziesięciu KB na bufor, szacunek). Ten stan po starcie paneli to 123 876 B wolnych.
- Stosy zadań (zawsze w pamięci wewnętrznej): pobieranie 16 KB, pilot 10 KB, samoloty 12 KB (tylko w F8), liczenie 4 KB.
- WiFi, lwIP, WebServer i mDNS pilota, LittleFS.
- Konfiguracja bibliotek Arduino-ESP32 (`esp32-arduino-lib-builder`, gałąź release/v5.5): `CONFIG_MBEDTLS_DYNAMIC_BUFFER=y` (bufory TLS rosną na żądanie), `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=4096` (zwykłe `malloc` powyżej 4096 B trafia do PSRAM), `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y` (WiFi i lwIP próbują PSRAM), `CONFIG_ESP_WIFI_STATIC_RX_BUFFER_NUM=8`, `STATIC_TX_BUFFER_NUM=8`. Opcji wyboru pamięci dla mbedTLS (`MBEDTLS_EXTERNAL_MEM_ALLOC`) plik nie ustawia, więc obowiązuje domyślna (pamięć wewnętrzna; domyślnego wyboru z samego pliku nie widzę, to wniosek z dokumentacji ESP-IDF). Plików konfiguracyjnych nie da się zmienić bez budowania własnych bibliotek (pioarduino: opcja `custom_sdkconfig`, nie znalazłem jej opisu, więc jej nie używam).

**Co zrobiłem (w kodzie, skompilowane tylko w GitHub Actions, na sprzęcie niesprawdzone):**

1. **Diagnostyka przyczyny błędu pobierania** (to przede wszystkim): `describeFetchFailure` (`firmware/logika/pobieranie.cpp`, testy `tests/test_portal_siec.cpp`) składa jedno zdanie: kod HTTP i początek odpowiedzi serwera (np. komunikat GitHuba o złej wersji API; odpowiedź nie zawiera tokenu) albo nazwę i numer błędu `esp_err_t` z `errno`, a do tego **wolną pamięć wewnętrzną i największy wolny blok w chwili błędu** oraz podpowiedź "możliwy brak pamięci na TLS", gdy największy blok jest mniejszy niż 16,7 KB. Zdanie trafia do dziennika (`pobieranie: NIEUDANE: ...`) i na stronę pilota (Diagnostyka, wiersz "Przyczyna ostatniego nieudanego pobrania danych"). Brak WiFi, brak czasu z sieci i odrzucony format pliku mają własne opisy.
2. W Diagnostyce także: największy wolny blok pamięci wewnętrznej, czy bufory TLS są w PSRAM i najmniejszy wolny stos zadania pobierania (bajty), żeby kolejne zmniejszenie stosu opierać na pomiarze.
3. **Bufory mbedTLS w PSRAM** (`firmware/src/tablica/tls_pamiec.cpp`): na starcie `mbedtls_platform_set_calloc_free` podmienia alokator tak, że bloki od 1 KB idą do PSRAM (rekordy TLS do 16,6 KB, parsowanie certyfikatów), a mniejsze zostają w pamięci wewnętrznej; gdy PSRAM odmówi, bufor trafia do pamięci wewnętrznej. Funkcja jest zadeklarowana jako słaba: gdy zbudowana biblioteka jej nie ma, program i tak się linkuje, a Diagnostyka i dziennik pokażą "Bufory TLS w PSRAM: nie". **Niesprawdzone:** czy ta funkcja jest w zbudowanych bibliotekach i czy akceleracja sprzętowa AES/SHA działa na buforach w PSRAM (ESP-IDF to wspiera, ale nie próbowałem).

**Czego NIE zmieniłem i dlaczego:**

- **Pojedynczy bufor DMA paneli** zwolniłby kilkadziesiąt KB, ale ekran byłby rysowany na wyświetlanym obrazie (przy odświeżaniu całej klatki ok. 30 razy na sekundę to widoczne migotanie, nie sprawdzone). Zmiana wygląda na ostatnią deskę ratunku, decyzja właściciela.
- **6 bitów na kolor** zmniejsza bufory DMA o ok. jedną czwartą, ale obniża jakość ciemnych gradientów (niebo F5, tło mapy). Kod już się na to cofa, gdy 8 bitów się nie zmieści.
- **Mniejsze stosy zadań** dopiero po odczycie wolnego stosu z Diagnostyki (zgadywanie grozi zawieszeniem).
- Pobieranie strumieniowe: plik trafia do `std::string` w PSRAM (powyżej 4 KB), więc nie obciąża pamięci wewnętrznej.

**Próg:** najmniejsza wolna pamięć wewnętrzna po godzinie pracy co najmniej 40 KB. **Nie mam dowodu, że go osiągnie:** przesunięcie buforów TLS do PSRAM odciąża pamięć w chwili pobierania (handshake nie bierze już dziesiątek KB z puli wewnętrznej), ale stałe obciążenie (DMA, stosy, WiFi) zostaje. Jeśli po godzinie pracy najmniej będzie poniżej 40 KB, kolejne kroki w kolejności: stosy według pomiaru, 6 bitów na kolor, pojedynczy bufor DMA.

**Test w Etapie 6** (`docs/INSTRUKCJA.md`, rozdział 7): zaktualizuj tablicę, włącz pilota, odczekaj 2 minuty, w Diagnostyce przeczytaj "Przyczyna ostatniego nieudanego pobrania" i "Bufory TLS w PSRAM"; napisz mi ten tekst, jeśli pobranie się nie udało. Po godzinie pracy sprawdź "Najmniejsza wolna pamięć wewnętrzna od startu" (cel co najmniej 40 KB) i największy wolny blok (cel co najmniej 17 KB).

### 5a. Drugi test na sprzęcie (wersja 5947106, 3 min 25 s od startu) i co z niego wynika

Wynik: pierwsze pobranie po starcie udane, drugie (12:41) "błąd pobierania"; wolna pamięć wewnętrzna 24 KB, **najmniej od startu 3 KB**; czas klatki 34 ms (wcześniej 25 ms). Pola "Przyczyna błędu" i "Bufory TLS w PSRAM" właściciel zostawił puste, więc przyczyny drugiego błędu nadal nie znam.

Wnioski (z liczb, nie z domysłów):

- 3 KB to praktycznie zero zapasu: to nie jest "mało miejsca na jeden bufor", tylko pula wewnętrzna wyczerpana. Pierwsze pobranie przeszło, więc handshake mieści się w puli tylko wtedy, gdy nic innego jej akurat nie zajmuje.
- Największy odbiorca to bufory DMA paneli: ok. 134 KB wewnętrznej pamięci (wzór biblioteki HUB75 3.1.3: 256 x 16 x bity x 2 B na bufor plus deskryptory). Stosy zadań (16 + 10 + 4 KB, F8 jeszcze 12 KB) i WiFi z pilotem robią resztę. Rząd wielkości zgadza się z 123 876 B wolnych po starcie paneli.
- Wolna pamięć 24 KB przy zakończonym pobraniu mówi, że klient HTTP/TLS po pobraniu nie trzyma pamięci. Kod i tak go zwalnia po każdym pobraniu (`esp_http_client_cleanup`), a teraz **mierzy to**: zrzut pamięci (`heap_caps`) przed pobraniem, tuż po wymianie danych przy otwartym połączeniu TLS, i po zwolnieniu klienta (`FetchTrace`, `describeHeapTrace`). Wiersz w Diagnostyce "Pamięć wewnętrzna przy ostatnim pobraniu" i linia w dzienniku `pobieranie: pamiec wewnetrzna: ...` pokazują koszt połączenia i to, czego klient nie oddał.
- Czy bufory mbedTLS naprawdę idą do PSRAM, rozstrzyga licznik alokatora (Diagnostyka: "Alokacje bufory mbedTLS: wywolan N, do PSRAM M"). Jeśli N = 0, podmiana alokatora nie działa (ESP-IDF może w ogóle nie czytać funkcji ustawianej w czasie działania) i trzeba innej drogi (opcja budowania bibliotek), której bez własnego zestawu bibliotek nie mam.
- (Historyczne: logika powrotu do poprzedniej sieci została usunięta 6.12.2026, punkt 7.) Brak WiFi przez ok. 2 minuty po wgraniu: logika powrotu do poprzedniej sieci uruchamia się **tylko po zapisaniu zmienionej sieci w portalu** (`networkChanged`), a po zwykłym wgraniu programu nie jest aktywna, więc to nie ona. Pozostaje cykl ponawiania (25 s próba plus przerwa) przy braku pamięci; Diagnostyka "Zmiana sieci WiFi" powinna pokazać, że powrotu nie było.

**Nowe ustawienie "Pamięć buforów paneli"** (portal, restart po zmianie; `DeviceConfig::panelMemory`, `firmware/src/wspolne/panele.cpp`): 0 = 8 bitów z podwójnym buforem (dotychczasowy, **domyślny, nic się nie zmieniło**), 1 = 6 bitów podwójny (ok. 104 KB), 2 = 8 bitów pojedynczy (ok. 67 KB), 3 = 6 bitów pojedynczy (ok. 52 KB). Zwolnione miejsce w porównaniu z trybem 0: ok. 30, 67 i 82 KB (rozmiary ze wzoru biblioteki, nie z pomiaru).

| Tryb | Pamięć paneli | Zysk | Cena |
|---|---|---|---|
| 0 (domyślny) | ok. 134 KB | 0 | brak |
| 1: 6 bitów | ok. 104 KB | ok. 30 KB | nieco grubsze ciemne gradienty |
| 2: pojedynczy bufor | ok. 67 KB | ok. 67 KB | możliwe zakłócenia obrazu przy zmianie klatki |
| 3: 6 bitów, pojedynczy | ok. 52 KB | ok. 82 KB | obie |

Wpływ 6 bitów na obraz: `docs/img/glebia_koloru_8_vs_6.png` (te same wzorce ekranów przepuszczone przez wzór `core/panel_model`, trzecia kolumna to różnica wzmocniona 8 razy; `python tools/podglad/glebia_koloru.py`). Napisy i ikony wyglądają tak samo; różnice są w ciemnych gradientach (ocean i noc na mapie: największa różnica kanału 22 z 255 przy pełnej jasności, 8 z 255 przy 30%, średnio 6 i 2,7), na niebie niemal żadne. Pojedynczy bufor tego nie da się pokazać w symulatorze (to kwestia chwili zmiany klatki na prawdziwych panelach); opcja `-DSPIRAM_DMA_BUFFER` (bufory DMA w PSRAM) wymaga nowej kompilacji, zwalnia taktowanie do 8 MHz i nie jest włączona.

Rekomendacja bez pomiaru: najpierw przeczytać z Diagnostyki zrzut pamięci i licznik alokatora z tego wydania. Jeśli najmniej od startu nadal poniżej 40 KB, wypróbować tryb 1 (6 bitów), a dopiero potem tryby z pojedynczym buforem.

### 5b. Wynik w trybie "6 bitów, podwójny bufor" (b5d7e5c, 3.12.2026) i decyzja

Z tablicy (właściciel): pobieranie działa, dane z 16:01, brak błędów od startu. Pamięć wewnętrzna najmniej 36 KB (w trybie 8 bitów: 1-2 KB i błąd `ESP_ERR_HTTP_CONNECT`), największy blok 31 KB (było 10 KB), koszt jednego połączenia 18 KB, mbedTLS: 2 duże bufory do PSRAM (32 KB), 0 dużych w pamięci wewnętrznej, WiFi -49 dBm, czas klatki 40 ms (było 34).

Decyzje w kodzie: **domyślny tryb to 6 bitów z podwójnym buforem** (nowe i wyczyszczone ustawienia; zapisane ustawienia zostają). Automatycznego doboru trybu po starcie nie ma: bufory DMA powstają przy starcie paneli i później nie da się ich zmienić bez restartu.

Obraz: różnice 6 i 8 bitów są w ciemnych gradientach (mapa, noc), niebo F5 prawie bez różnic (`docs/img/glebia_koloru_8_vs_6.png`, trzy przykłady: dzień, mapa, niebo F5). Prąd: `tests/test_panel.cpp` (`prad_i_ogranicznik_przy_6_bitach`) sprawdza, że szacunek prądu dla gradientu różni się od 8 bitów o mniej niż 1%, ciemne wartości spadają do zera (to praktycznie zero prądu), ogranicznik dotrzymuje 3,5 A i kalibracja watomierzem odtwarza zmierzone prądy także dla 6 bitów. Pomiar miernikiem na sprzęcie nadal czeka.

Dobicie do 40 KB (36 KB teraz): bez ryzyka nie da się go zrobić w kodzie. Stosy zadań (pobieranie 16 KB, pilot 10 KB, samoloty 12 KB, liczenie 4 KB, razem 42 KB w pamięci wewnętrznej) nie przenosimy do PSRAM: zadania pobierania i pilota zapisują pliki i pamięć nieulotną (flash), a wtedy stos w PSRAM kończy się awarią, poza tym wersja bibliotek nie ma sprawdzonego ustawienia na stos w PSRAM. Bufory WiFi i lwIP są ustawione w skompilowanej bibliotece, której nie przebudowujemy (wersje przypięte). Co zostaje: (1) zmniejszyć stosy po odczycie "Wolny stos zadania pobierania" z Diagnostyki (zapas poniżej tego nie wolno zabrać; liczby jeszcze nie mamy), (2) tryb 3 (6 bitów, pojedynczy bufor) daje ok. 52 KB więcej, ale może zakłócać obraz przy zmianie klatki: tylko po teście na tablicy. Najpierw potrzebny pomiar po godzinie pracy z włączonym F8 (Diagnostyka: najmniej od startu, największy blok, wolny stos pobierania).

## 6. Pilot przestaje odpowiadać, a tablica działa (3.12.2026, wersja 5947106)

Objaw z testu: ok. 15:45 `http://tablica.local` nie otwiera się ani w Safari, ani na laptopie, a tablica pokazuje ekran F5 i pogodę normalnie. Przyczyna **nie jest ustalona** (podejrzenie: ta sama pamięć wewnętrzna, minimum 3 KB, przy której nie dałoby się założyć gniazda, uruchomić serwera albo mDNS). Zmiany w tym wydaniu nie leczą przyczyny, tylko ją pokażą i podniosą usługi bez restartu płytki.

Co zrobiono (`firmware/logika/nadzor_lacza.*`, testy `tests/test_nadzor_lacza.cpp`, wykonanie w `pilot_serwer.cpp`):

- Nadzór co obieg pętli pilota sprawdza WiFi. Gdy zerwane: próba przywrócenia co 10 s (dwie szybkie `reconnect`, co trzecia pełne łączenie od nowa). Po powrocie sieci albo zmianie adresu IP mDNS jest uruchamiany od nowa. Zapasowego restartu mDNS co 10 minut już nie ma (usunięty 4.12.2026: niczego nie leczył); gdy mDNS się nie uruchomił, próba co 30 s.
- Co 15 s tablica łączy się sama ze sobą (własny adres, port 80) i prosi o `/api/stan`. Odpowiedź 401 wystarcza: dowodzi, że gniazdo i obsługa działają. Dwa nieudane sprawdzenia z rzędu uruchamiają serwer od nowa (`close` i `begin`), bez restartu płytki.
- Diagnostyka pokazuje: adres IP, od kiedy brak WiFi, liczbę rozłączeń z kodem powodu (kod esp-idf: 2 utrata uwierzytelnienia, 8 rozłączyliśmy sami, 200 utrata sygnału, 201 nie znaleziono sieci) i kiedy były, najdłuższą przerwę, próby przywrócenia, restarty serwera i nieudane sprawdzenia, stan mDNS i jego restarty. Powód ostatniego restartu i czas od uruchomienia były już wcześniej.
- Adres IP: na ekranie startowym (komunikat przed ustawieniem zegara), raz po starcie na 6 s (gdy pilot włączony) i w portalu ustawień (ostatni znany adres, zapisywany w pamięci tylko przy zmianie).
- Ekran F5 pokazuje czerwony napis BRAK WIFI w lewym dolnym rogu, gdy ostatnie pobranie nie połączyło się z WiFi albo (przy włączonym pilocie) WiFi jest zerwane dłużej niż 30 s.

Ograniczenie: gdy strona pilota w ogóle się nie otwiera, nie przeczytasz Diagnostyki. Wtedy służą dwie rzeczy: adres IP na ekranie startowym i w portalu oraz port szeregowy (wiersze "pilot: ..."). Na sprzęcie nieprzetestowane.

### Nowy nadzór (3.12.2026, po wydaniu d02acd5)

Po wydaniu d02acd5 sprawdzanie serwera zapytaniem do samego siebie samo zawodziło, a czas klatki wzrósł z 40-54 ms do 99-109 ms. **Przyczyna błędu sprawdzania nie jest ustalona** (brak logów i sprzętu); podejrzenia: odpowiedź 401 liczona jako porażka, połączenie do własnego adresu bez pętli zwrotnej, gniazda lwIP. Zamiast diagnozować, sprawdzanie przez HTTP usunięto. Wzrost czasu klatki też nie jest wyjaśniony (hipoteza: restarty serwera i sprawdzanie w pętli pilota), do zmierzenia na płytce (`frameMs` w Diagnostyce).

- Osobne zadanie `nadzor` (rdzeń 0, nie pętla klatek). Bez zapytań HTTP do siebie.
- Sprawdza co 60 s: czy uchwyt serwera jest ważny i czy licznik obiegów serwera rośnie. Restart serwera dopiero po 3 porażkach z rzędu i nie częściej niż co 10 minut. Pilot nigdy nie rusza WiFi (WiFi tylko, gdy samo jest zerwane).
- Dziennik awarii w pamięci nieulotnej (klucz `awarie`, 10 ostatnich wpisów): czas, powód resetu (`esp_reset_reason`), czas pracy, najmniejsza wolna pamięć, działania nadzoru. Widoczny w Diagnostyce jako "Dziennik awarii", obok licznika obsłużonych zapytań.
- Ekran "szukam WiFi" pojawia się tylko, gdy czas systemowy jest nieustawiony, czyli po prawdziwym restarcie (dlatego poranne zdarzenie to był reset; powód zapisze dziennik).
- Test sprzętowy do zrobienia: 2 godziny z pilotem otwieranym co minutę, oczekiwane 0 restartów serwera i czas klatki jak w b5d7e5c (40-54 ms).

## Nadzór pętli rysowania (5.12.2026, audyt C-03)

- Pętla `loop()` zwiększa licznik na początku każdego obiegu (także wtedy, gdy czeka na czas z sieci i nie rysuje klatek). Zegar `esp_timer` co sekundę wywołuje `LoopWatchdog` (`firmware/logika/nadzor_petli`, testy `tests/test_nadzor_petli.cpp`): gdy licznik stoi 30 s, zapisuje ślad w pamięci RTC i robi `esp_restart()`. Po starcie program dopisuje do dziennika awarii wpis "restart nadzoru: petla rysowania stala N s". Nadzór startuje na końcu `setup()` i liczy dopiero od pierwszego obiegu pętli, więc portal ustawień i start paneli go nie uruchamiają.
- **Zgodność z powrotem po aktualizacji OTA:** nadzór niczego nie potwierdza. Restart wersji "do sprawdzenia" kończy się powrotem bootloadera do poprzedniej wersji, jak każdy inny restart; zawieszona pętla nie zwiększa też licznika klatek, więc nie spełni warunku potwierdzenia (`tests/test_nadzor_petli.cpp`). Wpis w dzienniku mówi, czy był powrót.
- **Dlaczego nie twardy TWDT na pętli:** pobieranie TLS (do 15 s na połączenie plus 15 s na zegar), zapis pliku danych i zapisy do pamięci nieulotnej mogą trwać długo i wstrzymują zadania; TWDT z krótkim progiem dałby fałszywe restarty, z długim niczym by się nie różnił od tego nadzoru. Celowe czekania w pętli (6 s adres pilota, 8 s komunikat o sieci) są krótsze niż 30 s. Pobieranie działa na osobnym rdzeniu i nie blokuje pętli.
- Ograniczenia: nadzór nie obejmuje zawieszenia w `setup()` (przed pierwszym obiegiem) ani zawieszenia z wyłączonymi przerwaniami (tam nie zadziała też zegar). Na sprzęcie niesprawdzone: wpis "restart nadzoru" w Diagnostyce pojawi się tylko po prawdziwym zawieszeniu pętli, którego dziś nikt nie zaobserwował; sprawna praca potwierdza się brakiem takich wpisów po dobie.

## Wybór ekranu w pilocie: zapis i cofanie (5.12.2026)

Wybrany w pilocie ekran jest zapisany w pamięci nieulotnej pod jednym kluczem `wybor` (tekst `1:identyfikator`). Jeden klucz to jeden zapis, więc przerwany zapis daje starą albo nową wartość, nigdy pół wyboru. Zapis ustawień z portalu go nie rusza. Uszkodzony, pusty albo nieznany tekst daje NOTOWANIA. Wybór na stałe nie wygasa po czasie (wybór na czas z przełącznika 15 min, 1 h, 3 h jest tylko w pamięci i po restarcie znika; F8 jest tylko na czas, więc nigdy nie trafia do zapisu), ale gdy ekran traci dane albo zostaje wyłączony w ustawieniach, tablica wraca do NOTOWAŃ i kasuje zapis; przed pierwszym udanym odczytem danych po starcie nic nie kasuje. Szczegóły: `docs/01_ekrany.md`, sekcja "Wybór ekranów w pilocie". Na sprzęcie nieuruchomione: test w Etapie 6 to wybór widoku, wyłączenie i włączenie tablicy oraz sprawdzenie, czy ten sam widok wrócił.

## 7. Druga sieć WiFi z wyprzedzeniem (6.12.2026, przeprowadzka 1.01.2027)

Na sprzęcie niesprawdzone; kod łączenia (`firmware/src/tablica/siec.cpp`, `lacze.cpp`, `portal.cpp`) kompilowany tylko w GitHub Actions. Decyzje i test: `firmware/logika/wifi_sieci`, `tests/test_wifi_sieci.cpp`.

- **Dlaczego dwie sieci, nie trzy.** Potrzeba jest jedna (przeprowadzka). Każda kolejna sieć to kolejne pola w portalu, kolejne 15 s w najgorszej rundzie łączenia i kolejny zapis do zweryfikowania. Dwie wystarczają także na stałą sieć zapasową (np. hotspot).
- **Zapis (zgodność wsteczna).** Pierwsza sieć i token zostają w kluczu `siec`, bez zmian formatu: tablica po aktualizacji łączy się ze starym zapisem bez ponownej konfiguracji. Druga sieć to osobny klucz `siec2` (ten sam format z sumą kontrolną, przerwany zapis jest odrzucany, a brak klucza to brak drugiej sieci), a numer ostatniej działającej sieci to klucz `siecost`. Starszy program po powrocie widzi tylko `siec`. Hasła tylko w NVS; nie ma ich w repo, dziennikach, .bin ani odpowiedziach portalu (pola haseł zawsze puste, "zapisane").
- **Kolejność prób.** Najpierw sieć, z którą połączono się ostatnio (`siecost`), potem druga. Przy dwóch sieciach 15 s na próbę (runda do 30 s), przy jednej jak dawniej 25 s. Zmiana któregokolwiek pola sieci w portalu zeruje `siecost`.
- **Polityka powrotu do sieci 1 (bez migotania).** Przełączenie 1 -> 2 następuje tylko po nieudanej próbie sieci 1 w tej samej rundzie. Po przełączeniu tablica trzyma sieć 2 i na kolejnych łączeniach próbuje jej pierwszej, więc nie ma skakania, gdy obie działają. Powrót 2 -> 1: tylko przy ponownym łączeniu (WiFi i tak jest zrywane i nawiązywane od nowa; przy stałym WiFi pilota dzieje się to po zerwaniu), i najwyżej raz na 6 godzin od ostatniej nieudanej próby sieci 1; nieudana próba kosztuje jedną rundę 15 s i kończy się na sieci 2. Po restarcie na sieci 2 odliczanie 6 godzin startuje od nowa. Test: 3 doby bez sieci 1 daje 12 prób sieci 1 (co 6 h) i 0 przełączeń.
- **Obie niedostępne.** Zachowanie jak dziś: runda kończy się porażką (maks. 30 s), pobieranie ponawia po 2, 5, 10 minut, potem co zwykły odstęp (`minutesToNextFetch`); portal nie otwiera się samoczynnie. Stan wyboru ma stały rozmiar (bez list i alokacji), każda runda to dokładnie dwie próby, więc nie ma pętli zużywającej pamięć. Test: tydzień bez sieci, `wifi_obie_niedostepne_...`. Przy stałym WiFi pilota nadzór co 10 s robi lekkie `reconnect` (ta sama sieć), a co trzecia próba (30 s) pełną rundę po obu sieciach (może zajmować WiFi do 30 s; pobieranie czeka na tę samą blokadę, jak dotąd przy jednej sieci).
- **Sesje TLS i FetchQueue.** Połączenia HTTPS (dane, pliki dodatkowe) są otwierane i zamykane przy każdym pobraniu, więc zmiana sieci ich nie dotyka. Utrzymywane połączenie F8 (samoloty) po każdym nowym "dostałem adres" (też inna sieć i adres) jest zamykane przed następnym zapytaniem (`tlsLock`, licznik `gotIp`) i otwierane od nowa. `FetchQueue` i terminy pobrań nie zależą od sieci (to samo repo, ten sam ETag); pobranie, które znalazło sieć 2, kontynuuje w tej samej rundzie.
- **SNTP.** Czas systemowy przeżywa zmianę sieci. `syncClock()` woła `configTime` przy każdym pobraniu, więc SNTP startuje od nowa z DNS nowej sieci; po restarcie w nowej sieci czas ustawia się tak samo jak w starej.
- **Pilot.** Serwer słucha na wszystkich adresach. Sparowanie to ciasteczko z tokenem zapisanym w pamięci tablicy, niezależne od IP; przeglądarka przypisuje ciasteczko do nazwy hosta, więc przez `tablica.local` sparowanie zostaje, a wejście po starym adresie IP wymaga nowego adresu (i ponownego PIN-u). Nadzór po zmianie adresu uruchamia mDNS od nowa (istniejąca logika `LinkSupervisor`, test `nadzor_lacza`); nowy adres jest zapisywany jako ostatni adres.
- **Diagnostyka.** Wiersz "WiFi: sieć N z M (nazwa), ostatnie przełączenie GG:MM" i obie zapisane nazwy; w stanie pilota pola `wifiSiecNr`, `wifiSieci`, `wifiSiecNazwa`, `wifiSiec1`, `wifiSiec2`, `wifiPrzelaczenieMs`, `wifiPrzelaczenia`: tylko nazwy, bez haseł (test `wifi_stan_pilota_ma_tylko_nazwy_sieci_bez_hasel`). Czas przełączenia liczony od startu (po restarcie "bez przełączeń od startu"). Rozmiar odpowiedzi stanu w najgorszym przypadku (wszystkie listy pełne, nazwy po 32 znaki): wynik wypisuje test `wifi_odpowiedz_stanu_zapas_do_limitu_przy_najwiekszym_stanie`; nowe pola kosztują poniżej 400 B.
- **Bez cofania zmiany sieci (decyzja właściciela 6.12.2026).** Dawna próba 2-minutowa (po nieudanej zmianie sieci powrót do poprzedniej, `networkTrialStep`, klucze `siecprob` i `siecpop`, ekran "NOWA SIEC NIE DZIALALA") jest usunięta w `firmware/logika/siec_probna` i `main.cpp`: zmiana zapisana w portalu zostaje bez względu na to, czy sieć się odezwie, bo druga sieć bywa wpisana z wyprzedzeniem, poza zasięgiem, a cofanie by ją skasowało. W `siec_probna` zostały `networkChanged` i `changesSummary` (ostatnia pisze, że tablica nie cofa zmiany). Przy starcie `main.cpp` kasuje znaczniki zostawione przez starszy program (`siecprob`, `siecpop` z poprzednim hasłem, `wifiwrot`). Pole stanu pilota `siecPowrot` zostaje (zawsze false), wiersza o cofaniu w Diagnostyce już nie ma.
- **Wynik ostatniej próby każdej sieci (6.12.2026).** `firmware/logika/wifi_wynik`: enum (jeszcze nie próbowano, połączono, złe hasło, złe hasło albo słaby sygnał, sieci nie widać, inny błąd) i mapowanie kodu ESP-IDF podawanego przez `WifiRadio::tryConnect` jako int: 202 AUTH_FAIL i 23 802_1X_AUTH_FAILED to złe hasło; 2 AUTH_EXPIRE, 15 4WAY_HANDSHAKE_TIMEOUT i 204 HANDSHAKE_TIMEOUT to "złe hasło albo słaby sygnał" (ten sam kod daje też zły sygnał, więc nie twierdzimy pewności); 201 NO_AP_FOUND i 210-212 (NO_AP_FOUND_W_*) to sieci nie widać; reszta, w tym 200 (utrata sygnału) i 0 (nie było żadnego kodu, tylko upłynął czas), to inny błąd z kodem. Kod bierze `ArduinoRadio` (`siec.cpp`) z zdarzenia `ARDUINO_EVENT_WIFI_STA_DISCONNECTED` (`wifi_sta_disconnected.reason`), z pominięciem 8 (ASSOC_LEAVE, nasze własne `WiFi.disconnect` między próbami); kod ostatniego rozłączenia w czasie próby (zdarzenie spóźnione z poprzedniej próby może rzadko zająć jego miejsce). Wynik leży w RAM (stały rozmiar: 2 liczby na sieć, bez alokacji, nic w NVS), tylko dla sieci próbowanych w danej rundzie (druga zostaje "jeszcze nie próbowano", gdy pierwsza się połączyła). Pokazują go: stan pilota (`wifiSiec1Wynik`, `wifiSiec1Kod`, `wifiSiec2Wynik`, `wifiSiec2Kod`; tekst składa strona pilota) i portal pod nazwami sieci. Portal działa zawsze w osobnym uruchomieniu (BOOT 3 s, przed zwykłą pracą), więc pokazuje wynik z RAM tego uruchomienia: zwykle "jeszcze nie próbowano", a po użyciu "Pobierz i zainstaluj najnowszą" (portal woła to samo `connectWifi` w trybie punkt dostępu plus stacja) wynik tej próby. Na sprzęcie niesprawdzone: czy zdarzenie niesie oczekiwany kod przy złym haśle w tej wersji bibliotek.
- **Znane ograniczenia.** Literówka w drugiej sieci wyjdzie dopiero w nowym miejscu; Diagnostyka powie wtedy "sieci nie widać" (zła nazwa) albo "złe hasło". Aktualizacja z portalu (`/aktualizuj`) próbuje obu sieci.

## Co wymaga sprzętu

1. Powrót WiFi po dłuższym zaniku routera (punkt 1).
2. Przerwanie aktualizacji przez wyciągnięcie wtyczki (punkt 3). Test: zacznij aktualizację z portalu, w trakcie odłącz zasilanie, włącz. Tablica ma wstać na starym programie.
2a. Powrót po restarcie w ciągu 5 minut od aktualizacji i potwierdzenie po 5 minutach (punkt 3, test w `docs/INSTRUKCJA.md`, rozdział 8).
3. Pobieranie danych z włączonym pilotem i F8: przyczyna błędu, pamięć po godzinie (punkt 5).
3a. Pilot po godzinie i po zerwaniu WiFi na kilka minut (wyłącz router i włącz): czy `tablica.local` wraca sama, co pokazuje Diagnostyka (punkt 6).
3b. Druga sieć WiFi: zniknięcie sieci 1 (router wyłączony albo hotspot w telefonie jako sieć 2), przełączenie bez restartu, wiersz w Diagnostyce, powrót, nowy adres pilota (punkt 7).
4. Przerwanie zapisu ustawień. Test jest trudny do wykonania ręcznie (okno zapisu to ułamki sekundy), więc opieramy się na teście logiki i dokumentacji NVS.

### Czas klatki i dziennik nadzoru (4.12.2026)

- Pomiar rdzenia na komputerze (ten sam program, wersja przed bad41ee i obecna): ekran Notowania 0,18 do 0,20 ms, Mapa 0,04, Niebo 0,03, Układ 0,03, F5 0,11, Mandelbrot 0,36 ms na klatkę, bez różnicy. **Rdzeń nie wydłużył klatki.** Na ESP32 jest to rzędu 50 do 100 razy wolniej, ale też bez zmiany względem wersji przed bad41ee.
- Najbardziej prawdopodobna przyczyna wzrostu 40-54 do 99-109 ms: zapis na panele (`Panels::show`). Od 9f29419 (dithering 6 bitów) każda dioda liczyła kod koloru typem double (ESP32 liczy double programowo, ok. 25 tys. wywołań na klatkę). Poprawka: `ditheredCode` w arytmetyce całkowitej (tabela z ułamkiem 16-bitowym, wynik różny od dawnego najwyżej o 2^-17 kodu). **Niezmierzone na sprzęcie**, hipoteza do potwierdzenia.
- Diagnostyka pokazuje teraz czas klatki per ekran od startu: średnia, najdłuższa i część "wysłanie na panele" (`klatkiEkranow` w `/api/stan`). Wieczorem na tablicy widać, który ekran jest wolny.
- Dziennik awarii: każde działanie nadzoru ma powód (WiFi zerwane od N s i numer próby, mDNS od nowa i dlaczego, restart serwera i po jakich kontrolach). Próby łączenia co 10 s scalają się w jeden wpis (zapis do pamięci najwyżej raz na minutę), żeby nie wypchnąć z dziennika powodu resetu.

## Zacięcia klatki i pamięć po pobraniach (4.12.2026)

Test 65346ff (12 minut): czas klatki Notowań średnio 57 ms, ale najdłuższa 6092 ms; panele brały ok. 32 ms na klatkę; po
ostatnim pobraniu pamięć "po zwolnieniu" 49 KB (nie oddano 6 KB), minimum pamięci wewnętrznej spadło z 33 do 27 KB.
**Przyczyny zacięcia i spadku pamięci nie są ustalone**, bo nie da się ich zmierzyć bez płytki. Zrobiono:

- Aktualizacja paneli tylko zmienionych diod (`Panels::show`, historia dwóch buforów w PSRAM): zwykła klatka Notowań
  zmienia niewiele diod. Do sprawdzenia na płytce: czas rysowania i liczba zmienionych diod w Diagnostyce.
- Pamięć podręczna wyboru krajów w dolnych wierszach Notowań (przeliczenie dopiero po zmianie godziny albo danych)
  i śladu stacji ISS na mapie (co 5 s zamiast co klatkę).
- Diagnostyka pokazuje: pięć ostatnich zacięć powyżej 1 s z podziałem na blokadę, rysowanie, panele i resztę;
  pięć ostatnich pobrań z czasem etapów (WiFi, zegar, pobranie, parsowanie, zapis) i pamięcią po każdym; zapas stosu.
- Test hosta: 50 kolejnych parsowań `dane.json` z podmianą nie zwiększa pamięci (`pobieranie_50_razy_bez_wzrostu_pamieci`).
  Wyciek w parserze jest więc mało prawdopodobny; wyciek w TLS lub HTTP można rozstrzygnąć tylko listą pamięci po pobraniach.
- Dziennik awarii jest pisany do pamięci nieulotnej poza zadaniem rysowania (nadzór ma własne zadanie).

### Test 19f6ff7 (1 h 45 min) i zmiany z 4.12.2026 wieczorem

Zmierzone na płytce: czas klatki Notowania śr. 31,3 ms (panele 16,5), Mapa 20,8, F5 37,5; nadzór 0 restartów; pobrania
stabilne (po każdym wolne 33-34 KB), więc wycieku w TLS i HTTP nie ma. **Pamięć wewnętrzna jest za niska**: przed pobraniem
33 KB (blok 14 KB) wobec 56 KB (blok 30 KB) w 65346ff, minimum od startu 9 KB i spada ok. 1 KB/h.

- **Zacięcie 6076 ms o 11 s od startu: wyjaśnione.** To celowe `delay(6000)` ekranu z adresem pilota po starcie (składowe
  klatki miały razem 54 ms). Nie liczy się już do czasu klatki. Pobieranie jest od początku na rdzeniu 0, rysowanie na
  rdzeniu 1 (Arduino `loop`), więc przypinanie niczego nie zmienia. Do pomiaru dopisano spóźnienie obudzenia po uśpieniu pętli.
- **Księżyc i niebo, 997 ms:** ekran składał się w jednej klatce (ok. 1700 wywołań `sunAltitude`, a ESP32 liczy double
  programowo), i to co minutę, nie tylko przy pierwszym wejściu. Teraz składa się etapami po 60 kroków pętli w klatce
  (`skyStep`, `SkyBuild` w `core/render_cache.h`), a do końca widać poprzednią minutę. Bez pamięci podręcznej (testy,
  symulator) liczy się jednym przebiegiem tym samym kodem, więc obraz jest ten sam.
- **Pamięć:** przyczyny spadku nie da się ustalić bez pomiaru; `heap_caps_malloc_extmem_enable(2048)` na początku `setup()`
  kieruje alokacje od 2 KB (bufory tekstu, wektory danych, JSON pilota, bufory serwera WWW) do PSRAM. Bufor porównawczy paneli
  i pamięci podręczne rdzenia już były w PSRAM (`ps_malloc`), stosy zadań zostają w pamięci wewnętrznej (nie przenoszę ich:
  zadanie nadzoru zapisuje NVS, a zapis we flash przy stosie w PSRAM kończy się awarią, tego nie da się tu sprawdzić).
  Diagnostyka pokazuje teraz pamięć wewnętrzną w punktach startu (po panelach, po pamięci podręcznej, po stanie pilota,
  po starcie pilota, po pierwszym pobraniu), co 10 minut (wolne, blok, bloki zajęte i wolne: rosnące zajęte to narastanie,
  rosnące wolne to fragmentacja) oraz stos każdego zadania (rozmiar i najmniejszy wolny zapas), z czego wynikną ewentualne
  zmniejszenia stosów (suma stosów w pamięci wewnętrznej to 16+6+10+4+12 KB plus stos pętli).
- **Dziennik awarii:** wpisy sprzed synchronizacji czasu mają znacznik uruchomienia ("bez czasu #xxxx") i po synchronizacji
  dostają godzinę (start = teraz minus czas pracy). Wpisy z poprzednich uruchomień zostają bez czasu, bo nie znamy ich startu.

### Pamięć po teście 748fafc (49 min) i zmiany z 4.12.2026 w nocy

Odczyt: między 30. a 40. minutą bez pobierania wolna pamięć wewnętrzna spadła z 47 do 25 KB, blok z 30 do 10 KB, bloki zajęte z 493 do 512. W tym czasie właściciel używał pilota (Diagnostyka, Mapa, F8). Zmiany, wszystkie na gałęziach `mapa` i `firmware`, na main dopiero po odczycie z tablicy:

- **Pilot: odpowiedzi i stan.** Obiekt stanu i bufor JSON są stałe (używa ich tylko zadanie serwera), więc kolejne zapytania nie alokują nowych małych bloków; bufor JSON to jeden blok 8 KB (od 2 KB idzie do PSRAM). Dziennik awarii czytany z pamięci nieulotnej co 5 s zamiast przy każdym zapytaniu. Odpowiedzi dłuższe niż 1 KB idą kawałkami po 1 KB (chunked), bez kopii całości. Stałe strony są z flash bez kopii (jak dotąd).
- **Pomiar na tablicy.** Diagnostyka ("Pilot: pamięć wewnętrzna...") pokazuje pamięć na etapach startu pilota (przed WiFi, po WiFi, po serwerze, po zadaniu nadzoru, czyli rozkład tych 46 KB) oraz przy zapytaniach: liczbę, zmianę po ostatnim, największe zajęcie, największy spadek bloku i sumę zmian. Test 100 zapytań: odświeżyć stronę Diagnostyki 100 razy i porównać sumę zmian oraz wolną pamięć w stanie bez ruchu; cel to różnica 0 KB. Nie wiem jeszcze, czy tak będzie.
- **Serwer.** Zostaje WebServer z Arduino: obsługuje jedno połączenie naraz, więc ustawienia `max_open_sockets` i `lru_purge_enable` (serwer httpd) nie mają tu zastosowania. Przejście na httpd to osobna, duża zmiana; decyzja po pomiarach.
- **Model danych w PSRAM.** Na czas wczytywania dane.json (i pliku z pamięci po starcie) wszystkie alokacje, także małe, idą do PSRAM (próg 16 B zamiast 2 KB), a potem próg wraca do 2 KB. Oczekiwany skutek: po pierwszym pobraniu brak stałych +40 KB i +185 bloków w pamięci wewnętrznej. Do potwierdzenia odczytem "pamiec po pierwszym pobraniu".
- **Stosy.** Pobieranie 16384 na 10240 B (zapas z odczytu 12 KB wolnych), samoloty 12288 na 8192 B (10 KB wolnych): razem około 10 KB pamięci wewnętrznej. Zapasy zmierzone tylko w tym jednym teście, więc w następnym odczycie sprawdzić "wolne co najmniej" (powinno być powyżej 2 KB); przy mniejszym zapasie wrócić do poprzednich rozmiarów.
- Na sprzęcie nieuruchomione. Kompilacja i testy logiki w CI.

### Pamięć po teście 9ed7016 (18 min, 280 zapytań) i zmiany z 5.12.2026

Wynik właściciela: przed pobraniem 49-50 KB wewnętrznej, największy blok 30 KB (najmniej 27-28 KB), 0 zacięć, nadzór 0 restartów, wolny stos pobierania 6,2 KB i nadzoru 2,9 KB, zamiana buforów 9 ms. Pamięć uznana za akceptowalną: Pilota 2.0 wydajemy etapami, każdy z testem pamięci (przed i po 100 zapytaniach, różnica 0 KB).

Trzy poprawki z tego testu (kod napisany, na sprzęcie nieuruchomiony):

1. **Serwer pilota na esp_http_server** (`firmware/src/tablica/pilot_serwer.cpp`). Poprzedni WebServer z Arduino obsługiwał jedno połączenie naraz, więc przy szybkim klikaniu telefon na chwilę tracił łączność. Teraz do 4 gniazd naraz (`max_open_sockets`), `lru_purge_enable` (przy pełnej tablicy zamykane jest najdawniej używane połączenie zamiast odrzucania nowych), jedno zadanie serwera ze stosem 7168 B (zadanie pilota zmalało z 10240 do 5120 B, razem około +2 KB pamięci wewnętrznej). Limit nagłówków zapytania (`CONFIG_HTTPD_MAX_REQ_HDR_LEN`) jest wpisany do etapów startu w Diagnostyce: jeśli wyjdzie 512 B, przeglądarka z długimi ciasteczkami może dostać błąd 431 i trzeba będzie podnieść go własnym sdkconfig (punkt 2).
   Strona pilota (`firmware/pilot/pilot.js`): polecenia idą w kolejce jedno po drugim, błąd sieci jest po cichu ponawiany (do 4 prób, 250, 600, 1200 ms), w tym czasie widać "Łączenie z tablicą..." zamiast błędu, komunikat o braku połączenia dopiero po 6 błędach z rzędu, zapytania stanu i klatki są pomijane przy zajętej kolejce, a po serii kliknięć jest jeden odczyt stanu (po 300 ms). Test: `node tests/pilot_js/transport.test.js` (20 kliknięć w 5 s bez błędu, także gdy co 7. zapytanie ginie w sieci). Test na prawdziwym telefonie i tablicy: do zrobienia.
2. **Pierwsze pobranie zabiera ok. 40 KB i około 197 bloków (99 do 59 KB)**. Nie jest to model danych (próg 16 B nic nie zmienił). Diagnostyka pokazuje teraz pamięć na etapach pierwszego pobrania: "pobieranie 1: po WiFi", "2: po DNS i SNTP", "3: po TLS i zwolnieniu klienta", "4: po parsowaniu" (obok już istniejących "po WiFi" pilota i "po pierwszym pobraniu"). Po odczycie będzie wiadomo, który etap (WiFi/lwIP, SNTP, TLS) bierze pamięć.
   Bufory WiFi i lwIP w PSRAM (`CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP`) i mniejsze statyczne bufory RX/TCP wymagają zmiany sdkconfig. Wersja z Arduino ma biblioteki IDF już skompilowane, więc zmiana oznacza przejście na kompilację hybrydową pioarduino (`framework = arduino, espidf` i `custom_sdkconfig` w `platformio.ini`), w której GitHub Actions kompiluje IDF od nowa. Koszt: dłuższy build (kilkanaście minut zamiast kilku), przypięcie dokładnej wersji platformy (zgłaszane są błędy linkowania z `custom_sdkconfig` w niektórych wydaniach, np. 55.03.34), ryzyko, że coś w bibliotece paneli lub TLS zachowa się inaczej, oraz konieczność sprawdzenia wszystkiego na sprzęcie od nowa. Bez wiedzy, który etap zabiera pamięć, nie robimy tej zmiany na ślepo. Decyzja po odczycie etapów.
3. **Wskaźnik pamięci przy zapytaniach** mierzy teraz stan netto po pauzie 2 s po serii zapytań (a nie w trakcie): "ostatnia seria", "od pierwszego zapytania" i "najgorsza seria", obok największego zajęcia w trakcie zapytania, spadku bloku i najmniejszego wolnego stosu serwera.

Wydanie dbb889e (5.12.2026): serwer pilota na esp_http_server, C7 (pokaz ekranów), C9 (pobór prądu i koszt), pomiary pierwszego pobrania i pamięci netto, mapa (morze z batymetrii, noc z górnymi 5% diod lądu, data w beżu), a z wcześniejszych etapów Pilota 2.0: A, C8, C4, C12, B, C1.

### Pliki dodatkowe spolki.json i kalendarz.json: pamięć (5.12.2026, na sprzęcie nieuruchomione)

Zasady (opis i harmonogram: `docs/09_odswiezanie.md`, sekcja "Pliki dodatkowe"): osobne połączenie TLS dla każdego pliku, po `dane.json`, nigdy równolegle z nim ani z F8; zgoda według BIEŻĄCEJ pamięci wewnętrznej (wolna co najmniej 26 KB, największy blok 16 KB od 6.12.2026, z realnego kosztu połączenia 11 KB; wcześniej jak dla F8: 36 KB i 20 KB, `docs/09_odswiezanie.md`), sprawdzana po zajęciu blokady TLS (czyli po zamknięciu połączenia F8) tuż przed połączeniem; brak pamięci to odłożenie (2, 5, potem 10 minut), nigdy restart ani błąd w liczniku C-07; plik uszkodzony albo starszy od posiadanego niczego nie zmienia.

**Koszt pamięci.** Pomiar na komputerze (program z licznikiem `operator new`, 64-bitowy, bez tekstu pliku; na ESP32 wskaźniki i `std::string` są mniejsze, więc tam mniej): `SpolkaPosition` 96 B, `CalEvent` 88 B. `parseSpolki` na `mock/spolki.json` (5719 B): 4056 B trwale, szczyt 4824 B (wektory rosną podwajaniem: 32 miejsca na 20 spółek i 8 na 7 akcji). `parseCalendar` na `mock/kalendarz.json` (5918 B, 32 wpisy): 3072 B trwale, szczyt 4288 B. Do tego tekst pliku w `std::string` (rośnie przez dopisywanie kawałków, więc chwilowo do ok. 2 razy rozmiar pliku, do 12 KB), zwalniany po wczytaniu. Szacunek (nie pomiar): na tablicy cały model i tekst idą do PSRAM (`ModelInPsram`, próg 16 B; tekst powyżej 2 KB idzie do PSRAM zawsze), więc pamięć wewnętrzna dostaje tylko koszt połączenia TLS (zmierzony wcześniej ok. 18 KB, chwilowo) i kilka małych obiektów. Trwale w PSRAM: ok. 4 KB (spółki) i ok. 3 KB (kalendarz), przy wymianie nowa treść powstaje obok starej (szczyt ok. 8 KB i 6 KB w PSRAM), po oddaniu blokady rysowania stara jest zwalniana. Test hostowy `pliki_dodatkowe_dane_json_nie_gubi_wskaznikow_na_pliki_dodatkowe` i testy kolejki nie mierzą pamięci: odczyt "po pobraniu" z Diagnostyki na tablicy rozstrzygnie.

**Rozmiar plików.** Mock: 5719 B i 5918 B, oba poniżej celu 8 KB. Plik prawdziwy ma być niewiele większy; odpowiedź dłuższa niż 16 KB jest odrzucana jako błąd (`kExtraMaxBody`).

**Co zostaje do sprawdzenia na sprzęcie:** czy przy normalnej pracy (50 KB wolnych, największy blok ok. 30 KB, wg odczytu 9ed7016) zgoda prawie zawsze przechodzi i ile jest odłożeń (wiersz "Pobieranie spolki.json" i "kalendarz.json" w Diagnostyce), czy wymiana pliku nie zostawia pamięci (pamięć po pobraniu, pierwsze i kolejne), czy ponowne otwarcie połączenia F8 po naszym pobraniu nie daje zauważalnych przerw w samolotach, czy wolny stos pobierania (10 KB) wystarcza przy wczytywaniu.

### Pamięć pilota po 269 zapytaniach (odczyt z wydania cdb59ff, 1 h 18 min) i poprawka z 5.12.2026

Odczyt: netto od pierwszego zapytania -15 948 B, ostatnia seria -6 852 B (powinno być około 0), największy wolny blok 30 do 15 KB, bloki wolne 12 do 26, minimum od startu 24 KB (wcześniej 27-28 KB). Pobranie danych potrzebuje bloku około 12 KB, więc margines znikał.

**Co w kodzie rozdrabniało pamięć wewnętrzną (próg PSRAM to 2 KB, więc wszystkie małe napisy i wektory szły do pamięci wewnętrznej):**

1. `firmware/src/tablica/main.cpp`, blok "Raz na sekundę stan dla strony pilota": co sekundę powstawał nowy `PilotStatus` (kilkanaście napisów i 11 wektorów, w tym 9 wektorów napisów budowanych przez `push_back`, czyli realokacje 1, 2, 4, 8 elementów), a `pilotReport` kopiował go do drugiego obiektu. Kilkadziesiąt alokacji i zwolnień małych bloków co sekundę, przeplatanych z innymi (WiFi, TLS, pobieranie). Ten ruch nie zależy od liczby zapytań, ale licznik wolnej pamięci mierzący serię zapytań widzi go razem z nimi.
2. `pilot_serwer.cpp`, każde zapytanie o stan: `status = reported` (kopia całego stanu), kopia wektora dziennika awarii, `pilotMemory.clear()` i `push_back` napisów od nowa; `headerValue` i `queryArg` zwracały `std::string` (ciasteczko ma 38 znaków, więc osobny blok przy każdym zapytaniu), `sendJson` z literałem dłuższym niż 15 znaków tworzył tymczasowy napis, `put()` w JSON wołał `std::to_string`, dziennik awarii był czytany z pamięci nieulotnej co 5 s.
3. Wiersze Diagnostyki spółek i kalendarza (`spolkiDiagnostics`, `undated`) były budowane od nowa co sekundę, choć zmieniają się najwyżej przy pobraniu.

Nie mam dowodu, że to jedyna przyczyna. Wartość "od pierwszego zapytania" obejmuje też 78 minut pracy (pobrania, wiersze historii pamięci, pliki dodatkowe), więc nie jest czystym zużyciem na zapytania. Dla serii zapytań są jeszcze kandydaci, których na komputerze nie da się sprawdzić (niżej).

**Poprawka (kod napisany, na sprzęcie nieuruchomiony):**

- `firmware/logika/linie.h`: `LineList`, lista wierszy z pulą napisów. `clear()` niczego nie zwalnia, `push_back` wpisuje tekst do istniejącego napisu (pojemność zostaje), kopiowanie wpisuje w miejscu. Wszystkie listy wierszy stanu (`stalls`, `memHistory`, `memStages`, `taskStacks`, `pilotMemory`, `fetchHistory`, `crashLog`, `spolkiDiag`, `calendarUndated`) mają ten typ.
- `PilotStatus::recycle()`: stały obiekt stanu w pętli rysowania (`static`), co sekundę wypełniany od nowa bez zwalniania i alokacji. Listy z danych (kwarantanna, spółki, kalendarz) odświeżane co 10 s zamiast co sekundę.
- `firmware/logika/pilot_odpowiedz.{h,cpp}` (przenośne, ta sama ścieżka co na tablicy): `judgeRequest` (adres, nagłówki polecenia, parowanie) i `StatusBuffer` (stan do pokazania plus bufor JSON o stałej pojemności 20 KB, `kStatusJsonCapacity`, jeden blok w PSRAM). Zapytanie o stan wpisuje wartości chwilowe do stałego stanu i buduje JSON pod blokadą stanu (kilka ms), a wysyła już bez blokady.
- `pilot_serwer.cpp`: nagłówki i parametry adresu idą do buforów na stosie (`admit`, `queryArg`), bez `std::string`; stałe odpowiedzi bez tymczasowych napisów; dziennik awarii czytany z pamięci nieulotnej tylko po zmianie. Zbyt długi nagłówek Origin jest teraz odrzucany (wcześniej uchodził za brak).
- `put()` w JSON przez `snprintf` zamiast `std::to_string`.

**Nowe wiersze Diagnostyki (sekcja pamięci pilota):** "bufor odpowiedzi stanu": ostatnia odpowiedź, szczyt, pojemność, zmiany pojemności, liczba zbudowanych, wiersze w rezerwie (bajty w napisach list wierszy). W wierszu zapytań doszły: netto po 130 s ciszy (po wygaśnięciu połączeń w TIME_WAIT lwIP: 2 x MSL = 120 s, a nie 60 s jak zakładano do 6.12.2026) oraz liczba otwartych gniazd teraz i najwięcej naraz.

**Test na komputerze** (`tests/test_wytrzymalosc.cpp`, licznik `operator new`): 500 zapytań o stan przez te same funkcje co na tablicy (`judgeRequest`, `StatusBuffer::build`), z obiegiem pętli co 10 zapytań, po rozgrzewce 70 obiegów. Sprawdza: netto 0 B, żywe alokacje bez zmian także w trakcie, 0 alokacji w zapytaniach i w obiegach, ten sam wskaźnik bufora JSON, pojemność bez zmian. Drugi test dowodzi, że licznik widzi dawny sposób (nowy obiekt stanu na obieg): co najmniej 20 alokacji na obieg. Wynik (5.12.2026, zig, 284 testy, 0 nieudanych): 500 zapytań, netto 0 B, 0 żywych alokacji więcej, 0 alokacji w zapytaniach i w 50 obiegach pętli; bufor JSON 16 KB (pojemność 16391 B w tej bibliotece), największa odpowiedź 12 798 B (zapas ok. 3,5 KB, zmian pojemności 0), listy wierszy w rezerwie 10 258 B. Dawny sposób (nowy obiekt stanu na obieg): 78 alokacji na obieg w tym samym teście, czyli ok. 78 małych bloków na sekundę w pamięci wewnętrznej tablicy. Uwaga: największa odpowiedź zbliża się do 16 KB przy pełnych listach, więc kolejne wiersze Diagnostyki trzeba liczyć z tym limitem (po przekroczeniu bufor urośnie raz i licznik "zmian pojemności" to pokaże).

**Czego nie da się sprawdzić na komputerze:** fragmentacji sterty wewnętrznej ESP-IDF (rozmieszczenie bloków zależy od całego programu), zachowania esp_http_server (sesje, keep-alive, `lru_purge_enable`, zamykanie gniazd), lwIP (bloki kontrolne połączeń, TIME_WAIT), TLS. Hipoteza do sprawdzenia: bloki połączeń zamkniętych przez telefon wracają dopiero po około 60 s, co zawyża "netto po pauzie 2 s"; rozstrzygnie nowy odczyt "po 130 s ciszy".

**Co odczytać z Diagnostyki po wgraniu i proponowany próg:** seria 500 zapytań (odświeżanie strony co sekundę przez 8 minut), potem 130 s przerwy bez dotykania pilota. Zaliczone, gdy: netto po 130 s ciszy bliskie 0 (do około 1 KB), największy wolny blok bez spadku w całej serii, bloki wolne nie rosną ponad kilka, "zmiany pojemności" bufora odpowiedzi równe 0, "wiersze w rezerwie" przestają rosnąć po pierwszych minutach, gniazda najwięcej naraz do 4. Jeśli netto po 2 s jest ujemne, a po 70 s bliskie 0, to połączenia w TIME_WAIT, nie wyciek; wtedy do rozważenia zamykanie połączenia po odpowiedzi zamiast keep-alive (kosztem nowego połączenia przy każdym zapytaniu). Jeśli i po 70 s zostaje ujemne, szukać dalej w httpd i lwIP albo w pobraniach (wiersze "pamięć po pobraniu").



## Diagnostyka po 4 h 33 min: ubytek pamięci i pilot (6.12.2026)

Odczyt z tablicy (aef37bd): wolne co 10 min 36 KB (100 min) -> 31 KB (270 min), najmniej od startu 20 -> 14 KB, "po pobraniu" 34, 33, 32, 31, 31 KB, bloki zajęte 585 -> 609 do 180 min i potem stałe, bloki wolne 21 -> 29. Pilot: 93 zapytania, "po 70 s ciszy" -4792 B, od pierwszego zapytania -14900 B.

**Przyczyna ubytku (z kodu, bez pomiaru na sprzęcie).** Zatrzymanie się wszystkiego na 180 min (zajęte bloki) i na 5. pobraniu (wolne po pobraniu) wskazuje na rosnące do pełna listy, nie na wyciek na pobranie. Takie listy to: historia pamięci (`kMemHistory` 18 wpisów co 10 min = 180 min), ostatnie pobrania (5), etapy startu, zacięcia klatek, wiersze stanu pilota. Każdy wpis był osobnym napisem (ponad 15 znaków, poniżej progu PSRAM 2 KB, więc w pamięci wewnętrznej), tworzonym dopiero przy pierwszym użyciu slotu, w trzech kopiach: `main.cpp`, `PilotStatus` pętli i `StatusBuffer` pilota. Szacunek: ok. 20 wierszy x 100-250 B x 2-3 kopie to kilka KB i kilkadziesiąt bloków, zgodnie z odczytem (-5 KB, +24 bloki netto; różnica to rozdrobnienie). Drugi, mniejszy składnik: zbieranie odpowiedzi HTTP przez `append()` od pustego napisu (ok. 7 realokacji poniżej 2 KB na plik) i `configTime()` przy każdym pobraniu.

**Poprawka.** Sloty rezerwowane raz na starcie w PSRAM i skracanie dłuższych wierszy (`tekst_pierscien.h`, `LineList::reserve`, `PilotStatus::reserveDiagnostics`, wołane w zakresie `ModelInPsram` z licznikiem zagnieżdżeń, `firmware/src/tablica/pamiec_modelu.h`), `BodyCollector` (`odpowiedz_http.h`), nagłówek `Authorization` z bufora na stosie, `configTime` najwyżej co 2 h. Test: `pobieranie_200_cykli_wszystkich_plikow_netto_zero_w_pamieci_wewnetrznej` (pamięć wewnętrzna netto 0 B i 0 nowych bloków po 200 cyklach).

**Pilot.** TIME_WAIT po stronie, która zamyka pierwsza, trwa w lwIP 2 x MSL (MSL domyślnie 60 s, `CONFIG_LWIP_TCP_MSL`), czyli 120 s. Poprzedni pomiar po 70 s był więc za wczesny: pozostałe -4,8 KB to połączenia z ostatnich ok. 50 s serii, jeszcze w TIME_WAIT. Około 160 B na zapytanie (14900 / 93) pasuje do rozmiaru bloku kontrolnego połączenia, czyli prawie każde z 93 zapytań kończyło się zamknięciem przez serwer (lub resetem). Kto zamyka, pokaże nowy licznik w `close_fn`. `Connection: close` w odpowiedziach NIE rozwiązuje problemu, tylko go pogarsza: po zamknięciu przez serwer po każdej odpowiedzi TIME_WAIT trafia do tablicy przy każdym zapytaniu. Gdy licznik pokaże, że zamyka serwer, kandydaci to wypieranie najstarszego gniazda przy pełnej tablicy (`lru_purge`, `kMaxSockets` 4, a przeglądarka otwiera do 6 połączeń) oraz klienty wysyłające `Connection: close` (skrypty, `curl`, `urllib`). Zmierzyć na sprzęcie: wiersz "zamknięcia połączeń pilota" i "po 130 s ciszy".
