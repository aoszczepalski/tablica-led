# Audyt C: firmware, pamięć, pilot i bezpieczeństwo (5.12.2026)

Gałąź `audyt-firmware`, stan kodu: 8ae3e11. Audyt bez sprzętu: z kodu, z `docs/` i z liczb z ostatnich odczytów Diagnostyki (`docs/00_stan.md`, `docs/11_odpornosc.md`). Nic nie zostało uruchomione na tablicy, więc wszystko, co wymaga płytki, jest oznaczone jako **niesprawdzone** albo **szacunek**.

Co policzyłem na komputerze (rdzeń jest ten sam co na tablicy): pobór prądu każdego ekranu i heat map przez ogranicznik, rozmiary buforów w PSRAM (`sizeof`), liczbę pobrań na dobę z `minutesToNextFetchNearOpens` na `mock/dane.json`. Skan historii git robiłem wzorcami, bez wypisywania znalezisk. Zmiana w repo: jeden nowy test (`tests/test_prad_ekrany.cpp`), pełny przebieg `tools/testy.py --bez-golden`: 216 testów, 0 nieudanych. Kodu tablicy nie zmieniałem.

Skala wagi: **krytyczne** (grozi uszkodzeniem lub utratą działania), **ważne**, **drobne**, **pomysł**. Koszt: mały, średni, duży.

## 1. Pięć najważniejszych ustaleń

1. **F8 na żywo wyłączy się samo przy obecnych liczbach pamięci** (C-01). Próg 30 KB jest porównywany z minimum od startu, a ostatni odczyt to 27-28 KB.
2. **Pamięć wewnętrzna: da się odzyskać ok. 38 KB bez zmiany wyglądu** (C-02): 24,6 KB to statyczny bufor klatki, który najpewniej leży w pamięci wewnętrznej, do tego 4,4 KB zadanie "liczenie" tworzone zawsze i 4 KB nadmiaru w stosie pobierania. To wystarcza na 7 bitów z zapasem, a 8 bitów jest na granicy (szacunek).
3. **Pętla rysowania nie ma watchdoga** (C-03). Zawieszenie jej zamraża obraz na zawsze i nic nie restartuje płytki.
4. **Ekran PIN i parowanie są otwarte dla całej sieci domowej** (C-04): każdy w sieci może bez uwierzytelnienia i bez limitu wywoływać ekran PIN (zasłania całą tablicę), a zgadywanie PIN-u ma ok. 0,7% szans na dobę. Telefonu nie da się wylogować pojedynczo ani z portalu (C-05).
5. **Ogranicznik prądu działa poprawnie na każdym ekranie, także na heat mapach** (sprawdzone testem na komputerze, C-10). Model domyślny jest konserwatywny (pełna biel 16 A wobec 11,5 A zmierzonych), ale twardy sufit 4,0 A jest nadal modelowy do czasu kalibracji watomierzem.

## 2. MAPA PAMIĘCI

### 2.1 Pamięć wewnętrzna (ESP32-S3, sterta wewnętrzna i pamięć statyczna)

Domyślny tryb: 6 bitów, podwójny bufor DMA (`DeviceConfig::panelMemory = 1`, `pamiec.cpp:72`). Rozmiary w KB.

| Kto | KB | Pomiar czy szacunek | Skąd |
|---|---|---|---|
| Bufory DMA paneli, 6 bitów, 2 bufory | ok. 104 | wzór biblioteki (256 x 16 x 6 x 2 B x 2 + deskryptory); dokładną liczbę podaje Diagnostyka w polu "bufory DMA zajęły" | `panele.cpp:75-93`, `docs/11` pkt 5a |
| Statyczny `FrameBuffer frame` (24 592 B) | 24,6 | `sizeof` zmierzony na komputerze; **że leży w pamięci wewnętrznej, to wniosek** (zwykła zmienna globalna bez `EXT_RAM_BSS_ATTR`); nie jest w liczbach wolnej sterty, bo leży w .bss | `main.cpp:63` |
| Stos pętli rysowania (`loopTask`) | 16 | z kodu | `main.cpp:46` |
| Stos pobierania | 10 | z kodu; zapas zmierzony 6,2 KB | `main.cpp:408` |
| Stos serwera `httpd` | 7 | z kodu; zapas jest w polu "stos serwera wolny min" | `pilot_serwer.cpp:435` |
| Stos nadzoru | 6 | z kodu; zapas zmierzony 2,9 KB | `pilot_serwer.cpp:520` |
| Stos zadania pilota | 5 | z kodu | `pilot_serwer.cpp:594` |
| Stos zadania "liczenie" (drugi rdzeń Mandelbrota) | 4 | z kodu; tworzony zawsze, także gdy Mandelbrot jest wyłączony | `rdzenie.cpp:26`, `main.cpp:401` |
| Stos zadania "samoloty" | 8 | z kodu; tylko po pierwszym pokazie F8 | `samoloty.cpp:241` |
| Zadania systemowe (tcpip, WiFi, esp_timer, zdarzenia, mDNS, idle) | ok. 20 | **szacunek**, bez odczytu | konfiguracja bibliotek |
| WiFi, lwIP, DNS, SNTP (po pierwszym użyciu) | ok. 40 | pomiar: 99 do 59 KB przy pierwszym pobraniu | `docs/11` pkt "po teście 9ed7016" |
| Dryf po pilocie i pobraniach | ok. 9 | pomiar: 59 do 49-50 KB | tamże |
| Przejściowo: połączenie TLS | ok. 18 | pomiar (b5d7e5c: 18 KB na połączenie) | `docs/11` pkt 5b |
| **Wolne przed pobraniem** | **49-50** | pomiar (9ed7016) | `docs/00_stan.md` |
| Największy wolny blok | 30 | pomiar | tamże |
| Minimum od startu | 27-28 | pomiar | tamże |

Bilans nie sumuje się dokładnie, bo nie znam całkowitej sterty po starcie (szacunek ok. 258 KB: 123,9 KB wolnych po panelach w trybie 8 bitów, wynik z `docs/11` pkt 5, plus ok. 134 KB tych buforów). Sumę zamknie odczyt etapów "start" i "po panelach" z Diagnostyki (lista odczytów w pkt 5). Rząd wielkości się zgadza: 258 - 104 - 48 (stosy własne bez F8) = 106, a zmierzone było 99 KB przed pierwszym pobraniem.

