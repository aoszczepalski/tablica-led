# 17. Pilot: nowy układ strony (zaakceptowany, wdrożony 5.12.2026)

Stan 5.12.2026: właściciel zaakceptował makietę i odpowiedział na osiem pytań (poniżej, "Decyzje właściciela"). Układ jest wdrożony w kodzie (strona, rdzeń, firmware, testy). Reszta dokumentu to opis z etapu makiety; tam, gdzie mówi inaczej niż "Stan wdrożenia", aktualny jest "Stan wdrożenia".

## Decyzje właściciela (5.12.2026)

1. Zegary, Voyager i ISS: tylko podpisy na kaflach (mapa, niebo, układ słoneczny), bez osobnych ekranów.
2. Trzy grupy (Rynki; Świat i niebo; Inne) i przypisanie kafli jak w makiecie.
3. Świąteczny F5: do wyboru cały rok; w planie doby samoczynnie tylko od 1.12 do 6.01 (sprawdzone testem, logiki planu nie zmieniałem).
4. Wzornik diod nie jest na liście ekranów: przycisk "Test paneli 1 min" w Diagnostyce.
5. Usunięte przyciski Poprzedni, Następny i "Próba F8 (5 minut)" ze strony (polecenia zostały w rdzeniu).
6. F8 tylko w trybach na czas (15 min, 1 h, 3 h); w trybie Na stałe kafel jest nieaktywny z dopiskiem "tylko na czas".
7. Po upływie czasu powrót do wyboru na stałe, a bez niego do planu doby; po restarcie wybór na czas znika (do NVS trafia tylko wybór na stałe).
8. Zwijane sekcje (Maszyna czasu, Notowania, Pobór prądu, Ustawienia ekranów, Dane, Diagnostyka) domyślnie zwinięte.

## Stan wdrożenia

- **Rdzeń:** `core/screen_choice.{h,cpp}`: 17 wierszy (siedem nowych na końcu: `swiat.mapa`, `swiat.niebo`, `swiat.uklad`, `swiat.swieta`, `inne.f8`, `inne.mandelbrot`, `inne.rysowanie`), grupy `kWorld` i `kOther`, warunek `kF8Enabled`, znacznik `timedOnly` (F8), `choicePersistable`. Wzornika diod w tabeli nie ma (uzupełnia go przycisk Diagnostyki: istniejące polecenie `ekran` z `kTest` na 1 minutę). `core/remote.{h,cpp}`: jedno polecenie `wybor` z czasem (`v` wiersz, `min` czas, 0 na stałe), pola `timedChoice`, `timedSinceMs`, `timedUntilMs`, `Shown::timed`; wygasanie w `expireRemote`, kasowanie w `kResume` i przy wyborze na stałe, `validateChoice` kończy wybór na czas, który stracił ekran. `heat` z ujemnym czasem tylko ustawia planszę.
- **Firmware:** `/api/stan` ma `wyborCzas` i `wyborCzasDo` (`firmware/logika/pilot.cpp`, `main.cpp`), zapis w NVS tylko przy wyborze na stałe (`pilot_serwer.cpp`). Wygenerowana strona `firmware/src/tablica/pilot_strona_gen.cpp` (`python tools/zasoby/pilot.py`).
- **Strona:** `firmware/pilot/{index.html,pilot.js,pilot.css}` wg makiety (zrzuty z wdrożonej strony: `docs/img/pilot_wdrozony_*.png`). Nie ma już sekcji "Ekran na czas", starych grup/widoków, ramki `.otwarta`, przycisków Poprzedni, Następny i Próba F8 ani trzech przycisków powrotu (jest jeden "Wróć do planu doby"). Wzorzec wyglądu i zachowania: makieta.
- **Testy:** `tests/test_wybor.cpp` (tabela, stare identyfikatory bez zmian, zapis i odczyt, wybór na czas, F8, rozmiar stanu, zgodność strony z tabelą), `tests/pilot_js/wybor.test.js`.
- **Rozmiar `/api/stan`:** test buduje najgorszy możliwy stan i pilnuje zapasu co najmniej 1 KB w buforze 16 KB.
- **Niesprawdzone:** iPhone z Safari (dotyk, `:focus-visible`, pasek adresu, brak przewijania w bok; strona oglądana tylko w Chrome na 390 px), prawdziwa tablica (F8 z pilota, zapis NVS, powrót po czasie), kompilacja g++ zmian w firmware (tylko CI), wysokość strony po rozwinięciu wszystkich sekcji.

