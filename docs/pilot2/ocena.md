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

## C11 Rysowanie (5.12.2026, nowe)

Ekran-płótno 128 x 64 w pilocie (powiększone, palec i mysz), podgląd na tablicy na żywo, narzędzia: pędzel 1-5 diod, gumka, pipeta, wypełnianie, linia, prostokąt, koło, napis czcionkami F3 i F5, pełna paleta z suwakiem jasności, zdjęcie z telefonu (skalowane do 128 x 64 z ditheringiem), cofnij i ponów (min. 50 kroków), rysowanie na czarnym tle albo na wierzchu bieżącego ekranu, galeria do 16 rysunków. Makieta: sekcja trzeciego telefonu w `makieta.html` (do akceptacji jak reszta, kod dopiero po niej).

| Element | Pamięć | Prąd | Ryzyko |
|---|---|---|---|
| Bufor rysunku na tablicy | 128 x 64 x 3 = 24 576 B w PSRAM (jeden) | liczony istniejącym ogranicznikiem (`limitedBrightness`, 3,5 A) dla każdej klatki; biel pełnoekranowa jest przyciemniana jak zawsze | mały |
| Paczki zmienionych diod co ok. 100 ms | strona wysyła tylko zmienione prostokąty (pozycja, szerokość, kolory), odbiór strumieniem do bufora w PSRAM, bez nowych małych bloków w pamięci wewnętrznej (zasada Pilota 2.0) | 0 | średni: ruch w sieci lokalnej, jeden klient; limit paczki, żeby długa linia nie zablokowała pętli klatki |
| Cofnij/ponów (50+ kroków), narzędzia, napisy, zdjęcie | po stronie telefonu, nic w pamięci tablicy | 0 | małe; zdjęcie skalowane i dithering w przeglądarce |
| Napis czcionkami F3/F5 | rysowany w telefonie z tych samych map bitowych co rdzeń (`core/fonts`); bez polskich znaków jak wszędzie | 0 | mały: czcionki trzeba udostępnić stronie pilota (rozmiar do sprawdzenia, kilka KB) |
| Rysowanie na wierzchu bieżącego ekranu | nakładka: bufor rysunku + maska (8192 bity = 1 KB) w PSRAM | 0 | średni: dotyka potoku renderu (po `renderScreen`, przed ogranicznikiem prądu) |
| Galeria 16 rysunków | LittleFS: partycja 1,44 MB; surowy rysunek 24 576 B, 16 razy to 393 KB, więc mieści się nawet bez kompresji; kompresja (paleta + RLE) zwykle zmniejsza kilkukrotnie (nie zmierzone) | 0 | średni: zapis do flash tylko na żądanie (Zapisz), nigdy w trakcie rysowania; wpis na liście w NVS ok. 20 B na rysunek |
| Rysunek jako ekran i w harmonogramie | nowy ekran w rdzeniu (`Screen::kRysunek`), wybór rysunku w ustawieniach (kilka B), wymaga ładowania rysunku z flash do bufora w PSRAM przy wejściu na ekran | 0 | średni: dotyka `core/scheduler` i testów 14-dobowych (jak C10) |

Ocena pamięci wewnętrznej: bufory w PSRAM, żadnych stałych alokacji w wewnętrznej poza stanem (kilkadziesiąt bajtów). Chwilowo przy odbiorze paczki bufor kawałka w stosie zadania pilota (zapas wolnego stosu pilota 6 KB z odczytu 748fafc). Cel ten sam: najmniejsza wolna wewnętrzna co najmniej 33 KB, test przed i po 100 paczkach: różnica 0 KB.

Kolejność: po C1 (podgląd), bo korzysta z tej samej drogi do tablicy i z tego samego strumieniowania; pełna kolejność jest w sekcji C12. C11 to największa pozycja z nowych (ekran w rdzeniu, galeria we flash, strona z płótnem), więc najpierw dokumentacja i akceptacja makiety.

## C12 Suwak jasności z blokadą prądu (5.12.2026, nowe)

Suwak 0-100 % w pilocie, zmiana na tablicy od razu, obok szacowany prąd (A i W z modelu `core/power_estimate`) dla bieżącego ekranu.