### 2.2 PSRAM (8 MB)

| Kto | KB | Skąd |
|---|---|---|
| `RenderCache` | 98,8 | `ps_malloc`, `main.cpp:392`; `sizeof` zmierzony |
| Warstwy F5 | 388,9 | `xmasLayersSize()`, `main.cpp:395`; zmierzone |
| Warstwy Mandelbrota | 50,2 | `mandelbrotLayersSize()` |
| Warstwy F8 (po pierwszym pokazie) | 90,1 | `f8LayersSize()` |
| F8: `Planes` (ruch 22 KB, bufor odpowiedzi 64 KB, trasy) | ok. 100 | `samoloty.cpp:236`, `kF8MaxReply`; część zmierzona, część szacunek |
| Historia klatek paneli (2 x 24,6) | 49,2 | `panele.cpp:99` |
| Model danych (`board`) i wczytywanie | ok. 20-60 | szacunek (próg 16 B w `ModelInPsram`) |
| Pobranie: ciało odpowiedzi 17-30 KB, w tym kopie przy dopisywaniu | do ok. 60 chwilowo | szacunek |
| mbedTLS: 2 duże bufory | 32 | pomiar (b5d7e5c) |
| Bufor JSON pilota | 8 | `pilot.cpp:statusJsonInto` |
| **Razem** | **ok. 0,8-1,0 MB z 8 MB** | PSRAM nie jest ograniczeniem |

### 2.3 Tryby głębi koloru: ile kosztują i czy się zmieszczą

Koszt bufora DMA to 256 x 16 x bity x 2 B x 2 bufory plus ok. 3 KB deskryptorów (wzór z `docs/11`, zgadza się z pomiarem 134 KB dla 8 bitów). Względem dzisiejszych 6 bitów (podwójny bufor):

| Tryb | DMA | Różnica względem 6 bitów | Minimum od startu dziś, gdyby tylko to zmienić | Z odzyskiem z C-02 (ok. 38 KB) |
|---|---|---|---|---|
| 6 bitów | ok. 104 KB | 0 | 27-28 KB (pomiar) | ok. 65 KB (szacunek) |
| 7 bitów | ok. 118 KB | -14 KB | ok. 14 KB (szacunek) | ok. 52 KB (szacunek) |
| 8 bitów | ok. 134 KB | -30 KB | ok. -2 KB: nie zadziała (zgadza się z pomiarem 8 bitów: 1-2 KB i błąd połączenia) | ok. 36 KB (szacunek) |

Wniosek: **7 bitów bez odzysku się nie zmieści**, z samym odzyskiem z C-02 mieści się z zapasem większym niż dziś. **8 bitów** po odzysku wychodzi na papierze lepiej niż dziś (ok. 36 KB minimum), ale każdy składnik odzysku ma niepewność, a nadal nie ma celu 33 KB z `docs/pilot2/ocena.md` w razie niepowodzenia któregokolwiek. Proponuję kolejność: najpierw tanie kroki z C-02 i odczyt, potem decyzja, czy ciemne gradienty w ogóle uzasadniają 7 lub 8 bitów (`docs/img/glebia_koloru_8_vs_6.png`).

## 3. Ustalenia

### C-01. F8 na żywo wyłącza się samo przy obecnych liczbach pamięci

- **Obszar:** pamięć, F8. **Waga:** ważne (funkcja hobby, ale z obecnymi liczbami nie ruszy).
- **Dowód:** `samoloty.cpp:145` porównuje `heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)` z `kF8MinFreeInternal` = 30 KB (`f8_siec.h:17`). To jest minimum **od startu płytki**, więc nigdy nie rośnie, a po wejściu w stan `disabled` zadanie nie wraca do pracy do restartu. Ostatni odczyt (9ed7016): minimum 27-28 KB (`docs/00_stan.md`).
- **Skutek:** po włączeniu F8 z pilota pierwsze sprawdzenie ustawia `disabled = true`, ekran pokazuje się bez samolotów. Na sprzęcie niesprawdzone (F8 nigdy nie był uruchomiony), to wniosek z liczb.
- **Poprawka:** sprawdzać pamięć przed otwarciem połączenia według **bieżącej** wolnej pamięci i największego bloku (np. wolne co najmniej 36 KB i blok co najmniej 20 KB, bo połączenie TLS kosztuje 18 KB), a nie według minimum od startu. Zmiana progu wymaga decyzji właściciela, bo F8 bierze pamięć obok pilota.
- **Koszt:** mały. **Ryzyko:** F8 razem z pobieraniem może zepchnąć minimum poniżej 10 KB; dlatego po C-02 i z odczytem po godzinie F8.

### C-02. Odzysk pamięci wewnętrznej: gdzie jeszcze (wszystkie liczby to szacunki)

- **Obszar:** pamięć. **Waga:** ważne (to jedyna droga do większej głębi koloru i zapasu).
- **Dowód i skutek, po kolei od najpewniejszego:**

| Krok | Zysk | Koszt | Ryzyko |
|---|---|---|---|
| a) Zadanie "liczenie" tworzyć dopiero przy pierwszym pokazie Mandelbrota (`main.cpp:401` robi to zawsze, a Mandelbrot jest domyślnie wyłączony) | ok. 4,4 KB (stos 4 KB plus blok zadania) | mały | małe, tylko F7 |
| b) Stos pobierania 10 240 do 6 144 B: zmierzony zapas 6,2 KB, czyli użycie ok. 4 KB | 4 KB | mały | średnie: jeden odczyt, bez ścieżki `esp_https_ota`, zostawić 2 KB marginesu |
| c) `FrameBuffer frame` do PSRAM (`ps_malloc` plus `new` jak `RenderCache`) | 24,6 KB | mały | **czas rysowania** w PSRAM, do zmierzenia (dziś Notowania 31 ms, w tym panele 16,5 ms). Najpierw potwierdzić, że bufor jest w pamięci wewnętrznej (plik .map albo wiersz "RAM: used" w logu PlatformIO z GitHub Actions) |
| d) Zadanie pilota (5 KB) scalić z nadzorem (robi tylko tętno co 50 ms, start serwera i restart serwera) | ok. 5,5 KB | średni | średnie: zmienia sposób kontroli serwera |
| e) Stos pętli 16 KB do 12 KB | do 4 KB | mały | odczyt "loopTask: wolne co najmniej" potrzebny najpierw; etykieta w Diagnostyce jest błędna (C-09) |
| f) Własny sdkconfig (WiFi i lwIP, mniej buforów statycznych) | rząd 10-15 KB, **bardzo niepewne** | duży | duże: przejście na kompilację hybrydową (`docs/11` pkt 2 z 5.12) |
| g) Pojedynczy bufor DMA | 52-67 KB | mały | możliwe zakłócenia przy zmianie klatki; dzięki aktualizacji tylko zmienionych diod (`Panels::show`) pokaz może być mniej wrażliwy, ale paski przewijane zmieniają dużo diod: tylko po próbie |

