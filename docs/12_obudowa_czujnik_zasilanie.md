# Obudowa: czujnik światła i zasilanie płytki z zasilacza paneli

Opracowanie z 3.12.2026, bez sprzętu. **Decyzje właściciela z 3.12.2026: (1) bez lutowania, czujnik BH1750 odłożony; (2) zamiast czujnika jasność według Słońca (część 1a); (3) zasilanie płytki: rekomendacja TAK/NIE w części 2.** Nic nie jest kupione. Ceny i dostępność z wyszukiwania sklepów trzeba sprawdzić przy zamówieniu (nie wpisuję cen, których nie widziałem na stronie sklepu). Rzeczy niesprawdzone są oznaczone wprost.

Założenia obudowy: drewniana rama (wnętrze 641 x 321 mm), czarna akrylowa płyta LED (ok. 29 % przepuszczalności) albo przydymione pleksi 3 mm położone na diodach, panele na płycie HDF 3-4 mm, elektronika z tyłu. Jasność trzeba podnieść 2-3 razy, żeby przez akryl wyglądała tak jak na symulatorze.

## Część 1a. Jasność według Słońca (bez sprzętu, domyślnie włączona)

Zamiast czujnika. Jasność przechodzi płynnie między nocną a dzienną zależnie od wysokości Słońca nad miejscem tablicy (domyślnie Warszawa, `settings.latitude/longitude`; wysokość liczy ten sam rdzeń co dla F5: `sunAltitude` w `core/astro`). Funkcja `sunBrightnessPercent` w `core/light.cpp`:

- Słońce na wysokości `sunDayAltitude` (domyślnie +6 st.) i wyżej: pełna jasność dzienna (`brightnessDay`).
- Poniżej `sunNightAltitude` (domyślnie -6 st.): jasność nocna (`brightnessNight`).
- Pomiędzy: liniowo względem wysokości Słońca, więc bez skoków (Słońce zmienia się o ok. 0,25 st. na minutę; test sprawdza, że jasność zmienia się o mniej niż 2 punkty procentowe na minutę).
- **Plan ekranów (godziny dnia i nocy) bez zmian**, zmienia się tylko jasność. Wygaszenie na brzegach odcinków planu działa jak dotąd (mnożnik).
- Pilot (`brightnessDelta`, wygaszenie) i ogranicznik 3,5 A działają na wierzchu jak dotąd. Czujnik światła (jeśli kiedyś włączony) ma pierwszeństwo przed Słońcem.
- Ustawienia: `sunBrightness` (domyślnie włączone), `sunDayAltitude`, `sunNightAltitude`; w portalu: "Jasność według Słońca" i dwa progi, w symulatorze to samo (przełącznik i progi, widoczne przy przesuwaniu godziny). Zapis w NVS: `sunj`, `sunjd`, `sunjn`.
- Domyślnie włączona, bo nie zmienia sprzętu ani planu ekranów, a ogranicznik prądu działa tak samo. Wyłączenie przywraca jasność "według planu" (dzienna od `dzien_od` do `noc_od`).
- Co to daje w roku (przybliżony wzór astronomiczny policzony osobno, dokładność kilka-kilkanaście minut; rdzeń liczy dokładniej): **21.12** nocna do ok. 7:00, rośnie do pełnej dziennej ok. 8:45, pełna do ok. 14:20, maleje do nocnej ok. 16:10. **21.06** nocna do ok. 3:25, pełna dzienna ok. 5:10 do ok. 20:05, nocna od ok. 21:50. Zimą pełna dzienna trwa więc tylko ok. 5,5 godziny, a przez resztę dnia jasność jest pośrednia lub nocna. Jeśli zimą rano za ciemno, obniż próg dzienny (np. na 0 stopni).
- Do sprawdzenia na sprzęcie (nie mierzyłem): czy zmiany jasności w czasie zmierzchu są niewidoczne jako skoki (rdzeń zmienia jasność ok. co kilkadziesiąt sekund o ułamek procenta; panele mają jasność w krokach, możliwe drobne stopnie).

## Część 1. Czujnik światła (jasność automatyczna): ODŁOŻONY

**Decyzja właściciela 3.12.2026: bez lutowania, czujnik BH1750 odkładamy. Możliwe później przez przylutowanie w serwisie.** Kod czujnika zostaje w repozytorium, domyślnie wyłączony (`autoBrightness = false`), nie szkodzi i nie jest używany. Poniższy opis zostaje na później.

