# Stan projektu

Aktualizacja: 15.12.2026. Prowadzony przy każdym wydaniu i każdej decyzji właściciela.

## Stan na 15.12.2026
- Na tablicy: 9c569bc (program). Stabilna pod względem pamięci (odczyt z 15.12 07:06: 6 d 23 h, pamięć 45/29 KB, najmniej 23 KB, 0 błędów, 0 zacięć).
- **N1 wdrożone 15.12.2026 rano** (przeklikał Claude w Chrome): PR #4 (etap 1, kopie i przywracanie stanu) i PR #5 (etap 2, stan automatu w prywatnym repo, publicznie tylko przykłady) scalone na `main` (6d6abdb). Przebieg `kopie-n1` zielony, `strona` zielona dwa razy (drugi z "Odśwież teraz" czyta stan z gałęzi `stan`, `kalendarz.json` na prywatnym `main`). Tablica pobrała `dane.json` o 07:37 (200). `kalendarz.json` do sprawdzenia po próbie 07:51 i po godzinie (czeka na właściciela: "kalendarz OK"). Instrukcja i cofnięcie: `docs/n1/INSTRUKCJA_WDROZENIA.md`, opis: `docs/10_prywatne_repo.md`.
- `firmware` (scalone z `main` 15.12, CI zielone, na sprzęcie nieuruchomiony): kolejka z 11.12, stabilizacja 12.12, Diagnostyka po rozwinięciu, sanie z ogonem iskier (15.12). Lista: `docs/wydanie_lista_zmian_nastepne.md`. PR firmware -> main przygotowany, **do otwarcia dopiero po "kalendarz OK" właściciela**, bez scalania bez zgody.
- Kalendarz: 8 pozycji bez daty zostaje bez zgadywania (adnotacje w `pipeline/kalendarz_terminy.yaml`). Spółek PL (PKO BP, Orlen, Allegro, dywidendy WIG20) nie sprawdzać, dopóki właściciel nie poda adresów.
- Ticker "u8": czeka na zdjęcie od właściciela, nic nie zmieniać (hipotezy w rozmowie z 15.12).
- Stabilizacja: punkty 1, 2, 5, 6, 8, 9, 10 z `docs/raport_stabilizacja_2026-12-11.md` zrobione, raport `docs/raport_stabilizacja_2026-12-12.md`. Punkty 3, 4, 7 czekają na pomiar na tablicy.
- Do odczytu po następnym wgraniu: czas pierwszej klatki, stos per ekran, `tablica.local` po zerwaniu WiFi 2 s, wiersz "pamięć pilota", rysowanie na iPhonie, Diagnostyka po rozwinięciu, sanie na ekranie świątecznym.
## Tablica (historia)
- Ostatni wcześniej zapisany odczyt: 9ed7016. Lista wydania 5.12: `docs/wydanie_lista_zmian_2026-12-05.md`.
- Wydanie PR #1 firmware -> main (5.12.2026, cdb59ff): nadzór pętli, F8 wg pamięci, stosy, licznik pobrań, pilot z sekcją Ekrany, heat mapy (domyślnie wyłączone), astronomia, kolory, N2-N11 automatu.
- Druga sieć WiFi z wyprzedzeniem (6.12.2026): portal ma sekcję "Druga sieć (z wyprzedzeniem)", tablica próbuje ostatniej działającej sieci, potem drugiej, bez restartu i bez kasowania zapisu. Opis: `docs/INSTRUKCJA.md`, `docs/11_odpornosc.md` punkt 7. Do sprawdzenia na sprzęcie: prawdziwa zmiana sieci i kody powodów.
## Symulator
- Strona główna: https://aoszczepalski.github.io/tablica-led/ (z main). Podgląd prób z gałęzi firmware: https://aoszczepalski.github.io/tablica-led/proby/ (baner z gałęzią, commitem i datą budowy; powstaje workflow `proby`, który wywołuje `strona`).
- Przycisk "Tylko tablica (pełny ekran)": sam obraz, dotknięcie pokazuje wybór ekranu i odświeżenie danych. Numer wersji rdzenia w prawym dolnym rogu.

