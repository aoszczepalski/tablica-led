# 02. Sprzęt

## Lista części (zamówienie listopad/grudzień 2026)

Części doszły 2.12.2026. Właściciel sprawdził je ze zdjęciami: płytka N8R8 v1.1 (dioda RGB na IO38, IO48 wolny), nakładka Seengreat (E) Rev 2.2 (mapa pinów z wiki zgodna z `panele.cpp`), panele P5(2121)-3264-16S-M5 z HUB75-D, Wago 221-615 x4 i 221-613, gniazdo bezpiecznika MINI, bezpieczniki 5 A. Zestaw paneli ma przewody zasilające z zaciśniętymi końcówkami i zieloną przejściówkę gniazdo DC na zaciski śrubowe.

### SOS electronic

| Część | Ilość | Uwagi |
|---|---|---|
| Espressif ESP32-S3-DevKitC-1-N8R8 (oryginał) | 2 (1 do tej tablicy, 1 dla kolegi) | 8 MB flash, 8 MB PSRAM (octal), **gniazda micro-USB**, piny przylutowane; przeniesione tu z Kamami |

### Kamami.pl (jedna paczka, wysyłka po skompletowaniu)

Zamówienie podwojone dla kolegi: "na tablicę" to liczba potrzebna do jednej.

| Część | Na tablicę | Zamówione | Uwagi |
|---|---|---|---|
| Waveshare RGB-Matrix-P5-64x32 (SKU 25848) | 4 | 8 | 320x160 mm, 1/16 scan, 5 V, max 4 A/szt., zasilanie gniazdem VH4. W zestawie: taśma 16-pin 30 cm, przewód zasilający, przewód IDC, adapter zasilania |
| Wago 221-615 (5 przewodów) | 2 | 4 | szyna +5 V i GND do 4 paneli |
| Wago 221-613 (3 przewody) | 1 | 2 | połączenie gniazda DC z oprawką bezpiecznika |
| Gniazdo bezpiecznika MINI z przewodem 1,0 mm² | 1 | 2 | w linii +5 V |
| Bezpieczniki samochodowe MINI 5 A | 10 szt. | 20 szt. | niskoprofilowe (LP-MINI); potwierdzone po dostawie 2.12.2026 razem z resztą części |

### Allegro (dwie paczki)

| Część | Sprzedawca | Uwagi |
|---|---|---|
| Seengreat RGB Matrix Adapter Board (E) **Rev 2.2** | dieselserwis | nakładka HUB75 pod ESP32-S3-DevKitC-1; w zestawie listwa 40-pin, przewód sygnałowy, 2 przewody zasilające, kabel USB-C |
| Zasilacz biurkowy Capolida 5 V 10 A 50 W, wtyk 5,5/2,1 | LedBIT | bez marki, CE/RoHS, opinia: realnie daje prawie 10 A |
| Gniazdo DC 5,5/2,1 żeńskie z przewodem 30 cm | LedBIT | wtyk zasilacza wchodzi tutaj, druty idą do Wago |

### Po stronie użytkownika

Kabel micro-USB z transmisją danych (wgrywanie programu), ładowarka USB 5 V min. 1 A (stałe zasilanie płytki), płyta tylna ze sklejki/MDF ok. 66x34 cm, śruby M3 z podkładkami, zawieszki, opaski. Opcjonalnie przyciemniane pleksi na front.

## Schemat połączeń

```
230V ── zasilacz 5V 10A ── gniazdo DC z przewodem
                              ├─ czerwony (+) ── Wago 3 ── oprawka bezpiecznika 5A ── Wago 5 (+5V) ── 4x panel +5V
                              └─ czarny (−) ───────────────────────────────────────── Wago 5 (GND) ── 4x panel GND

230V ── ładowarka USB ── micro-USB ── ESP32-S3-DevKitC-1 (wpięta w nakładkę Seengreat)
                                          nakładka HUB75 OUT ── taśma ── panel 1 IN
                                          panel 1 OUT ── panel 2 IN ── panel 2 OUT ── panel 3 IN ── panel 3 OUT ── panel 4 IN
```

