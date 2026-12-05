# Stan projektu

Aktualizacja: 5.12.2026 (reguła świeżości na main). Prowadzony przy każdym wydaniu i każdej decyzji właściciela.

## Tablica
- Wersja na tablicy (ostatni odczyt Diagnostyki): 9ed7016. Właściciel wgrywa dbb889e i odeśle odczyt.
- Ostatnie wydanie na main: dbb889e (nowy serwer pilota, C7, C9, pomiary pierwszego pobrania i pamięci netto, mapa: morze i noc, beż, A, C8, C4, C12, B, C1). Instalator pokazuje dbb889e.

## Symulator
- Strona główna: https://aoszczepalski.github.io/tablica-led/ (z main). Podgląd prób z gałęzi firmware: https://aoszczepalski.github.io/tablica-led/proby/ (baner z gałęzią, commitem i datą budowy; powstaje workflow `proby`, który wywołuje `strona`).
- Przycisk "Tylko tablica (pełny ekran)": sam obraz, dotknięcie pokazuje wybór ekranu i odświeżenie danych. Numer wersji rdzenia w prawym dolnym rogu.

## Świeżość wartości
- Od tego wydania jedna reguła wg kalendarza rynku: biała, ciepła szara `#b0a690` (o sesję w tyle), żółta z datą (10Y, dwie sesje w tyle). Opóźnienia publikacji rentowności w `pipeline/opoznienia_publikacji.json` to mediana z kilku dni (próbki krótkie, do poprawy po dłuższym pomiarze). Zmiana dotyka też firmware (parser pól `szara_od_utc`, `zolta_od_utc`): do wgrania po następnym wydaniu, bez niego tablica używa dawnych reguł.

## Czeka na gałęziach
- `pilot2` / `firmware`: C3 (pokaz, przypięty kraj, pasek), makieta heat map, poprawka stanu paska w golden `dzien_*` (testy lokalnie OK, do wypchnięcia i sprawdzenia w CI).

## Otwarte sprawy i decyzje
- Odczyt Diagnostyki z dbb889e: etapy pierwszego pobrania (ubytek ok. 40 KB), pamięć netto pilota, test 20 kliknięć w 5 s, limit nagłówka HTTP. Po nim decyzja: własny sdkconfig (WiFi w PSRAM), 8 / 7 / 6 bitów pamięci panelu.
- Heat mapy: akceptacja makiety `docs/img/heat_makieta.png`. Do rozstrzygnięcia: kryptowaluty ze stablecoinami, legalne źródło kapitalizacji, pokrycie etykiet STOXX.
- Pilot 2.0 dalej: C5 i C6 (potrzebny wygląd), C10 (harmonogram), C11 Rysowanie (makieta do akceptacji), na końcu C2 (OTA z pilota).
- Zasilanie płytki: zmierzone jałowe 5,33 V, wg oceny w porządku (INSTRUKCJA, rozdz. 12); wariant stałego zasilania z Wago dalej niesprawdzony.
- Poniedziałek 7.12 ok. 9:30: sprawdzić "Pierwsza cena dnia" (WIG).
- Twardy limit 4,0 A jest modelowy: wymaga kalibracji watomierzem.
- Prywatne repo z danymi: etap 3 dopiero po osobnym słowie właściciela.

## Ostatnie liczby z Diagnostyki (9ed7016, 18 min, ok. 280 zapytań pilota)
- Pamięć przed pobraniem 49-50 KB, największy blok 30 KB, minimum 27-28 KB.
- Zawieszenia 0, restarty nadzorcy 0, wolny stos pobierania 6,2 KB, nadzorcy 2,9 KB, zamiana bufora 9 ms.