- Pilot w symulatorze (6.12.2026, gałąź robocza, niewypchnięte): `.../pilot/` to ta sama strona co `firmware/pilot/`, z rdzeniem w przeglądarce zamiast tablicy; lista ekranów na stronie symulatora z tabeli rdzenia; token czyta też `spolki.json` i `kalendarz.json` z prywatnego repo. Opis, ograniczenia i niesprawdzone: `docs/04_symulator.md`. CI Emscripten i Safari niesprawdzone.

## Świeżość wartości
- Jedna reguła wg kalendarza rynku: biała, ciepła szara `#b0a690` (o sesję w tyle), żółta z datą (10Y, dwie sesje w tyle). Opóźnienia publikacji rentowności w `pipeline/opoznienia_publikacji.json` (mediana z kilku dni, próbki krótkie; bondspot +1,0 h pod drugi fixing). Tolerancja po otwarciu: opóźnienie źródła plus 5 minut, tablica budzi się wokół terminów szarzenia i żółknięcia (firmware: pola `szara_od_utc`, `zolta_od_utc`, do wgrania z kolejnym wydaniem).

## Kontrola serii (6.12.2026, wchodzi z następnym wydaniem)
- Pasek ma ochronę przed cofnięciem daty jak 10Y i stopy (N5), a pasek i 10Y wykrywają zamrożoną serię (3 sesje bez zmiany wartości; waluty i krypto w godzinach, stopy wyłączone): stara wartość na tablicy i wiersz "Kontrola serii" w Diagnostyce. Progi godzinowe i próg 3 dla 10Y czekają na potwierdzenie właściciela: `docs/03_dane.md`, "Zamrożona seria i cofnięta data". Do wgrania razem z nową wersją firmware (pole `kontrola_serii` czyta rdzeń); niesprawdzone na prawdziwych danych na żywo.

## Czeka na gałęziach
- `firmware`: rdzenie ekranów SPÓŁKI (WIG20, MAG 7) i KALENDARZ (dzień, tydzień, miesiąc) w budowie; bez pipeline'u i pobierania pliku w firmware przyciski pokażą "brak danych".

- `firmware` (5.12.2026): pobieranie `spolki.json` (2 razy na dobę po GPW i USA) i `kalendarz.json` (co 45 min i okna publikacji) w firmware, osobnymi połączeniami po `dane.json`, zgoda wg pamięci jak dla F8, przyciski WIG20, MAG 7 i KALENDARZ aktywne po wczytaniu pliku, wiersze w Diagnostyce. Testy komputerowe zielone, kompilacja i sprzęt niesprawdzone, brak automatu publikującego pliki i prywatnego repo z nimi (opis: `docs/09_odswiezanie.md`, sekcja "Pliki dodatkowe").

## Pilot: nowy układ strony (gałąź `firmware`, 5.12.2026)
- Wdrożony zaakceptowany układ (`docs/17_pilot_uklad.md`): jedna lista kafli w trzech grupach, tryb Na stałe/15 min/1 h/3 h, F8 tylko na czas, wzornik jako "Test paneli 1 min" w Diagnostyce, zwijane sekcje; w rdzeniu 17 wierszy wyboru i polecenie `wybor` z czasem. Strona oglądana tylko w Chrome na 390 px, kompilacja g++ i iPhone Safari niesprawdzone.

## Rysowanie z telefonu (C11, 6.12.2026)
- Zaprogramowane po akceptacji makiety (`docs/18_rysowanie.md`, sekcja 9): plotno 128x64 i cofanie 50 krokow w PSRAM, plik `.rys` z CRC32, 16 rysunkow plus Szkic, sesja jednego telefonu, ekran `kDrawing`, wiersz `inne.rysowanie` zaprogramowany, sekcja "Rysowanie" na stronie pilota, rysowanie dziala tez w `/pilot/` symulatora. Ogranicznik pradu bez wyjatku. Test pamieci (500 polecen, zapis i wczytanie): netto 0 B, pamiec wewnetrzna +0, sesja 294 912 B PSRAM; `/api/stan` max 15 645 B z 20 480 B. **Na tablicy nieuruchomione, kompilacja `rysowanie.cpp`, `pilot_serwer.cpp`, `main.cpp`, `pamiec.cpp` tylko w CI, dotyk na iPhonie niesprawdzony.**

