# Pilot 2.0: ocena pamięci i prądu, kolejność (4.12.2026)

Makieta strony: `docs/pilot2/makieta_pilot2.png` (źródło `makieta.html`). Kod dopiero po akceptacji makiety.
Zasady bez zmian: tylko sieć lokalna, PIN, nadpisania w pamięci RAM (po restarcie wraca plan), automatyczny powrót po 1 h, bufory nowych funkcji w PSRAM, cel: najmniejsza wolna pamięć wewnętrzna co najmniej 33 KB.

Uwaga o liczbach: nic poniżej nie jest zmierzone na płytce. Rozmiary buforów są policzone, reszta to ocena z budowy kodu. Zużycie pamięci wewnętrznej i czas klatki trzeba zmierzyć po wgraniu (Diagnostyka ma teraz czas klatki per ekran).

## A i B (zatwierdzone)

| Funkcja | Pamięć | Prąd | Uwagi |
|---|---|---|---|
| A. Jasność według Słońca z przełącznikiem | kilka bajtów stanu, bez buforów | jasność liczona z wysokości Słońca, w dzień bez zmian względem planu, wieczorem płynnie niżej: prąd raczej niższy | wysokość Słońca już liczy `core/light.cpp` |
| B. Maszyna czasu (ekran, data, krok, przewijanie, widoki) | stan ok. 100 bajtów w RAM; 10 widoków w NVS po ok. 40 bajtów | bez zmian (te same ekrany) | Mapa przy przewijaniu musi przeliczać linię nocy co klatkę: kosztuje czas klatki, dlatego przy przewijaniu ograniczyć do ok. 5 klatek/s. Dzień bez maszyny czasu (tylko bieżące dane, widoczna uwaga w pilocie). Układ Słoneczny, Księżyc i niebo, F5 liczą się z daty w rdzeniu. |

## C1 do C10

| # | Funkcja | Pamięć | Prąd | Ryzyko | Proponowana kolejność |
|---|---|---|---|---|---|
| C1 | Podgląd na żywo | strona i `/api/klatka` już istnieją; bufor 128x64x3 = 24 576 B w PSRAM, wysyłka kawałkami po 1,5 KB z pamięci wewnętrznej | 0 | mały: tylko gdy strona otwarta, ok. 1 raz na sekundę | 3 (dokończyć istniejące) |
| C2 | Aktualizacja z pilota | bufor zapisu w pamięci wewnętrznej na czas pobierania (rząd 4 KB), reszta w PSRAM; kod OTA jest | 0 | największe: zapis flash, mostek rollbacku już jest; tylko nasze wydania z sumą kontrolną, panele wygaszone na czas zapisu; najpierw próby na gałęzi `firmware` | 10 (ostatnia) |
| C3 | Dzień: przypięcie kraju na 1 h, pauza i szybkość paska | kilka bajtów | 0 | mały; dotyka rotacji i paska | 6 |
| C4 | Wyłącznik czasowy 15/30/60 min i tryb kino 5 % | kilka bajtów | niższy (mniej światła) | mały | 2 |
| C5 | Własny napis do 40 znaków (pasek lub pełny ekran na X min) i własne odliczanie do daty | 40 B napisu, data i etykieta ok. 60 B w RAM | 0 | mały; nowy ekran/pasek w rdzeniu: wymaga projektu wyglądu (czcionka bez polskich znaków) | 7 |
| C6 | Alarmy cen dla pozycji paska (próg górny i dolny, baner) | ok. 20 pozycji po ok. 8 B w NVS | 0 | średni: nowy baner na ekranie Dzień, progi liczone przy każdym nowym `dane.json` | 8 |
| C7 | Pokaz: wszystkie ekrany po 20 s | kilka bajtów | bez zmian względem planu | mały | 5 |
| C8 | Wybór kolorów zmian: zielony/czerwony albo cyjan `#8ff0ff` / pomarańcz `#ff8a1a` | 1 bajt w ustawieniach (NVS) | 0 | mały; dotyka goldenów (druga paleta), znaczące dla właściciela, który słabo odróżnia czerwień i zieleń | 1 (przy pierwszej okazji: ma realną wartość) |
| C9 | Prąd na żywo z modelu (A, W, kWh/dobę, zł/rok) | 0 | 0 (tylko pokazuje) | mały; model to przybliżenie, zł/rok wymaga ceny kWh z ustawień: nie zgadywać, pole do wpisania | 4 |
| C10 | Harmonogram ekranów: włączanie ekranów i godzin, F5 święta włącz/wyłącz | tablica ustawień w NVS, ok. 50 B | 0 | średni: dotyka planu dnia (`core/scheduler`) i jego testów 14-dobowych | 9 |

Proponowana kolejność całości: A (jasność), C8 (kolory), C4 (wygaszanie i kino), B (maszyna czasu), C1 (podgląd), C9 (prąd), C7 (pokaz), C3, C5, C6, C10, na końcu C2 (OTA z pilota).

## Do ustalenia po akceptacji makiety

- Czy stan "ręczne sterowanie aktywne" ma też pokazywać mały znak na tablicy (nie ma w specyfikacji, więc bez, chyba że zdecydujesz).
- Cena kWh do szacunku zł/rok (wpisujesz w pilocie).
- Wygląd baneru alarmu cen i własnego napisu: szkic przed kodem.

## Stan wdrożenia (4.12.2026, gałąź firmware, nie na main)

- Makieta zaakceptowana z poprawkami (jeden rząd przewijania: wstecz, pauza, naprzód plus jeden wybór szybkości; dotychczasowe funkcje pod nowymi sekcjami): `makieta_pilot2.png` zaktualizowana.
- A zrobione w kodzie i testach (nie sprawdzone na sprzęcie): przełącznik "Jasność według Słońca" w pilocie (`kSunBrightness`, polecenie `slonce`, `Remote::sunMode`, stan `slonce` i `slonceTryb`), test `pilot_jasnosc_wedlug_slonca_przelacznik_i_powrot_do_planu`. Wyłączona: obowiązuje plan godzinowy. Przełączenie trwa do polecenia "Wróć do planu" (nie ma jeszcze automatycznego powrotu po 1 h: dojdzie razem z banerem "Wróć do teraz i planu" przy B).
- Kolejne: C8, C4, B, C1, C9, C7, C3, C5, C6, C10, na końcu C2. Na main dopiero po potwierdzeniu właściciela, że wersja 65346ff jest stabilna (0 restartów nadzoru, czas klatki OK).