- **Poprawka (propozycja):** a, b, c po kolei, każdy z odczytem Diagnostyki po godzinie. a+b+c to ok. 33 KB, z d ok. 38 KB.
- **Czego nie robić:** stosów w PSRAM (zapis NVS i flash z takim stosem kończy się awarią, to już opisane w `docs/11`), PSRAM jako bufor DMA (8 MHz).

### C-03. Brak watchdoga na pętli rysowania

- **Obszar:** zadania, watchdogi. **Waga:** ważne.
- **Dowód:** w `firmware/` nie ma `enableLoopWDT`, `esp_task_wdt` ani zasilania watchdoga (`grep wdt`: tylko nazwy powodów resetu w `pilot_serwer.cpp:37-39`). Arduino-ESP32 domyślnie pilnuje tylko zadań bezczynności rdzenia 0, a pętla `loop()` chodzi na rdzeniu 1 i nie jest monitorowana (z dokumentacji, nie sprawdzone na płytce). Nadzór (`supervisorTask`) patrzy wyłącznie na tętno serwera pilota.
- **Skutek:** zawieszenie `loop()` (np. `xSemaphoreTake(..., portMAX_DELAY)` na `boardLock` albo `runOnBothCores` czekające na zadanie "liczenie") zostawia na panelach ostatnią klatkę bez końca. Sterownik DMA odświeża ją dalej, więc wygląda jak działająca tablica z nieaktualnym czasem. Nie znalazłem w kodzie ścieżki, która dziś by się zawiesiła (blokady nie są zagnieżdżone, pod blokadami nie ma operacji we/wy), ale zabezpieczenia też nie ma.
- **Poprawka:** licznik klatek (`framesDrawn`) sprawdzany przez zadanie nadzoru; brak zmiany przez 30 s (poza oknami celowego `delay(6000)` i `delay(8000)` z adresem pilota i komunikatem o sieci) zapisuje wpis do dziennika awarii i robi `esp_restart()`. To dokładnie ten sam wzorzec, co sprawdzanie serwera, więc łatwo go dodać.
- **Koszt:** mały. **Ryzyko:** fałszywy restart przy długiej klatce: stąd próg 30 s i wyjątki. Zmienia zachowanie tablicy, więc decyzja właściciela.

### C-04. PIN: ekran PIN i zgadywanie bez uwierzytelnienia

- **Obszar:** pilot, bezpieczeństwo. **Waga:** ważne (dostępność), drobne (włamanie).
- **Dowód:** `/api/pin` (`pilot_serwer.cpp:341-354`) nie wymaga ciasteczka; wymaga tylko nagłówka `X-Pilot` i zgodnego `Host`, które ustawi każdy skrypt w sieci. PIN ma 6 cyfr (`kPinDigits`), ważny 120 s, 5 prób, potem 60 s przerwy (`pilot.h:16-20`). Ekran PIN zastępuje cały obraz (`main.cpp:491-494`).
  - **Wyłączenie obrazu:** urządzenie w sieci domowej (np. zainfekowane IoT) wywołujące `/api/pin` co 2 minuty trzyma ekran PIN przez cały czas.
  - **Zgadywanie:** pętla "pokaż PIN, 5 błędnych prób, 60 s przerwy" daje ok. 7 000 prób na dobę przy 10^6 możliwości, czyli ok. **0,7% szans na dobę** (szacunek z kodu). Atakujący musi być w sieci, a właściciel widzi ekran PIN, ale w nocy lub poza domem nie.
  - **Zablokowanie parowania:** pięć błędnych prób z sieci unieważnia PIN właściciela.
- **Skutek:** ekran nie służy do pokazywania notowań, a obcy w sieci może po czasie sparować się z tablicą (potem steruje nią jak właściciel, w tym wyłącza ograniczenia suwaka, ale **nie** przekroczy sufitu prądu 4,0 A).
- **Poprawka:** (a) rosnące przerwy po kolejnych nieudanych PIN-ach (60 s, 5 min, 30 min, 2 h, zerowane po udanym parowaniu), (b) `/api/pin` nie częściej niż co 10 minut bez udanego parowania, (c) opcjonalnie pokazanie PIN-u dopiero po krótkim naciśnięciu BOOT (wymaga dostępu do płytki, więc raczej nie).
- **Koszt:** mały (logika w `firmware/logika/pilot.cpp`, testowalna na komputerze w `tests/test_pilot_siec.cpp`). **Ryzyko:** właściciel po serii pomyłek czeka dłużej; kompromis, do decyzji.

### C-05. Sesje: brak wygaśnięcia i brak wylogowania z portalu

- **Obszar:** pilot, bezpieczeństwo. **Waga:** ważne, mały koszt.
- **Dowód:** ciasteczko ma 128 bitów losowych (`esp_random`, WiFi włączone, więc generator jest prawdziwy), `HttpOnly; SameSite=Strict; Max-Age` rok (`pilot.cpp:cookieHeaderValue`). Nie ma `Secure` (połączenie HTTP w sieci domowej, nie do uniknięcia). Wylogowanie to wyłącznie `POST /api/wyloguj` z **ważnym** ciasteczkiem (`pilot_serwer.cpp:385`); portal ustawień (BOOT 3 s) nie ma takiego przycisku (`grep pilotsp`: tylko `pamiec.cpp` i serwer). Cztery sloty, najstarszy wypada (`kMaxPaired`).
- **Skutek:** zgubiony lub sprzedany telefon zostaje sparowany do roku albo do czterech następnych parowań; jedyny sposób odwołania to inny sparowany telefon. Ciasteczko przechodzi po WiFi bez szyfrowania aplikacyjnego: osoba z hasłem WiFi (gość) może je przechwycić.
- **Poprawka:** w portalu przycisk "Wyloguj wszystkie telefony" (jedno wywołanie `savePilotTokens("")`), wygaśnięcie np. po 90 dniach z odnowieniem przy użyciu.
- **Koszt:** mały. **Ryzyko:** małe.