## Otwarte sprawy i decyzje
- Odczyt Diagnostyki z dbb889e: etapy pierwszego pobrania (ubytek ok. 40 KB), pamięć netto pilota, test 20 kliknięć w 5 s, limit nagłówka HTTP. Po nim decyzja: własny sdkconfig (WiFi w PSRAM), 8 / 7 / 6 bitów pamięci panelu.
- Heat mapy: akceptacja makiety `docs/img/heat_makieta.png`. Do rozstrzygnięcia: kryptowaluty ze stablecoinami, legalne źródło kapitalizacji, pokrycie etykiet STOXX.
- Plan doby (kod, 6.12.2026): zrobiony wg `docs/19_plan_doby_edytor.md` (rdzeń `core/user_plan.*`, NVS blob "planu", `/api/plan`, strona `plan.js`), testy lokalne 325 OK, kompilacja g++ w CI zielona (8a00a42: RAM 86 100 B = 26,3%, flash 1 896 429 B = 56,7%). Niesprawdzone: sprzęt, iPhone/Safari.
- Poprawka OTA w portalu (6.12.2026, 0044bd0): odmowa zapisu przy niepotwierdzonej wersji, tylko nowsze wydanie (numer wydania), powrót do starszej z potwierdzeniem; CI zielone (7c88d96). Niesprawdzone: sprzęt.
- Pilot 2.0 (6.12.2026): makiety C5 (`docs/20_c5_napis_odliczanie.md`), C6 (`docs/21_c6_alarmy_cen.md`) i C2 (`docs/22_c2_aktualizacja_z_pilota.md`) gotowe, tylko dokumenty i makiety, **kod w kolejce** (rekomendacje z nich przyjęte w `docs/decyzje_bez_pytania.md` do przeglądu hurtem). C10 zamknięty przez edytor planu doby (`docs/23_c10_zalatwia_edytor_planu.md`). C11 Rysowanie: makieta zaakceptowana, kod na osobne polecenie. Otwarte przed kodem C2: podpis cyfrowy wydań (wymaga kluczy właściciela), luka w portalu (zapis przy wersji "do sprawdzenia" nadpisuje kopię zapasową).
- Zasilanie płytki: zmierzone jałowe 5,33 V, wg oceny w porządku (INSTRUKCJA, rozdz. 12); wariant stałego zasilania z Wago dalej niesprawdzony.
- Poniedziałek 7.12 ok. 9:30: sprawdzić "Pierwsza cena dnia" (WIG).
- Twardy limit 4,0 A jest modelowy: wymaga kalibracji watomierzem.
- Prywatne repo z danymi: etap 3 dopiero po osobnym słowie właściciela.
- Poprawka OTA w portalu (6.12.2026, niesprawdzona na sprzęcie): odmowa zapisu przy niepotwierdzonej wersji, instalacja tylko nowszego numeru wydania, powrót do starszej z potwierdzeniem; `firmware/logika/ota_zasady`, `docs/wydanie_lista_zmian_2026-12-06.md`.
- Żywe sprawdziany decyzji banków (FOMC 9.12, EBC i BoE 17.12): tabela do wypełnienia po zdarzeniu, NIESPRAWDZONE: `docs/16_zywe_sprawdziany_decyzji.md`.