- **Gniazdo DC na nakładce Seengreat zostaje niepodłączone.** Panele są zasilane bezpośrednio z zasilacza przez Wago (zalecenie audytu: wyjścia VH-4P nakładki mają po 4 A, a niezależny projekt `spandox2/matrix-sign` miał migotanie przy zasilaniu płytki przez listwę nakładki, gdy włączało się WiFi).
- Płytka ESP32 zasilana osobno przez własne micro-USB z ładowarki. Masa wspólna idzie taśmą HUB75. Espressif: źródła zasilania płytki (USB, pin 5V, pin 3V3) są wzajemnie wykluczające się, więc **nie podawać nic na pin 5V** przy zasilaniu z USB.
- **Zasilanie nakładki (ze schematu V2.2, 2.12.2026):** schemat z wiki Seengreat (`Schematic.zip`, plik "RGB Matrix Adapter Board (E) V2.2.pdf", pobrany 2.12.2026, w repo go nie ma) pokazuje to, czego nie mówi tekst wiki. **5 V nakładki jest połączone z pinem 5V płytki:** pin 41 złącza ESP32-S3-DevKitC-1 leży na tej samej szynie "5V", która zasila oba bufory sygnałów 74HC245 i czerwoną diodę D1 (przez 10 kΩ, świeci słabo). Szyna "5V" jest połączona z wejściem zasilania nakładki "VM-IN" tylko przez diodę Schottky SS54 (D6) i bezpiecznik 0,5 A (F1). "VM-IN" powstaje z gniazda DC albo USB-C przez przełączniki na tranzystorach AO4407 i zasila wyjścia VH-4P do paneli (bezpieczniki 4 A, F2 i F3). Konsekwencje: (1) przy zasilaniu płytki z jej USB szyna 5V nakładki dostaje prąd z pinu 5V płytki, a dioda D6 nie wpuszcza go do "VM-IN", więc wyjścia VH-4P zostają bez napięcia (tak ma być: panele idą z Wago); (2) USB-C nakładki ma tylko VBUS, CC i GND (bez linii danych), więc służy wyłącznie do zasilania; (3) **zasilenie nakładki z gniazda DC albo USB-C przy podłączonym USB płytki daje dwa źródła na szynie 5V** (płytka przez swoje USB i nakładka przez D6 i F1 do pinu 5V). Czy płytka to znosi, zależy od jej schematu (Espressif: źródła zasilania płytki są wzajemnie wykluczające się), więc **nie wolno łączyć**: gniazdo DC nakładki, USB-C nakładki i wyjścia VH-4P zostają puste, gdy płytka ma USB. Dioda D1 świeci słabo, gdy szyna 5V ma napięcie (to jedyna dioda zasilania nakładki).
- Wgrywanie i dziennik (Serial) idą przez gniazdo **UART** płytki (CP2102N, sterownik CP210x Silicon Labs, port "Silicon Labs CP210x USB to UART Bridge"). Natywne gniazdo USB (GPIO19/20) też działa na obu płytkach (Windows: "Urządzenie szeregowe USB", COM7, bez sterownika); wcześniejszy brak zgłoszenia (2.12.2026) był słabym stykiem wtyczki, nie wadą płytki. Decyzja właściciela: logi zostają na UART0 (`ARDUINO_USB_CDC_ON_BOOT=0`, `Serial` na UART0) i wgrywamy przez UART. Pierwszy start programu testowego `a3bcc41` na sprzęcie: poprawny, bez restartów przez 12 s.
- Nakładka ma dwie pary gniazd: ESP32-S3-DevKitC-1 (nasza) i stara ESP32-DevKitC. Pola LAT SET na spodzie (wybór pinu LAT starej płytki) nie ruszać.
- Układ 2x2 łączyć **wężykiem (serpentine)**: dolny rząd obrócony o 180°, żeby taśmy 30 cm sięgały. W bibliotece odpowiednik `VirtualMatrixPanel` z łańcuchem typu `CHAIN_TOP_RIGHT_DOWN` (albo inny, dopasowany do faktycznego ułożenia). Kolejność i orientację ustalić przy pierwszym uruchomieniu wzorem testowym (numery paneli, strzałki).

