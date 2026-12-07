# 19. Pilot: edytor planu doby (makieta do akceptacji)

Stan 6.12.2026: **makieta zaakceptowana (decyzje niżej), kod napisany i przetestowany na komputerze (sekcja "Wdrożenie" na końcu); na tablicy i w telefonie nieuruchomiony.** Dokument i makieta uzgodnione z kodem gałęzi `pilot2` (po scaleniu: 17 wierszy tabeli wyboru, wybór z czasem, bufor stanu 20 KB, F8 tylko na czas).

- Makieta: `docs/makiety/pilot_plan_doby.html` (jeden plik, bez zewnętrznych zasobów, nic nie łączy się z tablicą, szerokość 390 px). Dane i godziny są zmyślone. Na dole ramka "Tylko makieta": dzień (środa, piątek, sobota, lato), godzina, co robi pilot, stan tablicy, plan startowy. Układ początkowy z adresu, np. `#p=przyklad&dz=pt&h=23:30&o=stale` (parametry: `p` plan, `dz` dzień, `h` godzina, `o` pilot, `tab`, `s`, `f=add|edit`, `od`, `do`, `fs`).
- Zrzuty 390 px (skala 2) w `docs/img/`: `pilot_plan_domyslny.png` (plan domyślny, jak dziś), `pilot_plan_przyklad.png` (przykład właściciela: 7-17 Notowania, 17-22 mapa, 22-7 niebo; oś doby, lista, "Teraz" i "Za godzinę"), `pilot_plan_weekend.png` (zakładka Weekend, inny plan), `pilot_plan_dodaj.png` (formularz, przedział przez północ 22-7), `pilot_plan_blad.png` (walidacja: początek równy końcowi), `pilot_plan_limit.png` (12 przedziałów, limit), `pilot_plan_pilot.png` (wybór na stałe z pilota ma pierwszeństwo, niezapisane zmiany, piątek 23:30 i plan weekendu o północy).
- Reguła z `CLAUDE.md` ("w JS nie liczymy planu"): JS w makiecie liczy "Teraz" i "Za godzinę" tylko, żeby makieta działała. Na prawdziwej stronie liczy to rdzeń na tablicy, a strona pokazuje wynik.

## Co plan doby robi dziś (sprawdzone w kodzie)

- Rdzeń (`core/scheduler.cpp`, `core/settings.h`: `Schedule`) ma pełny plan: 7-22 Notowania, o :00 i :30 mapa na 2 min (od 1.12 do 6.01 F5 zamiast mapy, tylko w dzień), 22:00-22:30 niebo, potem cykl 40 min (Układ 5, mapa 15, niebo 5, mapa 15). Plan nie rozróżnia dni roboczych i weekendu: `LocalTime::weekday` istnieje, ale scheduler go nie czyta.
- **Na tablicy domyślnie działa co innego:** `Schedule::onlyQuotes` jest w rdzeniu `false`, ale firmware ustawia `true` (`firmware/src/wspolne/pamiec.cpp`, klucz `tylkonot`, domyślnie 1). Czyli dziś plan to **same Notowania całą dobę**, w nocy przyciemnione. Pełny plan wraca po odznaczeniu "Pokazuj tylko Notowania" w portalu.
- `onlyMandelbrot` (hobby) ma pierwszeństwo nad `onlyQuotes` i nad pełnym planem.
- Nad planem stoi `resolve` w `core/remote.cpp` (kolejność z kodu `pilot2`): nadpisanie ekranu (`screenSet`, `shown.manual`), pokaz, **wybór z czasem** (`timedChoice`, kafel 15 min, 1 h, 3 h, tylko w pamięci, po czasie znika), **wybór na stałe** (`choice`, zapis w NVS), dopiero plan. Czas wyboru z czasem upływa także wtedy, gdy ekran stał się niedostępny; wtedy wraca wybór na stałe albo plan. Plan jest więc zawsze "pod spodem" i czeka.
- Jasność: `Segment::night` wybiera jasność dzienną albo nocną (domyślnie jasność według Słońca, `sunBrightness`). Edytor nie zmienia jasności.