- Makieta: `docs/makiety/pilot_uklad.html` (jeden plik, bez zewnętrznych zasobów, nic nie łączy się z tablicą). Otwórz na telefonie (szerokość 390 px) albo w przeglądarce zwężonej do 390 px. Dane i godziny w niej są zmyślone. Na dole jest ramka "Tylko makieta" z przełącznikiem stanu tablicy (A jak dziś, B: dane jeszcze nie przyszły, C: wszystko działa), tylko do oglądania.
- Zrzuty (390 px, skala 2): `docs/img/pilot_uklad_start.png` (tryb "Na stałe", wybrany Księżyc i niebo), `docs/img/pilot_uklad_na_czas.png` (tryb "1 h": Mandelbrot na godzinę, potem wraca Układ Słoneczny), `docs/img/pilot_uklad_niedostepne.png` (stan B z rozwiniętym "Niedostępne").
- Układ początkowy z adresu, do zrzutów: `#t=15&k=swiat.mapa&s=B&n=1` (tryb, kafel, stan, rozwinięcie).

## Co jest nie tak w obecnej stronie (przyczyny w kodzie)

- Wcześniejszych ekranów nie da się wybrać na stałe, bo tabela wyboru (`core/screen_choice.cpp`) ma 10 wierszy: NOTOWANIA, 4 heat, WIG20, MAG 7, 3 kalendarze. Mapy, nieba, układu, F5, F8, Mandelbrota i wzornika w niej nie ma. Są tylko w liście "Ekran na czas" (`firmware/pilot/index.html`, `EKRANY` w `pilot.js`).
- Dwie sekcje do tego samego: "Ekrany" (polecenie `wybor`, na stałe) i "Ekran na czas" (polecenie `ekran`, z czasem).
- Zdublowany kafel NOTOWANIA: wiersz 0 tabeli jest jednocześnie przyciskiem grupy (`wybor-grupy`) i widokiem (`wybor-widoki`, bo `opisWyboru` listuje wszystkie wiersze, bez filtra po grupie).
- Kropkowana ramka: klasa `.otwarta` (`outline: 3px dotted`) oznacza "grupa rozwinięta", a wygląda jak zaznaczenie.
- Nieaktywne kafle: ramka 4 px i `min-height` jak aktywne, a przyciski `disabled` nie reagują na dotyk, więc "część się nie klika".

## Lista ekranów (źródła w kodzie)

Tylko to, co jest w kodzie (`core/scheduler.h`: `Screen`, `core/screen_choice.cpp`, `core/remote.cpp`) i w `docs/01_ekrany.md`. Kolumna "Wiersz" to propozycja trwałego identyfikatora (nowe wiersze tabeli; zapis w NVS to `1:identyfikator`, więc istniejące zapisy się nie psują, dopisujemy tylko nowe).