### C-06. Limit nagłówków HTTP 512 B a Chrome na Androidzie

- **Obszar:** pilot. **Waga:** ważne, **do zmierzenia**.
- **Dowód:** `CONFIG_HTTPD_MAX_REQ_HDR_LEN` jest wpisany do etapów startu (`pilot_serwer.cpp:516`), wartości nie znam; domyślnie w ESP-IDF to 512 B na **wszystkie** nagłówki razem. Przeglądarki na Androidzie wysyłają `Sec-CH-UA*`, `Sec-Fetch-*`, `Referer`, `Cookie`, `Origin`, `X-Pilot`, co łatwo przekracza 512 B; wtedy `esp_http_server` odpowiada 431. Kod pilota przyjmuje nagłówek do 700 B (`headerValue`, `pilot_serwer.cpp:103`), więc jest niespójny z limitem. To ten sam punkt, który `docs/00_stan.md` ma jako "limit nagłówka HTTP".
- **Skutek:** pilot może działać na Safari z iPhone'a (właściciel testuje) i nie działać na Chrome z Androida. **Niesprawdzone.**
- **Poprawka:** odczyt wartości z Diagnostyki i próba z Chrome Android; jeśli 512, to własny sdkconfig (duży koszt) albo skrócenie nagłówków po stronie strony: usunięcie niepotrzebnego `X-Pilot` na GET, ale POST go potrzebuje.
- **Koszt:** mały do dużego, zależnie od odczytu.

### C-07. Częstość pobierania, TLS, ETag

- **Obszar:** pobieranie. **Waga:** drobne, pomysł.
- **Dowód i liczby:**
  - **ETag i 304 już są** (`siec.cpp:114` ustawia `If-None-Match`; `pobieranie.cpp:10` klasyfikuje 304). Odpowiedź 304 nie ma ciała i nie liczy się do limitu zapytań GitHuba (z dokumentacji GitHuba, nie sprawdzone na tablicy). ETag jest tylko w pamięci RAM zadania pobierania, więc po restarcie pierwsze pobranie jest pełne.
  - **Ile razy na dobę:** `minutesToNextFetch` daje 30 minut, a `minutesToNextFetchNearOpens` skraca do 5 minut w oknach 35 minut po otwarciu rynków z paska (PL, DE, US, JP, KR) i wokół terminów z pliku (fixingi, publikacje rentowności). Symulacja na `mock/dane.json` (bez terminów z pliku, których mock nie ma): **72 pobrania na dobę** w dzień roboczy z sesjami, 48 bez nich. Z terminami z prawdziwego pliku liczba rośnie; **górna granica to 288 na dobę** (stałe okno 5 minut). Prawdziwej liczby nie znam, plik prywatny; potrzebny licznik (pkt 5).
  - Zasoby: każde pobranie to WiFi (jeśli pilot wyłączony: włączenie i wyłączenie modułu), SNTP z `delay(1000)`, uścisk dłoni TLS (ok. 18 KB wewnętrznej na 1-2 s czasu procesora na rdzeniu 0). Pamięć po pobraniach jest stabilna (33-34 KB po każdym w teście 19f6ff7, 49-50 KB w 9ed7016), więc wycieku TLS nie widać.
  - Automat budzi cron-job.org co 10 minut i buduje nowy plik najwcześniej po 25 minutach (`docs/09_odswiezanie.md`), więc w oknie 5-minutowym co najmniej co druga odpowiedź to 304.
- **Skutek:** brak problemu ze stabilnością w pomiarach z pilotem. **Tryb bez pilota** (WiFi włączane i wyłączane przy każdym pobraniu, do 288 razy na dobę) **nie był nigdy mierzony**: to ten tryb ma większe ryzyko fragmentacji.
- **Poprawka (pomysł):** `kOpenFetchMinutes` 5 do 10 minut, jeśli pipeline i tak publikuje rzadziej (decyzja o opóźnieniu nowej wartości o maksymalnie 10 minut); wznawianie sesji TLS i keep-alive nie dają zysku przy wyłączanym WiFi. Licznik pobrań na dobę (200, 304, błędy) w Diagnostyce (mały koszt, tylko odczyt).
- **Koszt:** mały. **Ryzyko:** małe.
- **Heat mapy:** `heatmapy.json` nie jest pobierany przez firmware (`grep` po `firmware/`: brak), więc nie ma tu jeszcze kosztu drugiego TLS na cykl. Gdy się pojawi, najlepiej scalić z `dane.json` albo pytać tylko wtedy, gdy ekran jest w planie.

### C-08. Zapisy do flash i zużycie

- **Obszar:** flash. **Waga:** drobne (brak problemu), z jednym błędem logicznym.
- **Dowód i liczby (szacunek z kodu, bez pomiaru):**
  - `/dane.json` (LittleFS, partycja 1,5 MB, ok. 368 bloków): zapis tylko przy nowych danych (`store`: pomija identyczną treść, plik tymczasowy i zmiana nazwy). Maksymalnie ok. 48 zapisów na dobę po ok. 17 KB (mock, prawdziwy plik większy). To rzędu 500 wymazań bloków na dobę na 368 bloków, czyli ok. 1,3 na blok na dobę, wobec 100 tys. cykli: **rząd setek lat**.
  - NVS: ustawienia tylko z portalu i przy `saveChangePalette` (z pilota, raz na polecenie), `saveLastIp` tylko przy zmianie adresu. Dziennik awarii: wpis przy zdarzeniach nadzoru, a gdy WiFi jest zerwane, jedna zapisywana próba na minutę (`pilotLogEvent(merge)`, `pilot_serwer.cpp:626`). Wpis ma do ok. 2,4 KB; to ok. 1,6 zapisu na wymazaną stronę NVS przy 16 stronach. **Doba bez WiFi z pilotem: ok. 1 440 zapisów, ok. 900 wymazań na 16 stron, ok. 56 na stronę na dobę**; do 100 tys. cykli to ok. 5 lat nieprzerwanej awarii. Normalnie zapisów w ciągu doby jest zero.
  - Zasilanie w trakcie zapisu: `dane.json` bezpieczne (stary plik zostaje), `siec` w jednym kluczu z sumą, reszta ustawień pojedynczymi kluczami (opisane w `docs/11` pkt 4). Zgadzam się z opisem.