Domyślny plan edytora = to, co jest dziś: brak własnego planu, tablica działa jak teraz (`onlyQuotes`). W edytorze wygląda to jak jeden przedział Notowania 00:00-24:00 w obu zakładkach.

## Co pokazuje makieta

Sekcja zwijana "Plan doby" w pilocie (po sekcji Ekrany). Od góry:

1. Plakietki: "Plan domyślny" albo "Plan własny"; "Niezapisane zmiany".
2. Blok "Teraz" z czterema wierszami: **Na tablicy** (to, co faktycznie widać, razem z nadpisaniem z pilota), **Plan: teraz**, **Plan: za godzinę**, **Następna zmiana** (ekran i godzina). Przy niezapisanych zmianach dochodzą dwa wiersze "Po zapisie" (teraz i za godzinę). Nad sekcją, w banerze Ekranów, jedno zdanie: co jest na tablicy i co pokazałby plan.
3. Dwie zakładki: **Dni robocze (pon-pt)** i **Weekend (sob-nd)**. Podpowiedź, która obowiązuje dziś i co będzie o północy.
4. **Oś doby** 0-24 z kolorowymi przedziałami (nazwa skrócona w środku), znacznikiem "teraz" i kreskami okienek mapy pod osią.
5. **Lista przedziałów** (godziny od-do, czas trwania, "przez północ", ekran, uwagi, Zmień, Usuń).
6. **Dodaj przedział** i **Skopiuj do weekendu / z dni roboczych**.
7. **Formularz przedziału**: "Cała doba", Od i Do (godzina i minuta co 15 min), kafle ekranów **z tej samej tabeli co wybór ekranów** (17 wierszy `core/screen_choice`, grupy Rynki, Świat i niebo, Inne; wzornika diod w tabeli nie ma, F8 jest tylko na czas, więc w planie zawsze w "Niedostępne" z powodem "tylko na czas z pilota"; niedostępne w zwiniętym "Niedostępne (N)" z powodem jak w `docs/17_pilot_uklad.md`), pole "Mapa w okienkach" (tylko przy Notowaniach), podgląd skutku ("Po wstawieniu: ...", "Zmieni się: ..."), błąd na czerwono.
8. **Święta**: przełącznik "F5 zamiast mapy w okienkach 1.12-6.01" (dziś zachowanie wbudowane w rdzeń).
9. **Zapisz na tablicy**, Cofnij zmiany, **Przywróć domyślny** (dwa dotknięcia, żeby nie skasować przypadkiem), rozmiar zapisu w bajtach.
10. Zwinięte: **Gotowe wzory** (jak dziś; przykład właściciela; pełny plan z dokumentacji) i **Co ma pierwszeństwo na tablicy** (pięć poziomów: ekran z czasem, pokaz, wybór na stałe, plan własny, "tylko Notowania"; podświetla aktualny).

### Jak edycja gwarantuje brak luk i nakładek

Plan to **jedna zamknięta doba** (od 00:00 do 24:00), każdy kwadrans ma dokładnie jeden ekran. Dlatego nie da się zrobić luki ani nakładki. Dodanie przedziału "maluje" wybrany zakres i skraca albo zastępuje sąsiadów; formularz wprost mówi co ("Zmieni się: 07:00 - 22:00 NOTOWANIA: zostanie 10 h z 15 h"). Sąsiednie przedziały z tym samym ekranem łączą się same. Usunięcie przedziału oddaje jego czas poprzedniemu. Błędy, które użytkownik widzi (czerwony komunikat, przycisk wyszarzony, plan się nie zmienia):

- początek równy końcowi ("Początek i koniec są takie same. Podaj inny koniec albo zaznacz Cała doba"),
- więcej niż 12 przedziałów w jednym rodzaju dnia ("Wyszłoby 13, a najwyżej 12. Usuń któryś albo połącz sąsiednie"),
- usunięcie jedynego przedziału (przycisk wyszarzony, wyjaśnienie pod listą).

Ekranu niedostępnego (np. HEAT przy wyłączonych heat mapach; F8 jako `timedOnly`) nie da się wybrać. Gdy ekran zapisany w planie straci dostępność później (brak pliku z danymi), tablica pokazuje NOTOWANIA, jak `validateChoice` przy wyborze na stałe, a wiersz listy ma ostrzeżenie.