| Kafel w makiecie | Grupa | Ekran w rdzeniu | Dziś w wyborze? | Wiersz | Co trzeba w rdzeniu |
|---|---|---|---|---|---|
| NOTOWANIA | Rynki | `kDay` (plan doby) | tak (`notowania`) | bez zmian | nic. To brak wyboru: plan doby, na tablicy domyślnie sam ekran Notowania (`onlyQuotes`) |
| WIG20 | Rynki | `kWig20` | tak (`omowienia.wig20`) | bez zmian | nic do wyboru na stałe; dla trybu "na czas" patrz niżej |
| MAG 7 | Rynki | `kMag7` | tak (`omowienia.mag7`) | bez zmian | jak wyżej |
| HEAT S&P 500, WIG, STOXX 600, KRYPTO | Rynki | `kHeat`, plansza 0 do 3 | tak (`heat.*`) | bez zmian | nic do wyboru; dostępne dopiero gdy `heatEnabled` i wczytany `heatmapy.json` |
| KALENDARZ DZIEŃ, TYDZIEŃ, MIESIĄC | Rynki | `kCalendar`, widok z `Settings::calendarView` | tak (`kalendarz.*`) | bez zmian | nic do wyboru; wymaga wczytanego `kalendarz.json` |
| MAPA ŚWIATA | Świat i niebo | `kMap` | NIE | `swiat.mapa` | nowy wiersz, `ChoiceNeed::kNothing`, `programmed=true` |
| KSIĘŻYC I NIEBO | Świat i niebo | `kSky` | NIE | `swiat.niebo` | jak wyżej |
| UKŁAD SŁONECZNY | Świat i niebo | `kSolar` | NIE | `swiat.uklad` | jak wyżej |
| ŚWIĄTECZNY F5 (Mikołaj) | Świat i niebo | `kXmas` | NIE | `swiat.swieta` | jak wyżej, plus decyzja co poza sezonem (pytanie 3) |
| WARSZAWA, SAMOLOTY (F8) | Inne | `kWarsaw` | NIE | `inne.f8` | nowy warunek `ChoiceNeed::kF8Enabled` (`settings.f8Enabled`); patrz ograniczenia |
| MANDELBROT (F7) | Inne | `kMandelbrot` | NIE | `inne.mandelbrot` | `kNothing`. Paleta zostaje w "Ustawieniach ekranów" |
| WZORNIK DIOD | Inne | `kTest` | NIE (w `EKRANY` jest, ale nie ma go w liście wyboru "na czas") | `inne.wzornik` | `kNothing`; ekran serwisowy (pytanie 4) |
| RYSOWANIE | Inne | brak w rdzeniu | NIE | `inne.rysowanie` | wiersz `programmed=false` (w budowie): ekran C11 jest tylko makietą (`docs/pilot2/ocena.md`) |

Nie ma osobnych ekranów, które wymieniłeś jako osobne kafle:

- **Zegary** to elementy mapy (ramka zegarów na `kMap`), Księżyca i nieba (zegar w rogu) i Układu (zegar w prawym dolnym rogu). Osobnego ekranu zegara w kodzie ani w `docs/01_ekrany.md` nie ma. **Niejasne.**
- **Voyager** to nagłówek ekranu Układ Słoneczny (`VOYAGER 1` i odległość w km), nie osobny ekran. Kafel Układu ma podpis "z Voyagerem 1". **Niejasne.**
- **ISS** to znacznik i ślad na mapie (`kMap`), nie osobny ekran. Kafel mapy ma podpis "zegary, ISS". **Niejasne.**
- **Mikołaj** lata na ekranie świątecznym F5 (`docs/F5_niebo_geochron.md`), więc kafel "ŚWIĄTECZNY F5" z podpisem "Mikołaj, 1.12-6.01".
- **Rysowanie** istnieje tylko jako makieta (C11), kafel jest w "Niedostępne" z powodem "w budowie".
- "Itd.": innych ekranów w kodzie nie znalazłem. Archiwalne makiety (`design/archiwum/`) nie są ekranami.

## Mapowanie na grupy (propozycja)

- **Rynki** (10 kafli): NOTOWANIA, WIG20, MAG 7, 4 x HEAT, 3 x KALENDARZ.
- **Świat i niebo** (4): MAPA ŚWIATA, KSIĘŻYC I NIEBO, UKŁAD SŁONECZNY, ŚWIĄTECZNY F5.
- **Inne** (4): WARSZAWA SAMOLOTY, MANDELBROT, WZORNIK DIOD, RYSOWANIE.

W rdzeniu zmienia się `ChoiceGroup` (dziś 0 do 3: NOTOWANIA, HEAT, OMOWIENIA, KALENDARZ). Grupy w pilocie są tylko widokiem: strona może grupować wiersze po nowym polu "sekcja strony" (Rynki, Świat i niebo, Inne), a `ChoiceGroup` zostaje do zapisu i testów. Wtedy stare identyfikatory i `pinnedGroup`/`pinnedView` nie ruszają się. To decyzja do potwierdzenia przy kodzie.

## Jak działają tryby

Jeden przełącznik nad listą: **Na stałe | 15 min | 1 h | 3 h**. Dotknięcie kafla od razu zmienia ekran na tablicy.