- **Błąd logiczny (drobne):** `pilotFillLogTimes()` (zadanie pobierania, raz) i `pilotLogEvent()` (nadzór) robią odczyt, zmianę i zapis tego samego klucza `awarie` bez wspólnej blokady, więc jeden wpis może zniknąć. Poprawka: wspólna blokada na dziennik. Koszt mały, ryzyko małe.

### C-09. Etykiety stosów w Diagnostyce są błędne

- **Obszar:** diagnostyka. **Waga:** drobne.
- **Dowód:** `main.cpp:657-658` ma stałą tablicę: `loopTask 8192` (jest 16 384, `main.cpp:46`), `pilot 10240` (jest 5 120, `pilot_serwer.cpp:594`), a stosu zadania `httpd` (7 168) nie ma wcale. Zapas ("wolne co najmniej") jest odczytywany poprawnie, ale podpisany rozmiar jest zły.
- **Skutek:** decyzja o zmniejszaniu stosów (C-02 b, e) oparta na złej etykiecie. **Poprawka:** poprawić trzy wartości i dopisać `httpd` (kod tablicy, kompilacja tylko w CI, więc zostawiam do decyzji i wydania). Koszt mały.

### C-10. Ogranicznik prądu 3,5 A i sufit 4,0 A

- **Obszar:** prąd. **Waga:** drobne (działa), jedna rzecz do zmierzenia.
- **Dowód:** ogranicznik liczy z **klatki**, nie z nazwy ekranu (`power_estimate.cpp`, `limitedBrightness`), więc dla każdego ekranu i dla heat map działa tak samo. Wołają go: pętla (`main.cpp:510`), `showLines`, portal (`portal.cpp:115`) i program testowy. Dodałem test `ogranicznik_pradu_na_kazdym_ekranie_i_heat_mapach` (`tests/test_prad_ekrany.cpp`): każdy ekran, cztery plansze heat map, pełna biel; po ograniczniku szacowany prąd nie przekracza `effectiveLimitAmps` (min z ustawień i 4,0 A), przy 6 i 8 bitach, dla ustawień 3,5, 4,0 i 5,0 A, dla modelu domyślnego i skalibrowanego (5,15 W i 11,4 W). Przechodzi.
  - Prąd przy 100% jasności bez ogranicznika (model domyślny, 6 bitów; liczone na komputerze): Notowania 1,54 A, Mapa 3,32 A, Księżyc i niebo 1,53 A, Układ 1,55 A, F5 4,54 A (do 72%), F7 Mandelbrot 4,33 A w tej klatce (do 76%), F8 bez danych 3,63 A (do 95%), **heat: S&P 3,31 A, WIG 3,68 A (do 93,7%), STOXX 3,05 A, krypto 2,27 A**. Pełna biel: 16,8 A, ogranicznik daje 20% (przy limicie 3,5 A: 16,9%).
  - Test symulatora w `tools/testy.py` mierzy też F5 do 6,2 A i Mandelbrota do 11,8 A, z jasnością po ograniczniku co najmniej 50% i 24,5%.
  - **Model domyślny jest konserwatywny.** Pomiar z 2.12.2026 daje spoczynek 0,93 A i pełną biel 11,5 A (`docs/02_sprzet.md:119-120`), model domyślny ma 0,8 A i 16 A (`settings.h`). Przy limicie 3,5 A model domyślny dopuszcza 16,9% bieli, co według pomiaru to ok. 2,9 A, czyli zapas ok. 17%. Spoczynek model niedoszacowuje o 0,13 A (nieistotne). Po wpisaniu 5,15 i 11,4 W w portalu (`calibratedPower`) szacunek pokrywa się z pomiarem w punkcie szarego 96, a przy pełnej bieli jest ekstrapolacją 10-krotną z jednego punktu.
  - **Czy kalibracja jest wpisana na tablicy:** nie wiem. `docs/INSTRUKCJA.md:69` ją zaleca, a w `docs/00_stan.md` nie ma potwierdzenia. Rozstrzyga pole `idleAmps` w Diagnostyce/stanie (0,80 = model domyślny, 0,93 = skalibrowany).
  - Brak liczby: portal przyjmuje limit do 4,5 A (`konfiguracja.cpp:245, 382`), a sufit to 4,0 A (`power_estimate.h:15`), więc wartości 4,1-4,5 w polu nic nie zmieniają. To nieszkodliwe, ale mylące: **drobne**, poprawka to etykieta "1-4" (zmiana tekstu, nie robiłem).
  - NaN: zła wartość daje sufit lub zero jasności (`!(perPercent > 0)`), zgodnie z kodem.
- **Skutek:** na papierze każdy ekran, w tym heat mapy, mieści się w 3,5 A (model) i 4,0 A (sufit). Rzeczywisty prąd zależy od zgodności modelu z panelami, a **twardy sufit jest nadal modelowy** (`docs/pilot2/ocena.md`, `docs/00_stan.md`).
- **Poprawka:** kalibracja watomierzem i próba ekranem F5 na 100% (odczyty w pkt 5). Koszt mały.
- **Heat mapy w firmware:** `heatEnabled` nie jest wczytywane z NVS, a `heatmapy.json` nie jest pobierany (`docs/13_heat_mapy.md` to przyznaje), więc polecenie pilota `heat` pokaże dziś na tablicy ekran bez danych (`applyCommand` nie sprawdza `heatEnabled`). To zamierzone na tym etapie, ale warto o tym wiedzieć przy testowaniu. **Waga: drobne.**

### C-11. Zadania FreeRTOS, wyścigi, blokady

- **Obszar:** zadania. **Waga:** drobne, jedno ważne w C-03.

| Zadanie | Rdzeń | Priorytet | Stos | Co robi |
|---|---|---|---|---|
| `loopTask` (rysowanie) | 1 | 1 (Arduino) | 16 KB | klatki, panele, ogranicznik, stan pilota |
| pobieranie | 0 | 1 | 10 KB | WiFi, SNTP, TLS, parsowanie, zapis pliku |
| pilot | 0 | 1 | 5 KB | start serwera, tętno co 50 ms |
| httpd | 0 | 1 | 7 KB | wszystkie zapytania pilota, jedno zadanie |
| nadzor | 0 | 1 | 6 KB | WiFi, mDNS, restart serwera, dziennik awarii |
| liczenie | 0 | 1 | 4 KB | druga połowa Mandelbrota |
| samoloty | 0 | 1 | 8 KB | F8, po pierwszym pokazie |