## Piny: Seengreat Adapter (E) wersja V2.x → ESP32-S3

Źródło: https://seengreat.com/wiki/186/

| HUB75 | GPIO (V2.x) |
|---|---|
| R1 | 18 |
| G1 | 8 |
| B1 | 17 |
| R2 | 16 |
| G2 | 1 |
| B2 | 15 |
| A | 7 |
| B | 48 |
| C | 6 |
| D | 47 |
| E | 2 (niepotrzebny dla 1/16 scan, ustawić -1 albo zostawić) |
| LAT | 21 |
| OE | 4 |
| CLK | 5 |

Uwagi:
- Wersja V1.x nakładki ma inną mapę (używa GPIO 35-37 i GPIO0, co koliduje z octal PSRAM i przyciskiem BOOT). Zamówiona jest Rev 2.2. **Po dostawie sprawdzić napis na płytce.**
- Mapa V2.x omija GPIO 26-37 (flash/PSRAM), piny strapping 0/3/45/46 i USB 19/20.
- GPIO47/48 są 3,3 V na module N8R8 (1,8 V tylko w wersjach "R16V"). Dlatego **nie zamieniać płytki na N32R16V**.
- Na DevKitC-1 v1.1 dioda RGB jest na GPIO38, na v1.0 na GPIO48 (wtedy będzie migać razem z linią adresową B, kosmetyka).

## Biblioteka i ustawienia firmware