- **Na stałe**: dziś polecenie `wybor` (pole `Remote::choice`, bez końca, przeżywa restart). Bez zmian w semantyce.
- **15 min, 1 h, 3 h**: ekran na czas, potem tablica wraca do tego, co było (wybór na stałe, a gdy go nie ma, do planu doby). Dziś robi to polecenie `ekran` (`kShowScreen` z minutami, limit `kMaxManualMin` = 7 dób, więc 180 min mieści się). Na kaflu, do którego tablica wróci, jest napis "WRÓCI TU", a nad listą baner "Na tablicy: X do GG:MM, potem wraca: Y". Aktywny kafel jest tylko jeden.
- **Problem w rdzeniu:** `kShowScreen` odrzuca WIG20 i MAG 7 (`core/remote.cpp`, bo bez danych pokazałyby BRAK DANYCH), nie zna widoków kalendarza i numer planszy heat ustawia osobnym poleceniem `heat`. Żeby tryb "na czas" działał dla każdego kafla jednym dotknięciem, trzeba jednego polecenia "wybór z czasem": ten sam wiersz tabeli (`choiceIndex`), plus koniec czasu (`choiceUntilMs`), sprawdzany przez `choiceStatus` jak przy wyborze na stałe. Alternatywa: zostawić stare `ekran` dla ekranów bez danych i dopisać wyjątki dla pozostałych (więcej kodu, więcej błędów). Rekomendacja: jedno polecenie z czasem.
- **Wróć do planu doby**: jeden duży przycisk pod listą, zawsze widoczny, wyróżniony kolorem, gdy coś jest przypięte albo trwa nadpisanie (dziś kasuje wybór, nadpisanie, pokaz, jasność ręczną i wygaszenie: `kResume`). Napis "Wróć do planu doby" zastępuje "Wróć do NOTOWAŃ", "Wróć do planu" i "Wróć do teraz i planu" (dziś trzy przyciski o podobnych nazwach). Kafel NOTOWANIA zostaje jako zwykły kafel (brak wyboru).
- **Pokaz wszystkich ekranów (po 20 s)** zostaje jako przełącznik pod listą (`pokaz`).
- Wypadają: "Poprzedni" i "Następny" (przeglądanie jest zbędne, gdy wszystko jest na liście) oraz "Próba F8 (5 minut)" (to samo robi kafel F8 w trybie 15 min). Pytanie 5.

## Po restarcie (NVS)

Bez zmian względem dziś: tylko wybór "Na stałe" jest zapisywany (klucz `wybor`, tekst `1:identyfikator`, `pinnedChoiceText`) i po starcie odtwarzany (`restoreChoice`). Tryby czasowe są tylko w pamięci i po restarcie znikają (tablica wraca do wyboru na stałe albo planu). Nowe wiersze dostają nowe identyfikatory, więc stary zapis nadal się wczytuje, a nieznany identyfikator daje brak wyboru. Zapis przez NVS dla ekranów bez wymagań (mapa, niebo, układ) jest bezpieczny; dla ekranów zależnych od danych obowiązuje stan `kWaiting` (wybór nie jest cofany, dopóki dane nie przyszły).

## Niedostępne ekrany i powody

Kafle niedostępne nie są w siatce, tylko w zwiniętym bloku **Niedostępne (N)** na dole sekcji, z powodem w tym samym wierszu. Dotknięcie wiersza niczego nie robi (to nie przyciski). Teksty powodów jak dziś (`POWODY_WYBORU`): "w budowie", "wyłączone w ustawieniach", "brak danych", "czekam na dane z sieci". Dla F8 nowy powód: "próby F8 wyłączone w ustawieniach". Gdy N = 0, blok się nie pokazuje.

W stanie A makiety (jak dziś na tablicy wg dokumentów): 4 x HEAT ("wyłączone w ustawieniach": `heatEnabled` nie ma pola w portalu, a `heatmapy.json` nie jest pobierany, `docs/01_ekrany.md`), WARSZAWA SAMOLOTY (F8 wyłączone w portalu), RYSOWANIE (w budowie). WIG20, MAG 7 i KALENDARZ zależą od tego, czy wydanie ma pobieranie `spolki.json` i `kalendarz.json` (wg `docs/00_stan.md` jest na gałęzi `firmware`, bez automatu publikującego pliki): bez nich pokażą "czekam na dane z sieci" albo "brak danych" (stan B). Tego nie sprawdzałem na tablicy.