### Przedział przez północ

22-7 to jeden przedział w interfejsie ("22:00 - 07:00, 9 h, przez północ"), na osi dwa kawałki. Technicznie każda zakładka to pełna doba, więc "22-7" znaczy: dnia X 22:00-24:00 i dnia X 00:00-07:00 (z planu tego dnia). **O północy obowiązuje plan następnego dnia**: z piątku na sobotę tablica przechodzi z końcówki planu dni roboczych na początek planu weekendu (makieta pokazuje to w zrzucie "pilot"). Alternatywa (noc należy do dnia, w którym się zaczęła) w pytaniach.

## Model danych i zapis w NVS

- Dwie listy (dni robocze, weekend), każda to cykl przedziałów pokrywający dobę. Siatka 15 minut (96 kwadransów). Przedział: początek (0-95), ekran, flagi. Koniec przedziału to początek następnego (ostatni kończy się na początku pierwszego, więc przedział przez północ nie wymaga osobnego zapisu).
- **Maksymalnie 12 przedziałów na rodzaj dnia** (24 łącznie). Przy siatce 15 minut i okienkach mapy co 30 minut więcej nie ma sensu, a lista na telefonie robi się długa.
- **Format (jeden wpis NVS typu blob, klucz `planu`):**

| Bajty | Pole |
|---|---|
| 1 | wersja formatu (1) |
| 1 | flagi globalne: bit 0 F5 zamiast mapy w sezonie |
| 1 | liczba przedziałów dni roboczych (1-12) |
| 1 | liczba przedziałów weekendu (1-12) |
| 3 x n | przedział: początek (kwadrans 0-95), kod ekranu, flagi (bit 0: okienka mapy) |
| 2 | CRC16 całości |

Rozmiar: 6 B + 3 B na przedział, od 12 B (po jednym przedziale) do **78 B** (24 przedziały). Przykład właściciela (3 + 2 przedziały) to 21 B. Brak klucza = plan domyślny (0 B), więc "Przywróć domyślny" to skasowanie klucza. Blob w NVS zajmuje (długość / 32 zaokrąglone w górę) + 1 wpis po 32 B: 78 B to 4 wpisy (128 B) z partycji NVS 64 KB (`firmware/partycje.csv`). Zapis nie przesuwa istniejących kluczy (`wybor`, `tylkonot`, ...).
- **Kod ekranu:** numer wiersza tabeli `screen_choice` (dziś 17 wierszy, `kChoiceEntries`; reguła z `docs/17_pilot_uklad.md`: nowe wiersze tylko na końcu, numery stałe). Zapis bloba pilnuje, że wiersz `timedOnly` (F8) i niezaprogramowany (RYSOWANIE) nie trafia do planu; `sanitized` odrzuca taki plan. Notowania w planie to `Screen::kDay`, nie "brak wyboru". Kody specjalne: CYKL NOCNY (wzór planu, nie ekran). Alternatywą jest zapis identyfikatora tekstowego jak `pinnedChoiceText`, ale przy 24 przedziałach to ok. 400 B zamiast 78 B; rekomendacja: numer z tabelą testującą stałość.
- Zapis po CRC i walidacji: uszkodzony albo nieznany blob daje plan domyślny (jak dziś uszkodzony `wybor` daje brak wyboru), nigdy zawieszenie ani pusty ekran.

## Jak rdzeń czyta plan użytkownika

Zmieniają się (po akceptacji):