- Diagnostyka 4 h 33 min (6.12.2026, aef37bd), poprawki w kodzie, niewgrane: (1) ubytek pamięci wewnętrznej to rosnące listy Diagnostyki w trzech kopiach, teraz stałe sloty w PSRAM (`tekst_pierscien.h`, `LineList::reserve`), zbieranie odpowiedzi jednym blokiem; (2) pilot: okno pomiaru 70 s było krótsze niż TIME_WAIT lwIP (120 s), zmienione na 130 s, licznik kto zamyka połączenie, `Connection: close` świadomie bez; (3) progi zgody dla plików dodatkowych 26 KB / blok 16 KB; (4) pasek Notowań płynie dalej po nowych danych, pogoda "teraz" z prognozy i zatrzymywana do 6 h. Szczegóły i co odczytać po wgraniu: `docs/wydanie_lista_zmian_2026-12-06.md`. Pomiar na sprzęcie nadal potrzebny (szczególnie pilot i prawdziwy największy blok).

## Ostatnie liczby z Diagnostyki (9ed7016, 18 min, ok. 280 zapytań pilota)
- Pamięć przed pobraniem 49-50 KB, największy blok 30 KB, minimum 27-28 KB.
- Zawieszenia 0, restarty nadzorcy 0, wolny stos pobierania 6,2 KB, nadzorcy 2,9 KB, zamiana bufora 9 ms.

- Rysowanie C11 (f46cc78): kompilacja firmware w CI zielona, RAM 87 580 B (26,7%), flash 1 952 653 B (58,4%); job rdzen jeszcze trwal przy sprawdzaniu (lokalnie 341 testow OK). Na sprzecie nieuruchomione.

## Własny napis i odliczania (C5, 7.12.2026)
- W kodzie rdzenia, firmware, strony pilota i symulatora; testy komputerowe zielone. Kompilacja g++ (CI), panel, NVS i iPhone niesprawdzone. Lista do sprawdzenia: `docs/wydanie_lista_zmian_2026-12-06.md`.

## Alarmy cen (C6, 7.12.2026)
- W kodzie rdzenia, firmware, strony pilota i symulatora; testy komputerowe zielone. Kompilacja g++ (CI), panel, NVS, zachowanie na żywych danych i iPhone niesprawdzone. Histereza 0,5% i 6 godzin to propozycje bez danych o zmienności.

- CI: pilne poprawki pamieci, rdzen zielony na 74b3bd7, kompilacja zielona (RAM 85 460 B 26,1%, flash 1 953 957 B 58,5%). C5 (7850304): rdzen i kompilacja zielone, RAM 85 940 B (26,2%), flash 1 978 257 B (59,2%).

## Aktualizacja programu z pilota (C2, 7.12.2026)
- W kodzie (logika, firmware, strona pilota, opis wydania); testy komputerowe zielone. Pełna kompilacja firmware (CI), zapis do partycji, panel, stos zadania pobierania, próg 21 KB i iPhone niesprawdzone. Pierwsze wydanie z C2 trzeba wgrać portalem albo kablem. Szczegóły: `docs/wydanie_lista_zmian_nastepne.md`.

## Pilot w symulatorze (7.12.2026)
- Naprawiony edytor planu doby (brakujący `plan.js` i adresy planu); aktualizacja programu udawana i opisana jako symulacja. Sprawdzone lokalnie (kompilator zig): test `tests/sim/pilot_strona.mjs` i przeglądarka (plan, aktualizacja, sieci). Wersja z Emscriptena i publikacja niesprawdzone.

## Test po wgraniu w pilocie (7.12.2026)
- W kodzie (Diagnostyka strony pilota, `/api/samotest`, symulator); testy komputerowe zielone. Kompilacja firmware (CI), wynik na tablicy, kopiowanie na iPhonie i 30 minut z włączonym ekranem niesprawdzone. Opis i kroki: `docs/wydanie_lista_zmian_nastepne.md`.


- CI: C2 i symulator (047813d) zielone: rdzen, kompilacja, proby; RAM 86 004 B (26,2%), flash 2 021 709 B (60,5%).

- CI: prog miesiecznych 10Y i pomiar ciszy pilota (30328ff): rdzen i kompilacja zielone, RAM 86 052 B (26,3%), flash 2 039 281 B (61,0%). Na sprzecie i w produkcji nieuruchomione (wejda z wydaniem 10.12).