Gdy wybrany ekran straci dostępność, zachowanie jak dziś (`validateChoice`): tablica wraca do NOTOWAŃ, a pilot pokazuje czerwony komunikat z powodem, do następnego wyboru.

## Miejsca w układzie kafli

- Dwie kolumny, odstęp 8 px, kafel min. 56 px wysokości (wymóg dotyku 44 px spełniony z zapasem), nazwa 0,95 rem, podpis 0,72 rem. Nic nie wystaje w bok (`min-width:0`, `overflow-wrap`).
- Rynki: 10 kafli (5 wierszy, pełne dwie kolumny po NOTOWANIA, WIG20 itd.), Świat i niebo: 4 (2 wiersze), Inne: 4 (2 wiersze). Gdy część jest w "Niedostępne", reszta się dosuwa, a nie zostają puste miejsca ani wyszarzone kafle.
- Aktywny kafel: niebieskie wypełnienie (jak aktywny przycisk dziś), napis AKTYWNY raz, w kaflu. Bez grubej białej ramki i bez ramki "otwartej grupy".
- Przełącznik trybu: cztery przyciski w jednym pasku, wysokość 48 px, aktywny wypełniony.

## Kolejność sekcji (wg częstości użycia)

1. Podgląd na żywo i cztery liczby (ekran, jasność, prąd, dane), baner nadpisania.
2. Ekrany (przełącznik trybu, kafle, Wróć do planu doby, Niedostępne, pokaz).
3. Jasność (przyciski, suwak, Słońce, wyłączenie na czas, kino).
4. Maszyna czasu i reszta funkcji Pilota 2.0: Notowania (kraj, pasek, kolory), Pobór prądu i koszt. Zwinięte (`<details>`).
5. Ustawienia ekranów (plansza heat przy trybie "na czas", paleta Mandelbrota), Dane (odśwież).
6. Diagnostyka na końcu, z "Wyloguj wszystkie telefony".

Zwijane sekcje skracają stronę (w makiecie ok. 2400 px przy 390 px szerokości, ze wszystkimi kaflami); rozwija się je jednym dotknięciem. Nie przeniosłem do makiety wszystkich pól bez zmian (np. Diagnostyka ma tylko cztery przykładowe wiersze, pole `#tablica`, widoki zapisane są skrócone); przy kodzie zostają istniejące funkcje z `pilot.js`.

## iPhone Safari

- Cel dotyku min. 44 px: wszystkie przyciski, pola i wiersze `summary` mają `min-height` 44 do 56 px. `touch-action: manipulation` wyłącza opóźnienie podwójnego dotknięcia.
- Brak przewijania w bok: `box-sizing: border-box`, `overflow-x: hidden` na body, siatka z `min-width:0`. Sprawdzone w przeglądarce Chrome (okno 390 px). **Nie sprawdzone na prawdziwym iPhonie z Safari.**
- Fokus: `button:focus { outline: none }` i `:focus-visible { outline: 2px solid #fff }`, czyli ramka tylko dla klawiatury. Dotknięcie nie zostawia ramki, o ile Safari stosuje `:focus-visible` (od Safari 15.4). `-webkit-tap-highlight-color: transparent` usuwa szary błysk. Do sprawdzenia na iPhonie.
- Pola tekstowe i selecty mają 16 px, więc Safari nie powiększa strony przy fokusie.
- Nie ma `position: fixed` ani pasków przy dolnej krawędzi (pasek adresu Safari przesuwa się przy przewijaniu).

## Zmiany do zrobienia przy kodzie (po akceptacji)