- `core/settings.h`: w `Schedule` nowy wpis `UserPlan` (po wartości, ok. 80 B: tablice stałej długości, bez alokacji): `bool enabled`, `uint8_t count[2]`, `Entry entries[2][12]`, `bool holidayF5`. `Settings` jest kopiowane (`withRemote`), 80 B to nic; wskaźnik zostawiłby pytanie o czas życia.
- `core/settings.cpp` `sanitized`: sprawdza liczbę przedziałów, początki rosnące, kody ekranów z zakresu (zły plan: `enabled=false`).
- `core/scheduler.cpp` `segmentAt`: kolejność: `onlyMandelbrot`, potem **plan użytkownika (jeśli `enabled`)**, potem `onlyQuotes`, potem pełny plan wbudowany. Nowa funkcja wewnętrzna wybiera rodzaj dnia z `toWarsaw(utcMs).weekday` (0-4 roboczy, 5-6 weekend), znajduje przedział i zwraca `Segment`. Dwa wzory przedziałów zachowują dziś używane funkcje: `daytime` (Notowania z okienkami mapy) dostaje granice przedziału zamiast `dayStartMin` i `nightStartMin`, a `nighttime` (cykl nocny) liczy fazę od początku przedziału. Pozostałe ekrany to jeden odcinek na cały przedział.
- `Segment::night` (jasność): odcinki są dodatkowo cięte na `dayStartMin` i `nightStartMin`, żeby jasność dzienna i nocna nadal zmieniała się o 7:00 i 22:00 (domyślnie rządzi Słońce, więc wpływ zwykle żaden). Ciecie zmienia `startMs` odcinka, od którego liczą się animacje (zoom Mandelbrota, sanie F5) i wygaszenie `fadeMs`: do rozstrzygnięcia przy kodzie (patrz Niesprawdzone).
- `daySegments` bez zmian (korzysta z `segmentAt`). `core/remote.cpp`: nic, `resolve` wywołuje `segmentAt`, więc plan zostaje pod nadpisaniem, wyborem i pokazem.
- Rdzeń zostaje niezależny od sprzętu; firmware tylko wczytuje blob do `Settings` w `loadConfig` i zapisuje w `saveConfig` (`firmware/src/wspolne/pamiec.cpp`) razem z walidacją `sanitized`.
- Ekran niedostępny w planie (heat bez danych, WIG20 bez pliku): `segmentAt` nie zna danych, więc ekran zamienia `resolve` (jak dla wyboru na stałe, `choiceStatus`) na `Screen::kDay`. To mała zmiana w `resolve`.

### Wpływ na testy i golden

- **Golden:** brak. Wzorce liczone są dla `Schedule` domyślnego rdzenia (`onlyQuotes=false`, `UserPlan` wyłączony), więc ścieżka planu wbudowanego się nie zmienia. Do sprawdzenia po zmianie: `tools/golden/generuj.py --sprawdz`.
- `tests/test_plan.cpp`: zostaje bez zmian (plan wbudowany), dochodzą testy planu użytkownika: pokrycie doby bez dziur dla losowych planów, przedział przez północ, rodzaj dnia (pn-pt, sb-nd, przejście pt/sb i nd/pn o północy), okienka mapy w zadanym przedziale (jak w `dzien_z_mapa_co_pol_godziny`), cykl nocny od początku przedziału, F5 w sezonie i poza nim, zły plan daje domyślny, plan odtwarzający pełny plan wbudowany daje identyczne odcinki jak `segmentAt` bez planu (test równoważności: 14 dób).
- `tests/test_wytrzymalosc.cpp`: test 14-dobowy (`runWindow` w oknach 25.12 i 22.03.2027, `expectedPlanScreen`) ma niezależne wyliczenie planu wbudowanego i asercję "7-22 tylko Notowania, mapa albo F5". Zostają bez zmian, a **dochodzi trzeci przebieg z planem użytkownika** (np. przykład właściciela i weekend inny niż robocze) z własnym `expectedPlanScreen` dla planu. Test `wytrzymalosc_doby_ze_zmiana_czasu_maja_ciagly_plan` dostaje dodatkowy plan z granicą między 02:00 a 03:00 (doby 23 h i 25 h), asercje o ciągłości i sumie godzin już są.
- `tests/test_firmware.cpp`: zapis i odczyt bloba (CRC, uszkodzony, wersja nieznana). `tests/pilot_js`: test tabeli kodów ekranów (zgodność z `screen_choice`) i budowy polecenia.

## Strefa czasowa i zmiana czasu