- **Twarda blokada (nie do wyłączenia z pilota):** szacowany prąd paneli nigdy powyżej 4,0 A (bezpiecznik 5 A, zasilacz 10 A), niezależnie od suwaka, ekranu, rysunku (C11) i ustawień. Stała w rdzeniu (`kHardCurrentLimitAmps = 4.0`), poza poleceniami i ustawieniami pilota; `limitedBrightness` bierze mniejszą z wartości: limit z ustawień (dziś 3,5 A, decyzja z 29.11.2026) i 4,0 A. Pilot pokazuje "ograniczone do X% (limit prądu)", gdy ogranicznik przyciemnia klatkę. Domyślny limit 3,5 A zostaje: 4,0 A to sufit, którego nic nie przekracza, a nie nowa wartość domyślna.
- **Miękka blokada:** suwak powyżej 70 % zatrzymuje się; dalej wymaga świadomego "odblokuj wyższą jasność". Odblokowanie wygasa po restarcie albo po 1 h (stan w RAM, jak reszta nadpisań).
- **Nadpisanie planu:** jasność z suwaka zastępuje jasność według Słońca albo plan godzinowy do "Wróć do teraz i planu" (ten sam mechanizm co A; automatyczny powrót po 1 h).
- **Test (w `tests/`):** biały pełny ekran i jasny rysunek przy 100 % nie przekraczają 4,0 A w modelu, także przy próbie obejścia poleceniem z pilota i przy skalibrowanym modelu.

Czego to NIE gwarantuje: blokada działa na SZACUNKU (`PowerModel`: 0,8 A pusty i 16 A pełna biel to wartości z docs/02_sprzet.md; pomiar 2.12.2026: 5,15 W czarny, 11,4 W szary). Rzeczywisty prąd trzeba zmierzyć watomierzem przy białym ekranie na 100 % i skalibrować model (`calibratedPower`), zanim uznamy 4,0 A za dotrzymane. Do czasu pomiaru to ograniczenie programowe oparte na modelu, nie zabezpieczenie sprzętowe; bezpiecznik 5 A zostaje ostatnią linią. Pamięć: kilka bajtów stanu, 0 buforów. Ryzyko: małe w kodzie, ale dotyka potoku jasności (kolejność: Słońce lub plan, suwak, ogranicznik 3,5 A, sufit 4,0 A) i wzorców jasności.

## Zasada przekrojowa: robotę robi telefon, tablica działa sama (5.12.2026)

1. **Strona statyczna.** HTML, JS i CSS pilota jako stały plik we flash, skompresowany gzip (budowany w `tools/zasoby/pilot.py`; dziś strona jest we flash bez kompresji i bez ETag), z nagłówkami `ETag` i `Cache-Control`, wysyłany raz (telefon trzyma w pamięci podręcznej). Płytka odpowiada tylko małymi JSON-ami (stan, Diagnostyka, polecenia), kawałkami i z buforów w PSRAM (test 100 zapytań, różnica 0 KB). Składanie widoków, maszyna czasu (przedziały i podpisy), rysowanie (C11) i wszystkie przeliczenia do wyświetlenia są w JS na telefonie. Rdzeń na tablicy liczy tylko to, co rysuje.
2. **Tablica działa w pełni sama.** Nic nie wymaga otwartego pilota ani telefonu: wszystkie ustawienia i harmonogram (C10, C5, C6, galeria C11) są zapisane na płytce (NVS lub LittleFS), nic nie trzeba ręcznie odpalać co jakiś czas. Nadpisania chwilowe (jasność, ekran, maszyna czasu) mają limit czasu i wracają do planu bez udziału strony. Po zamknięciu strony płytka sama zwalnia to, co pilot zajął: podgląd na żywo (C1) wyłącza się, gdy przez kilka sekund nie ma zapytań o klatkę, bufor rysunku (C11) wraca do galerii po zakończeniu sesji rysowania, gniazda zamykane z limitem bezczynności.
3. **Test (sprzęt):** 24 h pracy bez otwierania pilota, potem otwarcie pilota: wszystko działa, pamięć wewnętrzna jak przed (różnica w Diagnostyce "Pamięć co 10 minut" bliska zeru). Wcześniej w testach rdzenia: ekrany, plan i odświeżanie nie zależą od żywej sesji pilota.

Wpływ na kolejność: ta zasada obowiązuje od C1; C12 idzie zaraz po C8 i C4 (bezpieczeństwo prądu przed rysowaniem, które daje jasne obrazy). Nowa kolejność całości: A, C8, C4, C12, B, C1, C11, C9, C7, C3, C5, C6, C10, na końcu C2.

## Do ustalenia po akceptacji makiety

- Czy stan "ręczne sterowanie aktywne" ma też pokazywać mały znak na tablicy (nie ma w specyfikacji, więc bez, chyba że zdecydujesz).
- Cena kWh do szacunku zł/rok (wpisujesz w pilocie).
- Wygląd baneru alarmu cen i własnego napisu: szkic przed kodem.