Wszystko co sieciowe jest na rdzeniu 0 z równym priorytetem 1, rysowanie samo na rdzeniu 1. Wnioski z kodu:

- **Czy coś zagłodzi rysowanie:** pętla czeka tylko na `boardLock` (trzymany przez pobieranie kilka mikrosekund do milisekund na zamianę `board`, bez operacji we/wy) i na blokadę pilota (kopia stanu, bez we/wy). Wyjątek: zapis do flash (LittleFS, NVS) zatrzymuje na chwilę obie jednostki, ale DMA paneli chodzi dalej sam, więc obraz się nie rwie, najwyżej zwalnia klatka. Mandelbrot czeka na zadanie "liczenie" (rdzeń 0), które dzieli czas z TLS: czas klatki F7 się wydłuża podczas pobierania (do zmierzenia, cel 8 klatek na sekundę z `docs/01_ekrany.md`).
- **Wyścigi danych:** dane czytane przez rysowanie są zawsze pod `boardLock` (`main.cpp:489-497`, `505`), a zamiana w pobieraniu też (`:229-232`); `board.accessDenied`, `fetchHistory`, `fetchFailureText`, `fetchTraceText` także. Blokady nie są zagnieżdżone (`boardLock`, blokada pilota, blokada F8, mutexy WiFi i TLS), więc zakleszczenia w kodzie nie widzę. Nie jest chronione: `frame` czytany bez blokady przez `/api/klatka` (rozdarta klatka w podglądzie, drobne, bez skutku dla tablicy).
- **Wyścig `memMark` (drobne):** `setup()` wywołuje `memMark("po starcie pilota")` bez blokady (`main.cpp:413`) już po utworzeniu zadania pobierania (`:408`), a zadanie pobierania pisze do tej samej tablicy `memStage` pod `boardLock` (`:170-174`). Dwa zapisy do tego samego `std::string` mogłyby uszkodzić stertę. Okno to mikrosekundy po utworzeniu zadania, a pierwszy `mark` w pobieraniu następuje dopiero po połączeniu z WiFi (sekundy), więc praktycznie nie do trafienia, ale wystarczy jedna linia (blokada w `setup()`). Koszt mały.
- **`heap_caps_malloc_extmem_enable` jest globalny:** `ModelInPsram` (`main.cpp:120-123`) obniża próg na czas parsowania dla **wszystkich** zadań naraz, więc w tym oknie alokacje ≥16 B pętli rysowania też idą do PSRAM (wracają przy zwolnieniu). Nic się nie psuje, ale rozbija założenie "małe obiekty w pamięci wewnętrznej". Drobne, tylko do wiedzy.
- **Zapas stosów:** pobieranie 6,2 KB z 10 KB, nadzór 2,9 KB z 6 KB (pomiary, 9ed7016). Dla pozostałych nie ma liczby w dokumentacji, odczyt w pkt 5.

### C-12. OTA, powrót do poprzedniej wersji, zerwana sieć, skok zegara

- **Obszar:** OTA, odporność. **Waga:** drobne, pomysł. Wszystko **niesprawdzone na sprzęcie**.
- **Powrót po aktualizacji:** kod ma `verifyRollbackLater()` zwracające `true` i `#error`, gdy biblioteki nie mają rollbacku (`main.cpp:48-54`), potwierdzenie po 5 minutach, 1000 klatkach i odpowiedzi serwera (`firmware/logika/potwierdzenie`). Zgadza się z `docs/11` pkt 3, a zastrzeżenie o bootloaderze jest tam uczciwie opisane. Dopisuję tylko skutek, który tam jest, ale łatwo go przeoczyć: jeśli po aktualizacji pierwsze pobranie zawiedzie (GitHub 5xx, WiFi), wersja zostaje w stanie "do sprawdzenia" i **każdy późniejszy restart, nawet po wielu godzinach, cofnie wersję**, aż do pierwszego udanego pobrania. To zamierzone, ale w Diagnostyce warto widzieć licznik ("potwierdzi się za N s" już jest).
- **Aktualizacja przez WiFi (portal, `portal.cpp:44-95`):** instaluje każdą wersję, która **różni się** od bieżącej (`newest == WERSJA` to jedyne porównanie), więc starszy `wersja.json` na stronie spowodowałby cofnięcie wersji; nie ma podpisu ani sumy kontrolnej poza weryfikacją TLS certyfikatu serwera strony GitHub Pages (`esp_crt_bundle`) i sprawdzeniem obrazu przez `esp_https_ota`. Zaufanie = konto GitHub z repo. Dla urządzenia domowego rozsądne. **Pomysł:** porównywać wersje liczbowo (data i commit) i wymagać nowszej; dodać SHA-256 do `wersja.json` jako kontrolę uciętego pliku. Koszt mały, ryzyko małe. Wgranie pliku z komputera (`/wgraj`) jest chronione wyłącznie hasłem WPA2 sieci portalu (8 cyfr losowych na każde wejście, `portal.cpp:104-106`), więc nie jest otwarte dla sieci domowej.
- **Zerwane WiFi na wiele godzin:**
  - bez pilota: pobieranie próbuje po 2, 5, 10 minut, potem co 30 minut (`minutesToNextFetch`); każda próba to 25 s `WiFi.begin`, bez zapisów do flash; dane żółkną według zasad rdzenia; zegar chodzi na zegarze systemowym (dryf rzędu kilku sekund na dobę, szacunek dla kwarcu 10-40 ppm);
  - z pilotem: nadzór próbuje co 10 s, zapis do dziennika najwyżej raz na minutę (C-08), ikona braku WiFi po 30-60 s, po powrocie sieci mDNS od nowa;
  - **restart bez internetu:** po utracie zasilania i bez NTP `utcNowMs() < 0` (`main.cpp:427`), tablica pokazuje tylko komunikat "CZEKAM NA WIFI", **mimo że ma ostatni dobry `dane.json` we flashu**. To zamierzone (bez zegara nie wiadomo, co jest "teraz"), ale po awarii prądu przy wyłączonym routerze tablica jest ciemna do powrotu sieci. **Pomysł:** zapisywać ostatni znany czas (np. przy udanym pobraniu, raz na godzinę) i po restarcie bez sieci pokazać dane z oznaczeniem "czas przybliżony". Koszt średni, jedna wartość NVS raz na godzinę (24 zapisy na dobę, bez znaczenia dla flash). Decyzja właściciela, bo zmienia, co tablica pokazuje bez pewnego czasu.