### Decyzja właściciela i co jest zrobione w kodzie

Właściciel zdecydował: automatyczna jasność TAK. W kodzie (**przetestowane na komputerze, na sprzęcie nieuruchomione, domyślnie wyłączone**):

- `core/light.*`: krzywa luksy na jasność, wygładzanie, histereza, ograniczenie szybkości zmian, wyłączenie przy starym odczycie (`tests/test_swiatlo.cpp`, 10 testów).
- `Settings`: `autoBrightness` (domyślnie `false`), `lightDarkLux` 5, `lightBrightLux` 400, `lightMinPercent` 5, `lightMaxPercent` 100, `lightSmoothSec` 10, `lightHysteresis` 3, `lightSlewPerSec` 5, `lightSelfLuxFull` 0. **Wartości krzywej to punkt startowy, nie pomiary**: dostroić na sprzęcie, za akrylem.
- Symulator: haczyk "Automatyczna jasność" i suwak "Światło w pokoju" (skala logarytmiczna, 1 lx do 100 000 lx). Suwak karmi ten sam kod z rdzenia co tablica.
- Firmware: `firmware/src/tablica/swiatlo.*` czyta BH1750 (I2C, GPIO13 SDA, GPIO14 SCL, adres 0x23, tryb 1 lx, odczyt raz na sekundę), brak czujnika nie psuje niczego (odczyt -1, ponowna próba co 30 s). Włącznik w portalu (pole "Automatyczna jasność") i w NVS (`autoj`), domyślnie wyłączony.
- Pilot, Diagnostyka: wiersz "Światło w pokoju" (lux) i jasność automatyczna w procentach.

### Porównanie czujników

| | BH1750 | VEML7700 | TSL2591 | LDR + ADC |
|---|---|---|---|---|
| Zakres | 1 do 65 535 lx (tryb 0,5 lx: do ok. 27 000) | ok. 0 do 120 000 lx (zmienne wzmocnienie) | 0 do 88 000 lx, bardzo duża rozpiętość | zależy od rezystora, krzywa nieliniowa |
| Słabe światło | rozdzielczość 1 lx (0,5 lx w trybie H2); w ciemnym pokoju (kilka lx) wystarcza do ściemniania | bardzo dobra, ułamki luksa | najlepsza z trzech | słaba, wymaga kalibracji i zależy od egzemplarza |
| Odpowiedź | zbliżona do oka, w module gotowy przelicznik na luksy | zbliżona do oka, filtr migotania 100/120 Hz | dwa kanały (widzialny i podczerwień), przelicznik w bibliotece | tylko względna, w luksach trzeba skalować samemu |
| Prostota | I2C, 4 przewody (VCC, GND, SDA, SCL), adres 0x23 | I2C, adres 0x10, biblioteka z przeliczaniem zakresów | I2C, adres 0x29, biblioteka Adafruit | 2 przewody i dzielnik, brak I2C |
| Dostępność (PL) | Botland, Kamami, inni (karty w tabeli niżej) | Botland, Kamami, Gotronik (Gotronik: "wkrótce dostępny", sprawdzić) | Botland, Kamami (Adafruit 1980) | wszędzie |
| Cena | patrz niżej | patrz niżej | najdroższy z trzech | grosze |

**Rekomendacja: BH1750 (moduł GY-302).** Najprostszy i najtańszy, zakres wystarcza do pokoju (za akrylem, w nocy kilka luksów, w dzień kilkaset do kilku tysięcy), prosta logika bez przełączania zakresów. VEML7700 jest lepszy w ciemności i warto go wziąć, jeśli przy próbach okaże się, że 1 lx rozdzielczości to za mało w nocy; ten sam kod, inny adres i inna procedura odczytu (kolejna mała zmiana w `swiatlo.cpp`). LDR odradzam: nieliniowy, wymaga kalibracji i ma słabą powtarzalność, a oszczędza kilka złotych.

Gdzie kupić (strony sklepów widziane w wyszukiwaniu 3.12.2026, **ceny i dostępność sprawdzić przed zamówieniem**):