- Plan jest w **czasie lokalnym Warszawy** (jak cały plan dziś: `toWarsaw`, `fromWarsaw` w `core/civil_time`). Tablica trzyma UTC z NTP; reguły czasu letniego są w rdzeniu, nie w ustawieniach systemu.
- Granice przedziałów wylicza się jako chwile (`fromWarsaw`) dla danej doby lokalnej i szuka się po **chwili**, a nie po godzinie na zegarze. Dzięki temu:
  - **marzec (doba 23 h, 02:00 przeskakuje na 03:00):** granica o 02:30 (godzina nie istnieje) wypada o 03:30 czasu letniego (tak liczy `fromWarsaw`), przedział się wydłuża, bez luki;
  - **październik (doba 25 h, godzina 02:00-03:00 dwa razy):** granica w tej godzinie dotyczy pierwszego wystąpienia; powtórzona godzina należy do przedziału, który zaczął się przy pierwszym wystąpieniu granicy, więc plan nie "cofa się" ani nie powtarza ekranów;
  - przedział przez północ w nocy zmiany czasu trwa 8 h albo 10 h rzeczywistego czasu, cykl nocny liczy się od upływającego czasu (jak dziś w `nighttime`), nie od zegara.
- Rodzaj dnia: data lokalna chwili. Polskie święta państwowe w środku tygodnia liczą się jako dni robocze (kalendarza świąt w rdzeniu nie ma; pytanie).
- Test na komputerze: dobry z istniejącego zestawu `wytrzymalosc_doby_ze_zmiana_czasu...` rozszerzony o plan użytkownika (powyżej). Na tablicy niesprawdzone.

## Polecenia pilota i rozmiar stanu

- **Plan w `/api/stan` czy osobno.** Bufor stanu to na gałęzi `pilot2` stałe 20 KB (`kStatusJsonCapacity` = 20480; `docs/11_odpornosc.md` opisuje jeszcze 16 KB i największą odpowiedź 12 798 B z 5.12, bez nowych pól). Plan (do ok. 1,2 KB) technicznie by się zmieścił, ale rekomenduję **osobny endpoint**: stan strona pobiera co chwilę i do każdego zapytania budowałby oba plany, a plan zmienia się raz na tygodnie; tylko plan potrzebuje podglądu szkicu (POST), więc i tak ma własne polecenie; i nie zabiera zapasu bufora, który Diagnostyka zjada wierszami. Zmienia się to bez kosztu, jeśli właściciel woli jedno miejsce. Plan jako osobna, mała odpowiedź:
  - `GET /api/plan`: oba plany (do ok. 1 KB: 24 przedziały po ok. 25 B tekstu), znacznik własny/domyślny, **wynik obliczony przez rdzeń**: ekran teraz i za godzinę, początek i koniec odcinka, następna zmiana. ~1,2 KB, wysyłka kawałkami jak inne odpowiedzi.
  - `POST` polecenia `plan` z ciałem JSON (do ok. 1 KB, limit sprawdzany po stronie tablicy): tablica waliduje `sanitized`, zapisuje do NVS tylko po przejściu walidacji i odpowiada tym samym kształtem co `GET`. Błąd walidacji: kod i tekst po polsku (te trzy komunikaty z makiety).
  - Polecenie `plan-podglad`: to samo bez zapisu (wynik "Po zapisie" w makiecie liczy rdzeń, nie JS). Rzadko wołane (po dotknięciu Wstaw przedział, najwyżej raz na sekundę).
  - Polecenie `plan-domyslny`: kasuje klucz `planu`.
- W `/api/stan` dochodzą tylko dwa pola: `planWlasny` (0/1) i `planZmiana` (numer wersji zapisu, żeby strona wiedziała, że ma pobrać `/api/plan` ponownie): kilkanaście bajtów, bez ryzyka dla limitu 20 KB.
- Pilot (strona) trzyma szkic planu i rysuje oś i listę z tego, co użytkownik wpisał; "Teraz" i "Za godzinę" zawsze z odpowiedzi rdzenia.
- Zapis do flash tylko po "Zapisz na tablicy" (jeden zapis bloba), nigdy w trakcie edycji. NVS zużywa się od zapisów: właściciel nie zapisuje planu setki razy dziennie, a jeden blob ma ok. 4 wpisy.
- Parowanie PIN-em, limity zapytań i kolejka poleceń bez zmian.

## Pamięć