- **Skok zegara po SNTP:** `configTime` w trybie natychmiastowym zmienia zegar skokiem. Skutki: terminy w pilocie (`blankUntilMs` itd.) to chwile UTC, więc przesuwają się razem z zegarem, harmonogram pobierania liczy odstępy względne, nadzór i tętno używają `esp_timer` (nieruszany), dziennik awarii liczy godziny z uptime i czasu startu. Skok o kilka sekund nie zmienia nic widocznego; skok o godziny (błędny serwer NTP) przesunąłby plan doby i ekrany, a `kEarliest` (`siec.cpp:22`) odrzuca tylko wartości sprzed 2026-05-28. Drobne.
- **Reakcja na utratę zasilania podczas OTA:** zgodnie z `docs/11` pkt 3 (niesprawdzone). Do wykonania: test z odłączeniem w trakcie (`docs/INSTRUKCJA.md`, rozdział 8).
- **Błędna klasyfikacja 403 (drobne):** `classifyResponse` traktuje 403 bez nagłówka `x-ratelimit-remaining` jako "token odrzucony" (`pobieranie.cpp:13`); wtórne limity GitHuba (403 bez tego nagłówka) pokazałyby żółty komunikat o tokenie przy zdrowym tokenie. Poprawka: 403 jako błąd dostępu tylko, gdy nagłówek jest i nie wynosi 0, a bez nagłówka traktować jak ponawianie. Koszt mały, ale zmienia zachowanie, więc decyzja.

### C-13. Obciążenie serwera pilota: 4 gniazda, dwa telefony

- **Obszar:** pilot. **Waga:** drobne, **do próby**.
- **Dowód:** `esp_http_server` jedno zadanie, 4 gniazda, `lru_purge_enable`, limity czasu 4 s (`pilot_serwer.cpp:432-445`). Strona co 3 s prosi o stan (JSON do 8 KB, kawałkami po 1 KB), co 1 s o klatkę (24 576 B) (`pilot.js:505-506`), wstrzymane przy ukrytej karcie i przy kolejce poleceń. Dwa telefony naraz: ok. 50 KB/s klatek plus stan, obsługiwane **po kolei**, bo serwer jest jednowątkowy. Telefon ze złą siecią może zablokować zadanie serwera do 4 s na jednym `send`, a drugi telefon czeka.
- **Skutek:** wolniejsze odświeżanie, nie błąd; strona i tak ponawia (do 4 prób, 250/600/1200 ms). Safari otwiera do 6 połączeń naraz przy ładowaniu strony, więc przy 4 gniazdach `lru_purge` zamyka najstarsze nieużywane; połączenie z żądaniem już wysłanym, a jeszcze nieprzeczytanym, może dostać reset (przeglądarka ponawia żądania GET, a strona POST).
- **Poprawka:** brak potrzeby bez próby. Próba: dwa telefony naraz plus laptop, 10 minut, odczyt licznika zapytań i czasu klatki z Diagnostyki. Podgląd klatki można ograniczyć, gdy są dwa klienty (co 2 s); koszt mały.
- **Zabezpieczenia strony (sprawdzone w kodzie, na sprzęcie nie):** `Host` ograniczony do `tablica.local`, `tablica` i adresów IPv4 (DNS rebinding odrzucony), polecenia POST wymagają `X-Pilot` i zgodnego `Origin` (przeglądarka z cudzej strony robi zapytanie wstępne, którego tablica nie akceptuje), ciasteczko `SameSite=Strict`, polityka CSP bez zewnętrznych zasobów, `textContent` zamiast `innerHTML` w stronie (brak wstrzykiwania z Diagnostyki, która zawiera tekst z odpowiedzi GitHuba). CSRF i przejęcie cudzej strony w zwykłej przeglądarce są więc odcięte; ochrona nie dotyczy skryptu uruchomionego w samej sieci domowej (C-04).

### C-14. Wyciek tokenu: wyniki przeszukania

- **Obszar:** bezpieczeństwo. **Waga:** brak znalezionych wycieków; jedno drobne.
- **Historia git** (495 commitów, wszystkie gałęzie): `git log --all -G` z wzorcami tokenów GitHuba (`github_pat_`, `ghp_`, `gho_`, `ghs_`), kluczy prywatnych (`BEGIN ... PRIVATE KEY`) i kluczy AWS: **zero trafień**. Nazwy plików w historii: jedyne pasujące do "token" to obrazy wzorców `tests/golden/ekrany/dzien_token.png` i `dzien_token_mies.png` (ekran ostrzeżenia, bez sekretu). Skan wzorcami nie dowodzi, że nic nie ma (token o innym kształcie, np. klucz FRED, nie byłby wykryty); powtórzyć przed publikacją repo (zapowiedziane w `CLAUDE.md`).
- **Kod tablicy:** token jest tylko w nagłówku `Authorization` (`siec.cpp:110-111`), nigdzie w `Serial.printf`, dzienniku awarii, Diagnostyce ani JSON-ie pilota (`grep`). Portal pokazuje tylko "zapisany/brak" i nie wypisuje wartości (`konfiguracja.cpp:372`). Komunikat błędu pobrania zawiera do 100 znaków ASCII z odpowiedzi serwera (`pobieranie.cpp:68-72`): GitHub nie odsyła tokenu. Hasło portalu (8 cyfr) jest drukowane na porcie szeregowym i na ekranie (zamierzone, nowe przy każdym wejściu).
- **Binaria i CI:** token wpisuje się w portalu do NVS, nie jest w kodzie ani w `.bin` (pliki budowane z repo, bez sekretów). W `.github/workflows` tokeny pojawiają się tylko jako `secrets.*` i `github.token` w `git push` (maskowane przez GitHub); nie ma `echo` ani `set -x` z sekretami (`grep`). Zakres: przeszukałem tekst workflow, nie logi przebiegów.
- **Drobne (symulator):** token odczytu z prywatnego repo jest trzymany w `localStorage` przeglądarki (`sim/web/prywatne.js:58`, `app.js:18-32`) na origin `aoszczepalski.github.io`, **wspólnym dla wszystkich stron GitHub Pages tego konta**. Skrypt z innej strony tego konta mógłby go przeczytać. Token jest tylko do odczytu jednego repo, ważny rok; poprawka: `sessionStorage` albo pole "nie zapamiętuj". Koszt mały. Token nigdzie nie ląduje w adresie (zamierzone w kodzie).
- **Token w pamięci urządzenia:** NVS bez szyfrowania (nie włączone szyfrowanie flash ani NVS): ktoś z fizycznym dostępem do płytki i kablem odczyta token i hasło WiFi. Skutek ograniczony (token tylko do odczytu danych, ważny do 29.11.2027). Drobne, bez poprawki.

