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
- Ustawienia w `firmware/src/wspolne/panele.cpp`: 8 bitów na kolor (6, gdy zabraknie pamięci), podwójny bufor, `clkphase = false`, odświeżanie min. 120 Hz. Wariant sterownika (6 do wyboru, tabela `kSetups`) wybiera się programem testowym; kolejność i powody w podrozdziale "Scalaki paneli" niżej.
- Rozmiar: 4 panele 64x32 = bufor DMA ok. 64 KB SRAM (128 KB z podwójnym buforowaniem), mieści się bez PSRAM.
- **Scalak paneli:** Waveshare podaje dla P5 `--led-panel-type=FM6127` (Raspberry Pi). Biblioteka nie ma osobnego FM6127. Plan: `mxconfig.driver = HUB75_I2S_CFG::FM6126A`, zapasowo `SHIFTREG`. Oficjalny przykład Waveshare dla rodziny 64x32 na ESP32-S3 używa `SHIFTREG`, `clkphase = false`, `i2sspeed = HZ_16M`, `min_refresh_rate = 240`; przykłady płytki ESP32-S3-RGB-Matrix używają `FM6126A`. Partie paneli bywają różne (zgłoszenie #859: Waveshare P3 z ICN2037BP wymagał ICN2038S). Scalaki naszych paneli są już sfotografowane (niżej): kolumny RUL6024, nie FM6127.
### Scalaki paneli (zdjęcia z 2.12.2026, folder 03 Panele Waveshare na Dysku)

- Panel P5(2121)-3264-16S-M5, data 2414, skan 1/16 (linie A-D, bez E).
- Sterowniki kolumn: 24x RUL6024 (UR/UG/UB 1-8). Sterowniki wierszy: 4x T1-T4, napis odczytany jako RUC7258D (niepewny). Bufory U1, U2: W245SC lub podobny (245).
- Ten sam model panelu ze scalakami RUL6024 i RUC7258D opisują zgłoszenia #793 i #792 oraz dyskusja #525 w repozytorium biblioteki (stan wątków 2.12.2026).

**Co wiadomo o RUL6024 i zatrzasku LAT** (kod biblioteki 3.1.3 przeczytany 2.12.2026, wątki jw.; na naszych panelach nic z tego nie jest jeszcze sprawdzone):

- RUL6024 to sterownik z podwójnym zatrzaskiem, bliski FM6126/ICN2038S. Tytuł dyskusji #525 i dokument `doc/NonStandardPanels.md` biblioteki zaliczają go do układów S-PWM, niezgodnych z biblioteką, a w tej samej dyskusji board707 ocenił po karcie katalogowej, że to zwykły sterownik z podwójnym zatrzaskiem. Wątki są ze sobą sprzeczne, rozstrzygnie sprzęt.
- **Potwierdzona konfiguracja dla tego modelu panelu na ESP32-S3** (zgłoszenie #793, LEKPCSTEAM, wrzesień 2025, i odpowiedź autora biblioteki, listopad 2026): `SHIFTREG`, `clkphase = false`, `latch_blanking = 1`, `i2sspeed` 10 MHz, `min_refresh_rate = 30`, bez podwójnego bufora. Nasz program miał do tej pory `latch_blanking` domyślne (4) i odświeżanie min. 120 Hz.
- LAT w normalnym wyświetlaniu: biblioteka podnosi go tylko na **ostatnim takcie** wiersza (SHIFTREG, FM6126A, ICN2038S). **3 takty** daje tylko `DP3246`. `latch_blanking` wyłącza OE na N pierwszych i N ostatnich taktach i nie zmienia LAT. W strukturze ustawień nie ma pola wydłużającego LAT.
- Wymóg LAT wysoko przez 3 ostatnie takty zgłosili w #525 sigmafx (kwiecień 2024, z tabeli komend ICN2038S, własny kod, bez łatki do biblioteki) i billbrach. To jedyna wskazówka za wydłużonym LAT, a ten sam model panelu działa na standardowym SHIFTREG z jednym taktem LAT (#793). Dlatego wydłużony LAT jest wariantem zapasowym.
- W 3.1.3 `ICN2038S`, `FM6126A` i `FM6124` wywołują ten sam kod (`fm6124init`, `clkphase = false`). Wariant "ICN2038S 10 MHz" był więc kopią "FM6126A 10 MHz" i wypadł z programu testowego.
- Wartość `latch_blanking` biblioteka liczy tylko w konstruktorze (4 przy 10 MHz). Zmiana `i2sspeed` po utworzeniu ustawień jej nie przelicza, więc dotychczasowe warianty 16 MHz też miały 4.

**Pierwsze uruchomienie na sprzęcie (2.12.2026, jeden panel, program testowy a3bcc41):** sterownik **FM6126A 16 MHz** (wtedy domyślny) działa z RUL6024 od razu: pełna ramka, obraz nie odbity, strzałka GORA w górę, bez przełączania wariantów. Jeden panel jako pierwszy w łańcuchu pokazuje segment "4" (żółta ramka), a na stronach 2-6 ćwiartkę obrazu 128x64. Kolory na zdjęciach: żółta ramka cieplejsza od białego napisu, skos bursztynowy, więc kolejność RGB wygląda dobrze (pełne sprawdzenie słupków przy 4 panelach). Dlatego ten wariant jest teraz pierwszy w tabeli; pozostałe zostają jako zapas. Wniosek: wydłużony LAT nie jest potrzebny, a wątek o wymogu 3 taktów nie dotyczy naszej partii paneli.

**Zasilanie i pobór, pierwszy pomiar (2.12.2026, jeden panel, płytka zasilana z laptopa):**

- 5,33 V na Wago bez obciążenia, biegunowość sprawdzona miernikiem.
- Watomierz z gniazdka: czarny ekran 1,4 W, szary wzór kalibracyjny (`kCalibrationGray`, 100%) 2,9-3,0 W.
- Wychodzi ok. **0,26 A na panel** ponad spoczynek przy wzorze szarym, a model domyślny zakłada 0,39 A. Spoczynek zgodny z modelem. Model domyślny jest więc po bezpiecznej stronie (ogranicznik przyciemnia za wcześnie, nie za późno).
- Kalibrację `calibratedPower` robimy na 4 panelach (Etap 6, `docs/INSTRUKCJA.md`, punkt 4); pomiar z jednego panelu nie zastępuje jej.

**Uruchomienie 4 paneli (2.12.2026, program testowy a3bcc41, ustawienia domyślne), potwierdzone na sprzęcie:**

- Łańcuch (widok z tyłu): nakładka, prawy dolny, lewy dolny, lewy górny, prawy górny. Dolny rząd obrócony o 180 stopni (wężyk), taśmy wyjście do wejścia.
- Strona UKLAD 2x2 przy układzie 1: LG, PG, LD, PD w dobrych rogach i kolorach, napis prosty, X ciągły przez 4 panele, linia środkowa ciągła. **Układ 1 pasuje, bez zmian.**
- Kolory: słupki czerwony, zielony, niebieski we właściwej kolejności. Sterownik FM6126A 16 MHz działa z RUL6024, kratka równa.
- Czarny: jedna kropka w rogu. Szary: wszystkie 4 panele równo, bez martwych diod.
- Pomiar z gniazdka (płytka z laptopa): czarny 5,1-5,2 W, szary (`kCalibrationGray`, 100%) 11,4 W.
- Przeliczenie (sprawdzone): sprawność 0,9, 5 V: spoczynek 5,15 W × 0,9 / 5 = 0,93 A, szary 11,4 W × 0,9 / 5 = 2,05 A. Wypełnienie wzoru 96 przy 8 bitach to 25/255 = 0,098, więc pełna biel = (2,05 − 0,93) / 0,098 = **11,5 A**. Zgodne z pomiarem jednego panelu (0,26-0,28 A na panel przy szarym).
- Model domyślny (0,8 A i 16 A) zawyża pełną biel o ok. 40%, a spoczynek lekko zaniża (0,8 zamiast 0,93).
- Ograniczenie wniosku: pełną biel wyznaczono z jednego punktu przy wypełnieniu 10%, przy założeniu, że prąd rośnie liniowo z wypełnieniem (sterownik prądowy). Dopiero po Etapie 6 można to sprawdzić drugim punktem, np. jasnym wzorem na małej jasności.

**Warianty w programie testowym** (kolejność: najpierw to, co działa na naszym panelu, potem to, co ktoś uruchomił na tym modelu; BOOT przełącza na następny):

| Nr | Nazwa na ekranie | Ustawienia | Po co |
|---|---|---|---|
| 1 | FM6126A 16 MHZ | FM6126A (rejestry inicjalizacyjne), 16 MHz, `latch_blanking` 4 | **sprawdzony na naszym panelu 2.12.2026** |
| 2 | SHIFTREG 10 MHZ B1 | SHIFTREG, 10 MHz, `latch_blanking` 1 | konfiguracja z #793 |
| 3 | FM6126A 10 MHZ B1 | FM6126A, 10 MHz, `latch_blanking` 1 | billbrach w #525: SHIFTREG albo FM6126A działa |
| 4 | LAT 3 TAKTY 10 MHZ | `DP3246`, 10 MHz, `latch_blanking` 1 | zapasowy, LAT 3 takty; ma też własną inicjalizację rejestrów DP3246 i `clkphase = true`, więc to próba doświadczalna |
| 5 | SHIFTREG 10 MHZ | jak 2, ale `latch_blanking` domyślne (4) | dawny wariant |
| 6 | SHIFTREG 16 MHZ | SHIFTREG, 16 MHz, `latch_blanking` 4 | zapas |

Gdyby przy 4 panelach (dłuższy łańcuch) wariant 1 dawał błędy, próbować po kolei pozostałych. Gdyby żaden wariant nie zadziałał: czysty SHIFTREG z LAT na 3 taktach wymaga zmiany w bibliotece (funkcja `applyRowControlPulses` jest prywatna, dodanie `BIT_LAT` na kolumnach szerokość-3 i szerokość-2 nie da się zrobić z zewnątrz). Nie jest przygotowany, bo nic go na razie nie uzasadnia. Drugi ratunek: inne panele (autor biblioteki proponował to w #525).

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
| Scalak paneli (RUL6024) nie startuje | średnie | na jednym panelu działa wariant 1 (FM6126A 16 MHz); przy 4 panelach 6 wariantów w programie testowym, potem łatka biblioteki z LAT 3 takty albo inne panele; wcześniej planowana własna sekwencja init FM6127 (zdjęcia pokazały RUL6024, nie FM6127; wzór miał być w `hzeller/rpi-rgb-led-matrix`, plik `lib/framebuffer.cc`) |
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
| `dane.json` | budżet 28 KB (limit tablicy 200 KB, `docs/03_dane.md`) | parsowanie w PSRAM |

Obliczenia: linia nocy dla 8192 diod to kilka-kilkanaście ms na ramkę (sinusy w float, FPU ESP32-S3). Mapa nie ma animacji startowej, więc wystarczy ją przerysować przy zmianie minuty, pary miast i fazy migania. Tarcza Księżyca z nadpróbkowaniem 4x4 to ok. 17 tys. próbek, liczyć raz na minutę i trzymać w buforze. SGP4 dla ISS: raz na sekundę wystarczy.

Jasność nocna ok. 25%: przy niskiej jasności i małej głębi koloru ciemne odcienie (światło Ziemi na Księżycu, orbity `#1e1e28`, separator `#262626`) mogą zniknąć albo zrobić się nierówne. Dobrać korekcję gamma (CIE) i minimalne poziomy w symulatorze z podglądem "jak przy 25%", potem potwierdzić na panelu.