- Pamięć wewnętrzna: plan w `Settings` to ok. 80 B w stałym obiekcie (bez alokacji w pętli), zapis NVS rzędu 128 B we flashu, nie w RAM. Odpowiedź `GET /api/plan` idzie ze stałego bufora w PSRAM jak inne odpowiedzi (kawałkami po 1 KB). Koszt w pamięci wewnętrznej: **~0** (kilkadziesiąt bajtów stałego stanu), więc zasada "najmniejsza wolna co najmniej 33 KB" nie ucierpi. **Niesprawdzone na sprzęcie**; test 100 zapytań stanu trzeba powtórzyć z nowym endpointem.
- Strona pilota rośnie (formularz, oś): kilka KB w JS i CSS we flash (`tools/zasoby/pilot.py`), bez wpływu na RAM tablicy.

## Relacja do C10 (`docs/pilot2/ocena.md`)

C10 brzmi: "Harmonogram ekranów: włączanie ekranów i godzin, F5 święta włącz/wyłącz", z oceną ok. 50 B w NVS i ryzykiem średnim (dotyka `core/scheduler` i testów 14-dobowych).

**Edytor zastępuje C10**, nie dubluje go, i obejmuje:

- godziny i ekrany: tak (przedziały z wyborem ekranu, osobno dni robocze i weekend; C10 w ocenie rozdzielenia dni nie miał),
- "włączanie i wyłączanie ekranów" w sensie "ten ekran nie występuje w planie": tak, bo plan wylicza ekrany, które są w przedziałach (ekran, którego nie ma w żadnym przedziale, nie występuje). Osobnej listy przełączników "ekran X w planie: tak/nie" nie ma i nie jest potrzebna,
- F5 święta włącz/wyłącz: przełącznik "F5 zamiast mapy w okienkach" w sekcji Święta oraz możliwość ustawienia ekranu świątecznego jako przedziału (poza sezonem pokaże Notowania),
- rozmiar: 12-78 B zamiast ok. 50 B (siatka dokładniejsza, dwa rodzaje dni).

Ryzyko C10 zostaje: zmiana `core/scheduler` i testów 14-dobowych (opisane wyżej, razem z planem testów). Kolejność w `docs/pilot2/ocena.md`: C10 w tym samym miejscu (po C5 i C6), na końcu C2. Edytor nie zmienia kolejności; wymaga tylko akceptacji makiety.

## Decyzje właściciela 6.12.2026

Makieta (`docs/makiety/pilot_plan_doby.html`, commit e202c0e) zaakceptowana. Odpowiedzi na pytania z następnej sekcji (numery te same). Makieta zgadza się ze wszystkimi odpowiedziami, więc **nie zmieniła się**.

1. Domyślnie same Notowania (jak dziś). Plan własny włącza się po pierwszym zapisie.
2. Plan własny ma pierwszeństwo nad "tylko Notowania" z portalu. "Tylko Mandelbrot" zostaje ponad planem.
3. Doba kalendarzowa: o północy obowiązuje plan następnego dnia (z piątku na sobotę plan weekendu).
4. Święta w środku tygodnia: bez kalendarza świąt, liczą się jak dni robocze.
5. F5 jako przedział poza sezonem 1.12-6.01 pokazuje Notowania.
6. W planie mogą być WIG20, MAG 7, kalendarz i heat; przy braku danych tablica wraca do Notowań. F8 i wzornik diod poza planem.
7. Siatka 15 minut.
8. 12 przedziałów na rodzaj dnia.
9. Okienka mapy tylko przy Notowaniach (2 min co 30), jak w makiecie.
10. Cykl nocny jako gotowy wzór (bez układania kroków).
11. Jasność nie jest w planie: dalej według Słońca i godzin, osobno.
12. "Wróć do planu doby" bez zmian (kasuje nadpisanie, pokaz, wybór z czasem i wybór na stałe).

Plan idzie pod **osobnym endpointem** (`GET /api/plan`, polecenia `plan`, `plan-podglad`, `plan-domyslny`); do `/api/stan` tylko pola `planWlasny` i `planZmiana`.