## 4. Czego nie sprawdziłem

- Niczego na sprzęcie. W szczególności: powrót wersji po OTA (bootloader), zachowanie po dobie bez routera, czas klatek, prąd miernikiem.
- Zawartości prywatnego repo z danymi i prawdziwego `dane.json` (liczba terminów z pliku, rozmiar), więc 72 pobrania na dobę to dolna ocena na mocku.
- Plików konfiguracji bibliotek Arduino-ESP32 (wartość `CONFIG_HTTPD_MAX_REQ_HDR_LEN`, `LWIP_MAX_SOCKETS`, kolejność zadań systemowych): opieram się na opisie w `docs/11` i dokumentacji ESP-IDF.
- Kompilacji firmware (tylko CI). Dlatego nie zmieniałem `firmware/src`.
- Skanu logów przebiegów GitHub Actions i wszystkich gałęzi zdalnych (tylko lokalne referencje tego repo).

## 5. Odczyty z Diagnostyki i próby na tablicy, które rozstrzygną to, czego nie da się sprawdzić bez sprzętu

Każdy punkt: co przeczytać, co wynika.

1. **Etapy "start" i "po panelach"** (`Pamięć wewnętrzna w punktach startu`) plus pole "bufory DMA zajęły N KB": zamyka bilans z pkt 2.1 (całkowita sterta, DMA co do KB).
2. **Rozmiar statycznej pamięci:** wiersz "RAM: used N bytes" z logu kompilacji PlatformIO w GitHub Actions dla `tablica` (albo plik .map): potwierdza, czy `frame` (24,6 KB) jest w pamięci wewnętrznej (C-02 c).
3. **Stosy po godzinie z F8, Mandelbrotem i otwartym pilotem:** `loopTask`, `pobieranie`, `nadzor`, "stos serwera wolny min" (httpd). Etykiety rozmiarów są błędne (C-09); liczy się "wolne co najmniej". Decyduje o C-02 b, d, e.
4. **Najmniej od startu po 24 godzinach**, największy blok, bloki zajęte i wolne co 10 minut (trend): cel co najmniej 33 KB wg `docs/pilot2/ocena.md`; dziś 27-28 KB. Powtórzyć po każdym kroku C-02.
5. **Tryb bez pilota** (pilot wyłączony, WiFi włączane przy każdym pobraniu): ta sama doba, najmniej i największy blok. Nigdy nie mierzony (C-07).
6. **Liczba pobrań na dobę** (200 / 304 / błąd): dziś Diagnostyka pokazuje tylko 5 ostatnich pobrań. Do dopisania licznik; do tego czasu można policzyć z dziennika szeregowego linie `pobieranie: HTTP`.
7. **Nagłówki HTTP:** wiersz "pilot: po serwerze HTTP (naglowki zapytan do N B)". Jeśli N = 512, próba z Chrome na Androidzie i z Safari (C-06); błąd 431 w konsoli przeglądarki.
8. **Dwa telefony naraz** (plus laptop) przez 10 minut, ładowanie strony na Safari: licznik zapytań, czas klatki (`frameMs`), czy któryś telefon dostaje "Łączenie z tablicą" (C-13).
9. **Kalibracja prądu:** czy `idleAmps` w stanie to 0,93 (skalibrowany) czy 0,80 (domyślny). Następnie ekran F5 (pilot) na 100% po odblokowaniu suwaka i odczyt z watomierza przy gnieździe: szacowane prądy i "ograniczone do X%" są w pilocie. Kontrola: pobór z gniazdka × 0,9 / 5 V ma być nie większy niż ok. 4,0 A i w modelu skalibrowanym zbliżony do 3,5 A. Druga próba: Mandelbrot, który bez ogranicznika dałby ok. 12 A (test symulatora), z ogranicznikiem ma dać ok. 3,5 A.
10. **F8 po zmianie progu pamięci (C-01):** godzina z F8 i pilotem, minimum od startu, błąd `samoloty: za malo pamieci wewnetrznej` w porcie szeregowym.
11. **Powrót po zerwaniu WiFi** (`docs/11` pkt 1 i 3a), **przerwana aktualizacja** (pkt 2) i **restart w ciągu 5 minut od aktualizacji**: bez zmian wobec opisu tam; nadal czekają na tablicę.
12. **Po restarcie bez internetu:** wyłączony router, wyjęta wtyczka tablicy i ponowne włączenie: czy tablica faktycznie pokazuje tylko komunikat (C-12), jak długo.

## 6. Decyzje dla właściciela (nic z tego nie zmieniłem w zachowaniu tablicy)

| Id | Zmiana | Koszt |
|---|---|---|
| C-01 | próg pamięci F8 według bieżącej wolnej pamięci | mały |
| C-02 a, b, c | "liczenie" dopiero przy F7, stos pobierania 6 KB, `frame` do PSRAM | mały |
| C-03 | restart po zawieszeniu pętli rysowania (licznik klatek, 30 s) | mały |
| C-04 | narastające przerwy po błędnych PIN-ach, ograniczenie `/api/pin` | mały |
| C-05 | "Wyloguj telefony" w portalu, wygaśnięcie ciasteczka | mały |
| C-07 | licznik pobrań, ewentualnie `kOpenFetchMinutes` 10 | mały |
| C-12 | wersje w OTA tylko nowsze, czas przybliżony po restarcie bez sieci, klasyfikacja 403 | mały, średni |
| C-09 | poprawa trzech etykiet stosów w Diagnostyce | mały |
