# Wydanie 7.12.2026: co się zmienia od aef37bd

Kod wydania: commit `c155746` z gałęzi `firmware` (poza tym plikiem gałąź nie różni się od niego). W CI zielone: testy na g++, kompilacja firmware, `proby`. RAM 85 980 B (26,2%), flash 1 998 093 B (59,8%). **Na tablicy nic z tej listy nie było uruchomione.**

## Jak wydać i wgrać

1. PR `firmware` do `main`: https://github.com/aoszczepalski/tablica-led/compare/main...firmware (scalenie bez konfliktów, sprawdzone).
2. Po scaleniu poczekaj, aż workflow `firmware` i `strona` będą zielone i instalator pokaże nową wersję.
3. Wgraj kablem przez `/instalator/` albo przyciskiem aktualizacji w portalu (stary program nie zna jeszcze numerów wydań, więc przyjmie tę wersję).
4. W Diagnostyce wersja to skrót commitu scalającego na `main`, nie `c155746`.

**Uwaga:** część zmian działa od razu po scaleniu, jeszcze przed wgraniem, bo automat danych biegnie z `main` co 5 minut: wykrywanie zamrożonych serii, ochrona przed cofnięciem daty na pasku, pogoda z prognozy. Stary program na tablicy czyta nowy `dane.json` (nieznane pola pomija).

## Domyślnie wyłączone albo puste

| Funkcja | Stan po wgraniu | Jak włączyć |
|---|---|---|
| Heat mapy | wyłączone, nic nie pobierają | portal, sekcja **Heat mapy** (najpierw przygotowanie niżej) |
| Własny plan doby | wyłączony, działa plan domyślny | pilot, edytor planu doby |
| Druga sieć WiFi | nie zapisana | portal, **Druga sieć (z wyprzedzeniem)** |
| Alarmy cen | żadnych progów | pilot, **Alarmy cen** |
| Własny napis i odliczania | puste | pilot, **Napis i odliczanie** |
| Rysowanie | nic nie pokazuje, póki go nie wybierzesz | pilot, **Rysowanie** |

## Co weszło

**Poprawki po diagnostyce z 6.12**
- Ubytek pamięci wewnętrznej: listy Diagnostyki mają stałe miejsca w PSRAM, odpowiedzi z sieci zbierane jednym blokiem. Test: 200 cykli pobierania bez wzrostu.
- Pilot i pamięć: pomiar "po ciszy" po 130 s zamiast 70 s i licznik, kto zamyka połączenie. **Hipoteza, nie potwierdzona poprawka.**
- Kalendarz: próg zgody 26 KB wolnej pamięci i blok 16 KB (było 36 i 20).
- Pasek Notowań płynie dalej po nowych danych. Pogoda: przy milczeniu źródła temperatura z prognozy, tablica trzyma poprzednią do 6 h. Przyczyna "brak pogody" z 19:50 nie jest potwierdzona.

**Pilot**
- Nowy układ: kafle ekranów, tryby Na stałe, 15 min, 1 h, 3 h (F8 tylko na czas).
- Edytor planu doby, rysowanie, własny napis i odliczania, alarmy cen.
- Bufor stanu 20 KB w PSRAM. Największy stan 18 409 B, zapas 2071 B.

**Portal i sieć**
- Druga sieć WiFi, wynik ostatniej próby każdej sieci.
- Aktualizacja: odmowa przy niepotwierdzonej wersji, tylko nowsze wydanie, starsza osobnym przyciskiem.

**Heat mapy**
- S&P 500, WIG, STOXX 600 i krypto z osobnego pliku w prywatnym repo.

**Dane**
- Zamrożona seria (indeksy po 3 sesjach, 10Y po 4), ostrzeżenia w Diagnostyce. Progi godzinowe dla walut i krypto czekają na twoje potwierdzenie.

**Symulator i dokumenty**
- Pilot w symulatorze. **Edytor planu doby w symulatorze nie działa** (poprawka po wydaniu, na tablicy edytor jest osobno wbudowany).
- INSTRUKCJA: płytka ma micro-USB, zasilacz ustawić na 5,10-5,15 V przed zasilaniem płytki z niego.

C2 (aktualizacja z pilota) i "Test po wgraniu" **nie wchodzą** do tego wydania.

## Co odczytać w Diagnostyce

| Kiedy | Co | Dobrze, gdy |
|---|---|---|
| po ok. 180 min i po 4-5 h | pamięć co 10 minut | "wolne" i "bloki zajęte" bez trendu |
| po kilku pobraniach | "po pobraniu wolne" | bez spadku o ok. 1 KB na pobranie |
| po serii ok. 90 odświeżeń i 130 s bez dotykania pilota | "po 130 s ciszy" | blisko 0, do ok. 1 KB |
| wtedy samo | "zamknięcia połączeń pilota" | spisz trzy liczby; mówią, czy zamyka klient czy tablica |
| po godzinie | pobieranie kalendarza | bez rosnącej liczby odłożeń |
| po godzinie | "najmniej od startu" | nie poniżej 12 KB (inaczej podnieść próg kalendarza do 30 KB) |
| po rysowaniu i zapisach napisu lub alarmów | wolne i największy blok | jak przed |

Przy odczycie podaj też czas od startu i powód ostatniego restartu.

## Co przetestować na iPhonie (Safari)

1. Sparuj telefon od nowa.
2. Kafle ekranów: Na stałe i na czas; kafel Ekran, aktywny kafel i napis pod "Wróć do planu doby" pokazują to samo.
3. Plan doby: ułóż, zapisz, restart tablicy, plan zostaje; wyłącz.
4. Rysowanie: strona nie przewija się pod palcem, pełny ekran z obrotem, zapis i wczytanie, drugi telefon widzi "Rysuje inny telefon".
5. Napis z polskimi znakami: podgląd zgadza się z tablicą; pasek i pełny ekran; odliczanie na dziś.
6. Alarm: próg tuż nad ceną BTC, baner po nowych danych, **Skasuj alarm**.
7. Druga sieć: zapisz hotspot telefonu, wyłącz pierwszą sieć, tablica ma przejść na hotspot.
8. Na panelu: czytelność napisu i banera przy nocnej jasności.

Szczegóły testów: `docs/wydanie_lista_zmian_2026-12-06.md`.

## Heat mapy po wydaniu

1. **Najpierw:** w prywatnym repo `tablica-led-dane` brakuje gałęzi `heatmapy` ze składem `heat_sklad.json` (sprawdzone 7.12). Bez niego `heatmapy.yml` kończy się błędem.
2. GitHub, Actions, **heatmapy**, Run workflow na `main`, zaznacz "Policz teraz".
3. Po zielonym przebiegu włącz heat mapy w portalu.
4. Budzik nie jest ustawiony: po jednym ręcznym przebiegu dane z czasem poszarzeją, potem zżółkną.