- Biblioteka: **mrcodetastic/ESP32-HUB75-MatrixPanel-DMA 3.1.3** na rdzeniu **Arduino-ESP32 3.3.13** (pioarduino 55.03.313). Wersje przypięte w `firmware/platformio.ini` (zgłoszenie #745: aktualizacja zepsuła WiFi na N16R8). Zmieniać tylko świadomie, z testem na sprzęcie.
- Ustawienia w `firmware/src/wspolne/panele.cpp`: 8 bitów na kolor (6, gdy zabraknie pamięci), podwójny bufor, `clkphase = false`, odświeżanie min. 120 Hz. Wariant sterownika (FM6126A / SHIFTREG / ICN2038S, 16 albo 10 MHz) wybiera się programem testowym.
- Rozmiar: 4 panele 64x32 = bufor DMA ok. 64 KB SRAM (128 KB z podwójnym buforowaniem), mieści się bez PSRAM.
- **Scalak paneli:** Waveshare podaje dla P5 `--led-panel-type=FM6127` (Raspberry Pi). Biblioteka nie ma osobnego FM6127. Plan: `mxconfig.driver = HUB75_I2S_CFG::FM6126A`, zapasowo `SHIFTREG`. Oficjalny przykład Waveshare dla rodziny 64x32 na ESP32-S3 używa `SHIFTREG`, `clkphase = false`, `i2sspeed = HZ_16M`, `min_refresh_rate = 240`; przykłady płytki ESP32-S3-RGB-Matrix używają `FM6126A`. Partie paneli bywają różne (zgłoszenie #859: Waveshare P3 z ICN2037BP wymagał ICN2038S). Przy pierwszym uruchomieniu zrobić zdjęcie scalaków na panelu.
- Śmieci na ekranie przy starcie (zgłoszenie #469): opóźnienie ok. 500 ms przed `begin()`.
- WiFi a DMA: jeśli WiFi się sypie, obniżyć `i2sspeed` (HZ_15M/HZ_20M zależnie od wersji), obniżyć moc nadawania (np. 8,5 dBm), WiFi tylko na czas pobierania.
- Głębia koloru: do tekstu wystarczy 4-6 bitów na kanał, co poprawia odświeżanie. Mapa świata wygląda lepiej z większą głębią; dobrać kompromis w testach.
- Arduino IDE (gdyby był używany): Board ESP32S3 Dev Module, PSRAM "OPI PSRAM", Flash 8 MB, Partition z OTA.

## Zasilanie i bezpieczeństwo

- 230 V tylko w zamkniętym zasilaczu i ładowarce. Wszystko, czego dotyka użytkownik, to 5 V.
- **Bezpiecznik 5 A** w linii +5 V paneli. Waveshare zaleca 4 A na panel przy pełnej jasności, ale treść tablicy (tekst na czarnym tle, ograniczona jasność) to realnie 1-3 A dla całości. Firmware musi pilnować, żeby nie przekroczyć ok. 4 A nawet chwilowo (żadnych pełnoekranowych białych wzorów testowych na pełnej jasności, uważać na "śmieci" przy starcie).
- Szacunek poboru: panel P5 przy pełnej bieli ok. 20 W. Prąd ≈ (suma jasności wszystkich subpikseli / maksymalna suma) × 16 A × współczynnik jasności + spoczynek ok. 0,1-0,2 A na panel. Symulator ma liczyć ten szacunek na bieżąco.
- Biegunowość: czerwony zawsze +5 V. Odwrócenie niszczy panele.
- Pierwsze uruchomienie: po godzinie sprawdzić dotykiem temperaturę zasilacza, Wago, paneli.
- Koszt prądu (szacunek z rozmowy): ok. 10-17 W z gniazdka, 90-150 zł rocznie przy pracy 24 h z nocnym ściemnianiem.

## Ryzyka do sprawdzenia na sprzęcie

| Ryzyko | Poziom | Co zrobić |
|---|---|---|
| Scalak paneli nie startuje z FM6126A | średnie | próbować FM6126A, SHIFTREG, ICN2038S; zdjęcie scalaka; ewentualnie własna sekwencja init FM6127 (3 rejestry, wzór w `hzeller/rpi-rgb-led-matrix`, plik `lib/framebuffer.cc`) |
| Panel 3-4 w łańcuchu z błędnym kolorem | niskie/średnie | wolniejszy zegar, przełożyć taśmy |
| Zakłócenia WiFi | średnie | WiFi tylko przy pobieraniu, mniejsza moc, wolniejszy zegar DMA |
| Przewody zasilające z zestawu paneli za krótkie | niskie | dokupić przewód 1-1,5 mm² |
| Brak dostępu do internetu w miejscu tablicy | niskie | sprawdzić zasięg WiFi 2,4 GHz w miejscu montażu |

## Budżet zasobów dla zatwierdzonych ekranów (szacunek)

| Co | Ile | Uwagi |
|---|---|---|
| Mapy świata 12 x 128x64 + noc | ok. 320 KB flash (RGB888) albo 210 KB (RGB565) | jako tablice `const` |
| Mapa Księżyca 96x96 | 9 KB flash | `assets/ksiezyc/moon96.gray8.bin` |
| Czcionki, flagi 38 krajów, ikony | kilka KB | |
| Bufor ramki 128x64 RGB888 | 24 KB | rdzeń rysuje do niego, firmware kopiuje do DMA |
| Bufory DMA z podwójnym buforowaniem | ok. 128 KB SRAM | potrzebne do płynnego paska i migania miast |
| `dane.json` | do ok. 16 KB | parsowanie w PSRAM |

Obliczenia: linia nocy dla 8192 diod to kilka-kilkanaście ms na ramkę (sinusy w float, FPU ESP32-S3). Mapa nie ma animacji startowej, więc wystarczy ją przerysować przy zmianie minuty, pary miast i fazy migania. Tarcza Księżyca z nadpróbkowaniem 4x4 to ok. 17 tys. próbek, liczyć raz na minutę i trzymać w buforze. SGP4 dla ISS: raz na sekundę wystarczy.

Jasność nocna ok. 25%: przy niskiej jasności i małej głębi koloru ciemne odcienie (światło Ziemi na Księżycu, orbity `#1e1e28`, separator `#262626`) mogą zniknąć albo zrobić się nierówne. Dobrać korekcję gamma (CIE) i minimalne poziomy w symulatorze z podglądem "jak przy 25%", potem potwierdzić na panelu.