**Rozmiar zapisu NVS:** jeden blob, klucz `planu`: 6 B + 3 B na przedział, czyli 12 B (po jednym przedziale na rodzaj dnia) do **78 B** (2 x 12). Przykład z makiety (3 + 2 przedziały): 21 B. Brak klucza (plan domyślny): 0 B. We flashu blob zajmuje ok. 4 wpisy NVS po 32 B (128 B z partycji 64 KB `firmware/partycje.csv`).

**Koszt pamięci:** pamięć wewnętrzna ok. 0 (stała struktura `UserPlan` ok. 80 B w `Settings`, bez alokacji w pętli, odpowiedź `GET /api/plan` ze stałego bufora w PSRAM, kawałkami po 1 KB); flash: kilka KB strony pilota i kilkadziesiąt linii rdzenia. Niesprawdzone na sprzęcie.

**Kod:** jeszcze nie. Rdzeń, firmware i pilot dopiero po skończeniu drugiej sieci WiFi i makiety rysowania, na osobne polecenie.

## Pytania do właściciela (odpowiedzi w sekcji wyżej)

1. Czy **domyślnie** zostaje "same Notowania całą dobę" (dziś), a własny plan włącza się dopiero po pierwszym zapisie? (rekomendacja: tak)
2. Czy plan własny ma **zastępować** ustawienie "Pokazuj tylko Notowania" z portalu (po zapisie planu własnego portal wygasza ten przełącznik), czy oba mają współistnieć? Rekomendacja: plan własny ma pierwszeństwo nad "tylko Notowania"; "tylko Mandelbrot" zostaje ponad planem.
3. Czy **noc należy do dnia, w którym się zaczęła** (piątek 22:00 do soboty 7:00 według planu pn-pt), czy każda doba kalendarzowa ma swój plan (rekomendacja: kalendarzowa, prostsza i zgodna ze zmianą czasu)? Makieta pokazuje wersję kalendarzową.
4. Czy **polskie święta w środku tygodnia** (np. Boże Ciało) mają być weekendem? Dziś rdzeń nie ma kalendarza świąt. (rekomendacja: nie, bez kalendarza)
5. Czy **F5 jako przedział planu** ma poza sezonem pokazywać Notowania (rekomendacja), czy F5 mimo to (`docs/17_pilot_uklad.md`, pytanie 3)?
6. Czy dopuszczamy w planie **WIG20, MAG 7, kalendarz, heat** (rekomendacja: tak, z powrotem do Notowań, gdy brak danych)? **F8 (samoloty) w planie odpada**: w kodzie ma `timedOnly` (stałe odpytywanie adsb.fi), więc plan go nie dostaje, tak jak wybór na stałe. Wzornika diod nie ma w tabeli wyboru, więc w planie też nie.
7. Czy siatka co **15 minut** wystarczy (rekomendacja), czy co 5?
8. Czy **12 przedziałów** na rodzaj dnia wystarczy?
9. Czy okienka mapy mają być opcją tylko przy Notowaniach (jak w makiecie, 2 min co 30), czy z możliwością zmiany długości i częstotliwości (nowe ustawienia, więcej bajtów)?
10. Czy "Cykl nocny" jako gotowy wzór (niebo 30 min, potem Układ, mapa, niebo, mapa) wystarcza, czy chcesz układać kroki cyklu sam?
11. Czy jasność też ma mieć osobne ustawienia w planie? Dziś plan tylko wybiera ekrany, a jasność idzie za Słońcem lub godzinami 7 i 22 (edytor jej nie rusza).
12. "Wróć do planu doby" kasuje dziś nadpisanie, pokaz, wybór z czasem i wybór na stałe; makieta bez zmian. Czy tak zostaje?

## Wdrożenie (6.12.2026)