## Stan wdrożenia (4.12.2026, gałąź firmware, nie na main)

- Makieta zaakceptowana z poprawkami (jeden rząd przewijania: wstecz, pauza, naprzód plus jeden wybór szybkości; dotychczasowe funkcje pod nowymi sekcjami): `makieta_pilot2.png` zaktualizowana.
- A zrobione w kodzie i testach (nie sprawdzone na sprzęcie): przełącznik "Jasność według Słońca" w pilocie (`kSunBrightness`, polecenie `slonce`, `Remote::sunMode`, stan `slonce` i `slonceTryb`), test `pilot_jasnosc_wedlug_slonca_przelacznik_i_powrot_do_planu`. Wyłączona: obowiązuje plan godzinowy. Przełączenie trwa do polecenia "Wróć do planu" (nie ma jeszcze automatycznego powrotu po 1 h: dojdzie razem z banerem "Wróć do teraz i planu" przy B).
- Kolejne: C8, C4, B, C1, C9, C7, C3, C5, C6, C10, na końcu C2. Na main dopiero po potwierdzeniu właściciela, że wersja 65346ff jest stabilna (0 restartów nadzoru, czas klatki OK).

### Stan po wydaniu dbb889e (5.12.2026, na main, na sprzęcie nieuruchomione)

Zrobione w kodzie i testach (`tests/test_pilot.cpp`, `tests/test_pilot2.cpp`, `tests/test_pilot_siec.cpp`, `tests/pilot_js/transport.test.js`):
- **A** przełącznik jasności według Słońca. **C8** kolory zmian (zielony i czerwony albo cyjan i pomarańcz, trwałe w NVS). **C4** wygaszanie na 15, 30 i 60 minut i tryb kino (5% przez 2 godziny). **C12** suwak jasności 0-100% z miękką blokadą 70% ("Odblokuj" na godzinę) i twardym sufitem 4,0 A (model prądu, nie pomiar: do potwierdzenia watomierzem).
- **B** maszyna czasu: data i godzina, skoki o miesiące i lata, bieg wstecz i naprzód w 6 tempach, powrót do "teraz" po godzinie bez poleceń, banner "Ręczne sterowanie" z czasem powrotu. Zapisane widoki (do 10) są w pamięci telefonu (localStorage), nie w NVS tablicy: odstępstwo od pierwotnego opisu, bo tablica ma działać sama i nie ma po co trzymać ustawień telefonu. **C1** strona nie pyta tablicy z ukrytej karty.
- **C9** pobór prądu: tablica liczy średni szacowany prąd od uruchomienia (próbka co 1 s), telefon pokazuje prąd teraz, kWh na dobę i zł na rok z ceną kWh wpisaną w telefonie (nic nie jest zgadywane). To model z kalibracją domyślną, do potwierdzenia watomierzem.
- **C7** pokaz wszystkich ekranów po 20 s przez godzinę (polecenie `pokaz`); ręczny wybór ekranu i "Wróć do planu" przerywają go.
- Strona pilota: kolejka poleceń jedno po drugim, ciche ponawianie błędów sieci (do 4 prób) i stan "Łączenie z tablicą...", jeden odczyt stanu po serii kliknięć. Serwer na esp_http_server (kilka połączeń naraz): `docs/11_odpornosc.md`.

Na gałęzi `pilot2`, jeszcze nie na main: **C3** (kraj przypięty w pierwszym wierszu rotacji na godzinę, pauza paska notowań, tempo 0,5x/1x/2x; polecenia `kraj`, `tasma`, `tasmatempo`). Czeka: C5, C6, C10, C11 (rysowanie, po akceptacji makiety), na końcu C2.

### Makiety C5, C6, C2 i zamknięcie C10 (6.12.2026, tylko dokumenty i makiety)

C5: `docs/20_c5_napis_odliczanie.md`, makieta `docs/makiety/pilot_napis_odliczanie.html`. C6: `docs/21_c6_alarmy_cen.md`, `docs/makiety/pilot_alarmy_cen.html`. C2: `docs/22_c2_aktualizacja_z_pilota.md`, `docs/makiety/pilot_aktualizacja.html`. C10 zamknięty przez edytor planu doby: `docs/23_c10_zalatwia_edytor_planu.md`. Pamięć nowych funkcji: C5 i C6 bez nowych buforów w PSRAM i ok. 0 pamięci wewnętrznej (stały stan ok. 110 B i ok. 200 B); C2 czasowo 4 KB bufora zapisu w pamięci wewnętrznej na czas aktualizacji. Kodu nie ma.