- `core/screen_choice.{h,cpp}`: `kChoiceEntries` z 10 na 18 (7 nowych wierszy z `programmed=true` i jeden `programmed=false` dla Rysowania), nowy `ChoiceNeed::kF8Enabled`, nowa grupa albo pole sekcji strony; `choiceStatus` dla F8. Nowe wiersze na końcu tabeli, żeby kolejność starych numerów (`Remote::choice`, `wyborDost`) nie zmieniła się.
- `core/remote.{h,cpp}`: polecenie wyboru z czasem (jeden wiersz tabeli plus minuty), `resolve` z czasowym wyborem, kasowanie w `kResume`.
- `firmware/pilot/{index.html,pilot.js,pilot.css}`: nowy układ wg makiety, `WYBOR` z 18 wierszami, usunięcie `EKRANY` select i sekcji "Ekran na czas". Potem `python tools/zasoby/pilot.py`.
- Testy: `tests/test_wybor.cpp`, `tests/pilot_js/wybor.test.js` (zgodność tabel, kafel nieaktywny, jeden aktywny, brak polecenia z nieaktywnego), nowy test trybu czasowego.
- Uwaga: inni agenci edytują `firmware/pilot/pilot.js`; kod pilota robić po scaleniu ich zmian.

## Ograniczenia ekranów

- **Mapa, Niebo, Układ, F5:** liczą datę z maszyny czasu (`screenTimeMs`), bez danych z sieci poza `dane.json`. F5 w rdzeniu jest w liście "następny/poprzedni" tylko w sezonie 1.12 do 6.01; wybór na stałe poza sezonem technicznie by działał (ekran liczy się z daty), ale nie ma decyzji, czy tak ma być.
- **F8:** wymaga włączonych prób w portalu (`f8Enabled`), wspólnego WiFi i pamięci (`ensureF8` w `main.cpp`: bez pamięci tablica zostaje na ekranie z planu). Bez udanego odczytu samolotów po 30 s szara kropka. Wybór na stałe oznacza stałe odpytywanie adsb.fi (dane do użytku osobistego), co jest poza dotychczasowym "pokazem 5 minut". Na sprzęcie nieuruchomione.
- **Heat:** dostępne po dodaniu pobierania `heatmapy.json` i włącznika w portalu (jeszcze nie ma). Makieta heat czeka na akceptację (`docs/img/heat_makieta.png`).
- **WIG20, MAG 7, KALENDARZ:** potrzebują plików pobieranych osobno od `dane.json`; automat publikujący je i prywatne repo jeszcze nie istnieją (`docs/09_odswiezanie.md`).
- **Wzornik:** nie jest w żadnej rotacji i ma specjalne wyjątki (bez ikony WiFi, `core/wifi_icon.cpp`); pełna biel byłaby przyciemniana ogranicznikiem prądu.
- **Rysowanie:** ekranu nie ma, w budowie.

## Pytania do właściciela

1. Zegary, Voyager i ISS nie są osobnymi ekranami (są na mapie, w układzie i na niebie). Czy podpisy na kaflach ("zegary, ISS", "z Voyagerem 1") wystarczą, czy chcesz osobne ekrany (to nowa funkcja, poza `docs/01_ekrany.md`)?
2. Czy trzy grupy (Rynki, Świat i niebo, Inne) i takie przypisanie kafli (Kalendarz i Heat w Rynkach) są dobre?
3. Czy ŚWIĄTECZNY F5 ma być do wyboru cały rok, czy tylko 1.12 do 6.01?
4. Czy WZORNIK DIOD ma być na liście (to ekran serwisowy do testu paneli), czy ukryty?
5. Czy usunąć "Poprzedni" i "Następny" oraz "Próbę F8 (5 minut)" (zastąpione listą i trybem czasu)?
6. Czy wybór F8 "na stałe" ma być dozwolony, skoro oznacza stałe odpytywanie adsb.fi? Albo F8 tylko w trybach na czas.
7. Czy tryb czasowy ma po 3 h wracać do wyboru na stałe (rekomendacja), a po restarcie znikać?
8. Czy zwijane sekcje (Maszyna czasu itd.) mają być zwinięte domyślnie?

## Czego nie sprawdzono

- Prawdziwy iPhone z Safari: dotyk, `:focus-visible`, zachowanie paska adresu, brak przewijania w bok.
- Obsługa przez prawdziwą tablicę: makieta niczego nie wysyła. Wszystkie polecenia i stany w makiecie są pokazane, nie wykonywane.
- Stan danych na prawdziwej tablicy (które kafle będą niedostępne po wgraniu wydania): przyjęte z dokumentów.
- Dokładne wysokości stron po dodaniu wszystkich istniejących pól Pilota 2.0.