- BH1750 GY-302: [Kamami](https://kamami.pl/en/light-and-color-sensors/557798-gy-302-module-with-bh1750-light-sensor.html) (uwaga: w wyniku wyszukiwania opis i cena wyglądały na inny układ, sprawdzić, że karta mówi o BH1750), [Botland](https://botland.store/sensors-of-light-and-color/2024-light-intensity-sensor-bh1750.html).
- VEML7700: [Kamami (Gravity)](https://kamami.pl/en/light-and-color-sensors/565964-gravity-i2c-veml7700-ambient-light-sensor-0120klx.html), [Botland (Adafruit 4162)](https://botland.store/sensors-of-light-and-color/23550-veml7700-light-sensor-i2c-stemma-qt-qwiic-adafruit-4162.html).
- TSL2591: [Botland (Adafruit 1980)](https://botland.store/sensors-of-light-and-color/18233-tsl2591-high-dynamic-range-digital-light-sensor-stemma-qtqwiic-adafruit01980--5904422308131.html).

### Miejsce czujnika

Czujnik ma mierzyć światło pokoju, nie światło paneli.

- **Za akrylem (w środku):** mierzy mocno przyciemnione światło, a przy okazji światło własne paneli odbite od akrylu. Zła opcja.
- **Otwór w ramie (dolna albo górna listwa), czujnik patrzy w pokój:** najlepsza opcja. Otwór 3-4 mm, czujnik za nim od wewnątrz listwy, mały pasek czarnego tworzywa albo rurka z czarnego papieru wokół okienka czujnika, żeby nie widział paneli. Dolna listwa chroni od światła z góry (lampy), górna od odbić; zacznij od górnej listwy z okienkiem skierowanym do przodu i w dół.
- **Osłona od paneli:** czarna rurka (np. kawałek koszulki termokurczliwej) na czujniku, otwarta tylko do przodu. Czujnik ma pole widzenia szerokie (BH1750: ok. +-60 stopni), więc osłona jest potrzebna.
- **Własne światło paneli:** w rdzeniu jest kompensacja. `estimateSelfLux` liczy, ile luksów z odczytu to światło paneli: `lightSelfLuxFull` przy pełnej jasności i białej ramce, proporcjonalnie do jasności i średniej jasności ramki. Wartość `lightSelfLuxFull` mierzy się raz: w ciemnym pokoju przy białej ramce i 100 % odczytać lux z Diagnostyki. Domyślnie 0 (bez kompensacji), bo bez sprzętu nie znam liczby. Alternatywa na później: pomiar w chwili wygaszenia diod (OE) w pętli panelu, nie zrobiona, bo biblioteka HUB75 nie ma haka na to i wymagałoby to zmiany sterownika paneli.

### Piny i nakładka Seengreat Rev 2.2

Wnioski ze schematu (opis w `docs/02_sprzet.md`):

- Nakładka łączy ze złączem płytki wyłącznie linie HUB75, 5 V (pin 41) i masę. **Nie wyprowadza żadnego wolnego pinu ani 3,3 V.** Piny GPIO3, 9-14, 35-46 (poza 47 i 48), 0, 19, 20, 43, 44 nie są połączone z niczym na nakładce.
- Gniazdo J4 (puste, na starszą płytkę ESP32) ma tylko 5 V, masę i linie HUB75.
- Nie ma żadnej listwy I2C.

Wolne i bezpieczne piny płytki ESP32-S3-DevKitC-1 N8R8: **GPIO13 (SDA) i GPIO14 (SCL)** (nie PSRAM oktalny 26-37, nie strapping 0/3/45/46, nie USB 19/20, nie linie HUB75 użyte w `firmware/src/wspolne/panele.cpp`: 18, 8, 17, 16, 1, 15, 7, 48, 6, 47, 21, 4, 5). 3,3 V, masa: z płytki.

**Czujnik I2C wymaga więc minimum lutowania** (cztery przewody do pól płytki ESP32: 3V3, GND, GPIO13, GPIO14; płytka stoi w gnieździe nakładki, więc używa się pól lutowniczych od góry płytki, przy złączu pinów). To łamie regułę "bez lutowania" z `CLAUDE.md` (dotyczyła zmian sprzętu). **Decyzja dla właściciela:**

1. **Minimalne lutowanie czterech przewodów do płytki ESP32** (rekomendacja: robi się raz, pewne, pełna funkcja). Przewody z tyłu przez otwór w płycie HDF do czujnika w ramie.
2. **Bez lutowania:** zasilanie 5 V i masa z gniazda J4 przez wtyczki Dupont. Linia sygnałowa tylko przez sieć E (GPIO2 płytki, nie przez bufor 74HC245, bo bufor ma kierunek od płytki do paneli, więc odczyt z paneli nie dochodzi do GPIO2). **Nie sprawdzone**, uważam to za niewykonalne dla I2C, ewentualnie dla LDR; nie rekomenduję.
3. **Bez czujnika:** zostaje plan doby (dzień/noc) plus pilot. Automatyka po prostu się nie włącza, nic nie psuje.

### Algorytm

Opis i liczby w `core/light.cpp` i `core/settings.h`:

1. Odczyt luksów raz na sekundę. Od odczytu odejmujemy światło własne paneli (`lightSelfLuxFull`).
2. Wygładzanie wykładnicze w skali logarytmicznej (stała `lightSmoothSec`, domyślnie 10 s). Przechodzące cienie i błyski nie ruszają jasności.
3. Krzywa: poniżej `lightDarkLux` jasność `lightMinPercent`, powyżej `lightBrightLux` `lightMaxPercent`, pomiędzy interpolacja liniowa względem log10 luksów.
4. Histereza `lightHysteresis` punktów procentowych: jasność rusza dopiero po przekroczeniu różnicy (z wyjątkiem dojścia do granic min i max), potem płynnie, max `lightSlewPerSec` punktów na sekundę. Nie ma migotania jasności.
5. Stary odczyt (ponad 120 s) albo brak czujnika: wracamy do planu doby.
6. Współpraca z resztą: automatyka zastępuje jasność dzienną/nocną, ale zachowuje wygaszanie na brzegach planu doby (mnożnik). Jasność ręczna z pilota (`brightnessDelta`) i wygaszenie (`blank`) działają na wierzchu. Ogranicznik 3,5 A działa na końcu, bez zmian.
7. Domyślny zakres jasności 5 do 100 %: **dla akrylu 29 % trzeba będzie przestawić** `lightMaxPercent` i krzywą po pierwszych próbach, bo jasność maksymalna jest ograniczona przez ogranicznik prądu, nie przez automatykę.

Stałe krzywej (5 lx i 400 lx) są założeniem: ciemny pokój wieczorem to kilka luksów, jasny pokój w dzień kilkaset. Dostroić po zamontowaniu za akrylem.

### Lista zakupów (nic nie kupione, czeka na zatwierdzenie)

| Pozycja | Ile | Uwagi |
|---|---|---|
| Moduł BH1750 GY-302 | 1 (opcjonalnie drugi na zapas) | linki wyżej, sprawdzić cenę brutto |
| Przewód 4-żyłowy cienki (np. LiYY 4x0,14 mm2) albo taśma 4 przewody do Dupont | ok. 0,5 m | z tyłu płyty do listwy ramy |
| Koszulka termokurczliwa czarna 4-6 mm | ok. 3 cm | osłona czujnika od paneli |
| Cyna i lutownica, jeśli nie ma | wg wyboru 1 powyżej | albo lutowanie u znajomego |

### Montaż czujnika (krok po kroku)

Do `docs/INSTRUKCJA.md`, rozdział 11 (dodane).

## Część 2. Zasilanie płytki z zasilacza paneli (jeden kabel do ściany)

### Co jest do ustalenia

Cel: zasilać płytkę ESP32 z tego samego zasilacza 5 V co panele, przez gniazdo DC nakładki, żeby do ściany szedł jeden kabel. Ścieżka: gniazdo DC (J1) przez przełącznik AO4407, szynę VM-IN, diodę SS54 (D6) i bezpiecznik F1 (0,5 A) na szynę 5 V i dalej na pin 5V płytki.

### Analiza

- **Prąd płytki.** ESP32-S3 z WiFi: szczyty nadawania ok. 283-340 mA według not Espressif (nie mierzone u nas). Do tego logika, układy 74HC245 i dioda: łącznie z zapasem 0,4-0,5 A w szczycie. **To jest bezpośrednio na granicy bezpiecznika F1 0,5 A.**
- **Bezpiecznik F1.** Oznaczenie F-SMD0805-0.5A. Samoresetujący PTC 0805 zwykle ma prąd trzymania 0,5 A i prąd zadziałania ok. dwa razy większy, ale rezystancja do ok. 0,85 Ω przy temperaturze pokojowej. W szczycie 0,4 A to ok. 0,34 V spadku i ok. 0,14 W grzania w elemencie 0805, a w ciepłej obudowie prąd trzymania spada. **Nie wiem, czy F1 to PTC czy zwykły bezpiecznik**, nie sprawdzone. Zostaje ryzyko restartu płytki przy szczycie WiFi, gdy F1 się nagrzeje.
- **Dioda SS54 (D6).** Maksymalny spadek 0,55 V przy 5 A, przy 0,3-0,5 A zwykle ok. 0,3-0,4 V (to moja ocena, nie pomiar).
- **Stabilizator płytki (ze schematu Espressif, pobranego 3.12.2026 za zgodą właściciela):** DevKitC-1 v1.1 ma stabilizator **SGM2212-3.3** (SOT-223, U2). Pin 5V płytki idzie wprost na jego wejście (z USB przez diodę Schottky 1N5819, z pinu 5V bez diody). Spadek napięcia stabilizatora wg dostępnych kart (nie oglądałem aktualnej karty producenta, źródła podają 0,35-0,45 V przy 800 mA; **do potwierdzenia w oficjalnej karcie**): przy naszym prądzie 0,3-0,4 A mniej. Wejście musi mieć więc co najmniej ok. 3,3 V + 0,45 V = **3,75 V**, żeby stabilizator trzymał 3,3 V przy 800 mA, a przy 0,4 A wystarczy mniej.
- **Napięcie na pinie 5V płytki przy szczycie WiFi (rachunek, nie pomiar):** zasilacz 5,0 V (nie znam rzeczywistego napięcia zasilacza, zaniżam do 4,95 V po przewodach) minus D6 (SS54) ok. 0,35 V minus F1 ok. 0,34 V (0,4 A razy do 0,85 Ω, jeśli F1 to PTC) daje ok. **4,25 V**. Margines względem 3,75 V: ok. **0,5 V**. **Dla samego stabilizatora i procesora to wystarcza.** Słabym punktem są inne rzeczy.
- **Prawdziwe słabe punkty (dlatego NIE):** (1) F1 0,5 A trzyma prąd szczytu 0,35-0,45 A z zapasem poniżej 20 %, a prąd trzymania PTC maleje z temperaturą (wewnątrz ramy, obok paneli, jest ciepło); nie wiem, czy F1 to PTC czy bezpiecznik jednorazowy (oznaczenie F-SMD0805-0.5A tego nie rozstrzyga), przy bezpieczniku jednorazowym zadziałałby na stałe po jednym szczycie. (2) Szyna 5 V nakładki zasila bufory 74HC245 między płytką (3,3 V) a panelami. Przy 4,25 V wejście bufora wymaga ok. 0,7 razy VCC, czyli ok. 3,0 V, a płytka daje 3,3 V: zapas ok. 0,3 V, mniejszy niż przy zasilaniu z USB (tam ok. 4,6 V). Nie mierzone. (3) Spadki na D6 i F1 są moimi szacunkami. (4) Doniesienie o migotaniu przy takim zasilaniu (poniżej).
- **Wyjścia VH-4P.** Są na szynie VM-IN. Przy zasilaniu z gniazda DC VM-IN ma napięcie, więc **wyjścia VH-4P też mają 5 V**. Nie szkodzi: panele mają własne zasilanie z Wago, a oba źródła to ten sam zasilacz. Dwa połączenia z jednym zasilaczem są w porządku (jedna masa, jedno napięcie, minimalnie inne spadki w przewodach). Odradzam podłączać VH-4P do paneli, zostają puste (jak dotąd). **Nie zasilać "od tyłu" przez VH-4P**: omija F1 i diodę, ale F2 i F3 (4 A) nie chronią płytki, i trzeba by przekonać się, co robi przełącznik AO4407. Bez potrzeby.
- **Zakłócenia (migotanie).** Doniesienie z projektu spandox2/matrix-sign (migotanie przy zasilaniu płytki przez listwę nakładki, gdy włączało się WiFi) **nie jest przeze mnie zweryfikowane** (nie widziałem źródła), traktuję jako ostrzeżenie. Mechanizm jest wiarygodny: szczyt prądu WiFi (ok. 300-340 mA w impulsach ok. 1 ms) powoduje spadek napięcia na F1 i diodzie, a szyna 5 V zasila bufory 74HC245. Spadek poniżej ok. 4,5 V zmienia progi logiczne wejść buforów (74HC245 przy zasilaniu 5 V i sygnałach 3,3 V z płytki ma i tak mały margines). Wspólna masa przez taśmę HUB75 jest już dziś, więc zasilacz wspólny niczego nowego nie dodaje. **Co pomaga (tanio):** kondensator 470-1000 uF 10 V (elektrolityczny low-ESR) plus 100 nF ceramiczny blisko pinu 5V płytki (między 5 V a GND, na wtyku Dupont albo na przewodzie); osobne przewody z Wago do gniazda DC (nie z przewodu paneli), grube (min. 0,5 mm2, krótkie); WiFi w trybie ograniczonej mocy nadawania jest dodatkową opcją programową (`WiFi.setTxPower`), niewdrożoną.

### Rekomendacja: NIE (zasilanie płytki z gniazda DC nakładki)

**NIE.** Napięcie na płytce by wystarczyło (margines ok. 0,5 V przy stabilizatorze SGM2212, rachunek), ale cały łańcuch DC, AO4407, D6, F1 jest zaprojektowany na prąd logiki, a nie na szczyty WiFi. Zapas na F1 jest poniżej 20 % i nic w nim nie jest zmierzone. Jeśli się pomylę, objawem są losowe restarty płytki albo migotanie paneli w zamkniętej ramie, trudne do wytropienia po montażu. Koszt rozwiązania bez ryzyka to jedna mała ładowarka.

**Wariant bez lutowania i bez zmian sprzętu: mała ładowarka USB 5 V schowana w ramie, zasilana z tego samego przedłużacza co zasilacz paneli (jeden przewód do ściany).**

- Ładowarka sieciowa USB 5 V, min. 1 A (płytka z WiFi ok. 0,3-0,5 A w szczycie, więc 1 A daje ponad dwukrotny zapas), możliwie mała wtyczkowa albo szynowa, od znanego producenta (tania ładowarka to częsta przyczyna zakłóceń).
- Krótki kabel USB do **gniazda UART płytki** (to gniazdo ma CP2102N, służy też do wgrywania). Gniazdo DC i USB-C nakładki zostają puste, wyjścia VH-4P też.
- Ładowarka wpięta do tego samego przedłużacza (listwy) co zasilacz paneli, listwa za ramą z jednym przewodem do ściany.
- Zasilenie płytki z jej USB to dokładnie to, co działa dziś na biurku (test 4 paneli 2.12.2026). Nic nowego do sprawdzenia poza ładowarką.
- Przy wgrywaniu kablem z komputera: wyjmij kabel ładowarki z płytki, włóż kabel z komputera (nigdy dwa naraz). Aktualizacje przez WiFi (OTA) nie wymagają kabla.
- Zakłócenia: ładowarka i zasilacz paneli mają wspólną masę przez taśmę HUB75 (jak dziś z komputerem). Nie było tu problemów w teście.

### Lista części (nic nie kupione, czeka na zatwierdzenie)

| Pozycja | Ile | Uwagi |
|---|---|---|
| Ładowarka USB 5 V 1 A lub więcej, mała | 1 | od znanego producenta; sprawdzić cenę brutto i wymiary przed zakupem |
| Kabel USB do gniazda UART płytki, krótki (ok. 0,5 m), z przewodami danych | 1 | taki sam jak dziś używany do komputera, można użyć obecnego |
| Przedłużacz z dwoma gniazdami (lub listwa), krótki | 1 | jeśli nie ma, jeden wspólny wtyk do ściany |

### Schemat połączeń

```
Gniazdko ----> przedluzacz/listwa za rama
                  |-- zasilacz 5 V paneli --> Wago --> panele (jak dotad)
                  '-- mala ladowarka USB 5 V --> kabel USB --> gniazdo UART plytki ESP32
Nakladka Seengreat: gniazdo DC, USB-C i wyjscia VH-4P zostaja puste.
```

### Gdyby jednak zasilać z DC (wyłącznie za osobną zgodą, nie rekomendowane)

Procedura i test zostają w `docs/INSTRUKCJA.md`, rozdział 12 (oznaczone "nie rekomendowane"). Wymaga pomiaru napięcia na pinie 5V płytki przy białym ekranie z WiFi (min. 4,0 V), sprawdzenia F1 palcem po 10 minutach i obserwacji migotania; do tego kondensator 1000 uF 10 V z 100 nF przy płytce.

### Otwarte punkty (nie sprawdzone)

1. Dokładny spadek stabilizatora SGM2212 (oficjalna karta producenta, nie oglądana).
2. Czy F1 to PTC (typ i rezystancja).
3. Rzeczywisty spadek na D6 i F1 (pomiar, tylko jeśli ktoś będzie próbował wariantu DC).
4. Doniesienie o migotaniu w spandox2/matrix-sign (źródło nieoglądane).
5. Czy 74HC245 na nakładce to rodzina HC (progi 0,7 VCC) czy HCT: nie sprawdzane w tym przeglądzie (z `docs/02_sprzet.md` wynika HC).