- Rdzeń: `Schedule::plan` (`UserPlan` w `core/settings.h`), odcinki planu w `core/scheduler.cpp` (`userSegment`; pierwszeństwo: `onlyMandelbrot`, plan własny, `onlyQuotes`, plan wbudowany), sprawdzanie i podgląd w `core/user_plan.*`, brak danych zamienia na NOTOWANIA `resolve` w `core/remote.cpp` (`Segment::choice`, `Shown::planBoard`, `planCalendarView`, `applyPlanView`). `sanitized` odrzuca cały zły plan (wraca domyślny).
- Zapis: `firmware/logika/plan_zapis.*` (ładunek, blob z CRC16 CCITT-FALSE, szesnastkowa treść polecenia, JSON), blob "planu" w NVS (`firmware/src/wspolne/pamiec.cpp`), brak klucza to plan domyślny. Rozmiar 12 do 78 B (plan 12 + 12 przedziałów: 78 B, treść polecenia 152 znaki).
- Serwer: `GET /api/plan`, `POST /api/plan` (zapis, najwyżej co 2 s), `POST /api/plan/podglad` (szkic bez zapisu), `POST /api/plan/domyslny`, `/plan.js`. Ładunek w treści, bo polecenie "plan" w `/api/polecenie` to od dawna "wróć do planu". Stałe bufory: odpowiedź 2 KB, treść do 256 B, ładunek na stosie. Do `/api/stan` doszły tylko `planWlasny` i `planZmiana` (+8 B).
- Strona: `firmware/pilot/plan.js`, sekcja "Plan doby" w `index.html`, style w `pilot.css`. Strona niczego nie liczy: "Teraz", "Za godzinę", "Następna zmiana" i "Po zapisie" przychodzą z tablicy. Wyjątek od listy z zadania: **Mandelbrot jest dozwolony w planie** (jest w zaakceptowanej makiecie).
- Jasność nie zależy od planu własnego (`Segment::night` według godzin dnia i nocy z ustawień); odcinki planu są cięte na 7:00 i 22:00.
- Testy: `tests/test_plan_uzytkownika.cpp` (przedziały, północ, święto, F5 poza sezonem, brak danych, okienka, pierwszeństwo, doby 23 h i 25 h, równoważność z planem wbudowanym co minutę przez 16 dób, walidacja, kodek, JSON), `tests/test_wytrzymalosc.cpp` (3 okna po 14 dób z planem użytkownika; 500 zapytań i poleceń planu bez alokacji; największy stan z nowymi polami), `tests/pilot_js/plan.test.js`. Liczby z testów wypisuje `tools/testy.py` ("plan, 500 zapytan i 500 polecen", "najwiekszy stan").

## Niesprawdzone

- Kompilacja `main.cpp` i `pilot_serwer.cpp` (ESP-IDF) tylko w CI; na komputerze skompilowany i przetestowany jest rdzeń i logika. Zapis w NVS, serwer, restart z planem i działanie na tablicy: sprzęt, nieuruchomione.
- Partycja NVS ma 64 KB (`firmware/partycje.csv`); nie sprawdzałem, ile z niej jest zajęte dziś ani ile wpisów zużywają istniejące klucze.
- Bufor stanu 20 KB odczytany z kodu `pilot2` (`firmware/logika/pilot.h`); nie sprawdzałem, ile z niego zajmuje największa odpowiedź po ostatnich zmianach (`docs/11_odpornosc.md` ma liczby sprzed zmian).
- Zachowanie granic przedziałów przy zmianie czasu opisałem z reguł `fromWarsaw` i istniejących testów dób 23 h i 25 h; test z planem użytkownika dopiero do napisania.
- Ciecie odcinków na 7:00 i 22:00 dla `Segment::night` ma skutki uboczne (reset animacji ekranu, `fadeMs` na granicy). Do sprawdzenia w symulatorze przy kodzie; alternatywą jest osobna flaga jasności w przedziale.
- Faza cyklu nocnego w przedziale przez północ, gdy sąsiednie doby mają różne plany: faza zaczyna się od początku przedziału w tym planie, może więc nie być ciągła o północy z piątku na sobotę.
- Makieta sprawdzona tylko w Edge (okno 390 px, tryb headless). Prawdziwy iPhone z Safari: dotyk, selecty godzin, `:focus-visible`: niesprawdzone.
- Zrzuty robione przez ramkę 390 px w Edge, bo okno headless ma minimalną szerokość większą niż 390 px.
- Czytelność osi doby przy bardzo krótkich przedziałach (poniżej 2,5 h napis jest ukryty, nazwa jest na liście).
