# 18. Rysowanie z pilota (C11): makieta i decyzje do podjęcia

Stan 6.12.2026: **tylko makieta i opis, bez zmian w rdzeniu, firmware i stronie pilota.** Kod dopiero po akceptacji. Liczby pamięci i rozmiary plików są policzone na papierze albo w przeglądarce, nic nie jest zmierzone na tablicy (tablica nie jest jeszcze uruchomiona z tą funkcją, a cały pilot czeka na sprawdzenie na sprzęcie).

- Makieta strony: `docs/makiety/pilot_rysowanie.html` (jeden plik, bez zewnętrznych zasobów, nic nie łączy się z tablicą, nic nie zapisuje w telefonie). Styl i kolory jak `docs/makiety/pilot_uklad.html`. Otwórz na telefonie albo w oknie 390 px. Rysuje się naprawdę (palec lub mysz), cofanie, ponawianie, gumka, paleta, zapis i otwieranie rysunków w pamięci strony działają. Prąd liczy ten sam wzór co `core/power_estimate` (model 0,8 A pusty i 16 A pełna biel). Stan początkowy z adresu, do zrzutów: `#p=domek&show=1&t=15&fs=1&pp=1&g=1&j=100` (przykład, pokaz na tablicy, czas, pełny ekran, podgląd panelu, galeria, jasność).
- Zrzuty (390 px, skala 2): `docs/img/pilot_rysowanie_start.png` (całość, domek, pokaz na 15 min), `docs/img/pilot_rysowanie_pelny_ekran.png` (pełny ekran, obrócone płótno), `docs/img/pilot_rysowanie_prad.png` (pełna biel: ostrzeżenie, podgląd jak na tablicy), `docs/img/pilot_rysowanie_rysunki.png` (galeria 5 rysunków i Szkic).
- Ekran na panelu (przykłady policzone modelem rdzenia: gamma CIE, 6 i 8 bitów, dithering 4x4, ogranicznik 3,5 A): `docs/img/pilot_rysowanie_panel.png`. To symulacja, nie zdjęcie panelu.
- Poprzednia, szkicowa makieta C11 (sekcja w `docs/pilot2/makieta.html`) i ocena w `docs/pilot2/ocena.md` zostają jako historia. Ta wersja je zastępuje i jest zawężona do tego, o co prosiłeś: kolory, grubość 1-3, gumka, cofnij, wyczyść, zapis w pamięci plików. Dodatkowe narzędzia (wypełnianie, koło, prostokąt, napisy, zdjęcie, nakładka na bieżący ekran, pipeta) są poza zakresem, patrz pytanie 9.

## 1. Co jest w makiecie (strona pilota)

Wejście: kafel RYSOWANIE w grupie Inne (w tabeli wyboru wiersz `inne.rysowanie` już jest, dziś jako "w budowie"). Dotknięcie kafla zachowuje się jak każdy inny: pokazuje ekran na tablicy w wybranym trybie (Na stałe, 15 min, 1 h, 3 h) i otwiera sekcję.

- **Na tablicy:** baner stanu, przełącznik trybu czasu jak w liście Ekrany, przycisk "Pokaż rysunek na tablicy", po włączeniu "Wróć do planu doby" (ten sam przycisk i to samo znaczenie co w układzie pilota: kasuje wybór i nadpisania).
- **Płótno 128 x 64:** powiększone, z siatką diod (włączana, linie co 8 diod mocniejsze), odczyt współrzędnych diody i stanu ("niezapisane zmiany"), licznik paczek wysłanych do tablicy (w makiecie tylko liczony, nic nie wysyła).
- **Paleta:** 14 kolorów pod diody (czerwony, pomarańczowy, żółty, limonkowy, zielony, turkusowy, błękitny, niebieski, fioletowy, magenta, różowy, biały, szary, brązowy) plus własny kolor (systemowy wybierak). Pola 44 x 44 px.
- **Grubość 1, 2, 3 diody:** kwadraty 1x1, 2x2, 3x3 (na siatce diod kwadrat jest naturalny; kółko nie ma sensu przy 3 diodach). **Gumka:** przywraca czarne tło, grubość jak pędzla.
- **Cofnij i Ponów:** na całe pociągnięcie (od dotknięcia do uniesienia palca). Licznik "do cofnięcia: 8 z 50 (w pamięci tablicy ok. 16 KB z 256 KB)". Propozycja: **50 kroków i budżet 256 KB** (sekcja 4).
- **Wyczyść:** dwa dotknięcia ("Wyczyść", potem "Na pewno?" w ciągu 3 s), bez okna dialogowego przeglądarki. Wyczyszczenie też da się cofnąć. Przycisk jest tylko poza pełnym ekranem (mniej przypadkowych dotknięć).
- **Moje rysunki (zwijane):** lista do 16 zapisanych rysunków z miniaturą, nazwą (do 16 znaków), rozmiarem; Otwórz (przy niezapisanych zmianach pyta drugim dotknięciem), Na tablicę, Usuń (dwa dotknięcia). Zapis nowy albo nadpisanie wybranego. Pierwsza pozycja "Szkic" to jedna kopia zapisywana przez tablicę automatycznie (pytanie 4).
- **Prąd i jasność:** miernik z kreską limitu, szacunek prądu i jasność na tablicy, ostrzeżenie przy za jasnym rysunku, przełącznik "Podgląd jak na tablicy" (kolory przez model panelu z jasnością i limitem: biel przy pełnej jasności jest wtedy szara).
- **Pełny ekran** (przycisk "Pełny ekran"): płótno na całą stronę, pasek u góry (prąd, liczba kroków cofania, Obróć, Siatka, Zamknij), u dołu paleta (jeden rząd, przewijany w bok) i narzędzia (grubość 1-3, gumka, cofnij, ponów). **Obrót o 90 stopni** przy telefonie trzymanym pionowo: płótno 128 x 64 leży wzdłuż dłuższego boku ekranu i jest o ok. 40% większe (ok. 4 px na diodę zamiast 3). Przy telefonie poziomo bez obrotu. Obrót da się wyłączyć.

### Dotyk na iPhonie (Safari): co jest zrobione w makiecie

- `touch-action: none` na płótnie, zdarzenia wskaźnika (`pointerdown/move/up`, `setPointerCapture`, `getCoalescedEvents` dla gładkich linii przy szybkim ruchu), dodatkowo `preventDefault` na `touchstart/touchmove` (niepasywne) i na `gesturestart` (Safari potrafi mimo `touch-action` powiększać i przewijać), `user-select: none` i `-webkit-touch-callout: none` (bez lupy i menu przy długim dotyku).
- Pełny ekran: `body` zablokowane (`position: fixed`, `overflow: hidden`, `overscroll-behavior: none`), nakładka `100dvh` z marginesami `env(safe-area-inset-*)`, bo API pełnego ekranu na iPhonie nie działa dla elementów. Przewija się tylko pasek palety w bok.
- Cele dotyku min. 44 px, pola tekstowe 16 px (Safari nie powiększa strony przy fokusie), fokus tylko z klawiatury jak w układzie pilota.
- **Nie sprawdzone na prawdziwym iPhonie** (patrz sekcja 9). Sprawdziłem tylko Chrome w oknie 390 px, myszą. Tam, gdzie dotyk może się różnić (pasek adresu zjadający wysokość, gest "wstecz" z krawędzi ekranu przy rysowaniu przy samym brzegu, ignorowanie dłoni), to ryzyka, nie wyniki.

## 2. Jak tablica pokazuje rysunek i jak wraca

Ekran RYSOWANIE to **nowy ekran poza planem** (jak WIG20, MAG 7, kalendarz): `Screen::kDrawing` (`kScreenCount` 12 na 13), nie wchodzi do planu doby ani do pokazu wszystkich ekranów (pytanie 8).

| Tryb | Co pokazuje tablica | Po upływie czasu / po restarcie |
|---|---|---|
| 15 min, 1 h, 3 h (`wybor` z czasem, jak dziś dla innych kafli) | bieżące płótno z pamięci tablicy, także niezapisane, każde pociągnięcie widać od razu | po czasie tablica wraca do wyboru na stałe, a bez niego do planu doby (jak przy innych kaflach, `docs/17_pilot_uklad.md`). Po restarcie wybór na czas znika. |
| Na stałe | **tylko zapisany rysunek**; po restarcie tablica sama wczytuje go z pamięci plików (numer rysunku w NVS, 1 bajt) | wraca po restarcie. Niezapisanego rysunku nie da się wybrać na stałe (strona prosi o zapis). |

- **Plan doby:** wybór ekranu nadpisuje plan na ten sam sposób co inne kafle (`Shown::timed`, `expireRemote`, `kResume`). Zdarzenia planu (przejście dzień/noc, okno mapy) nie przerywają rysunku. Jasność z planu, z Słońca, suwaka i wygaszenia obowiązuje dalej: rysunek jest ciemniejszy w nocy jak każdy ekran. Planu doby ani `core/scheduler` nie zmieniamy poza dopisaniem ekranu do enum i wiersza tabeli (jak przy Mandelbrocie).
- **Kto widzi, że rysunek jest "żywy":** płótno (24 576 B w PSRAM) istnieje na tablicy od polecenia "start sesji" do końca sesji. Sesja kończy się, gdy przez 10 minut nie ma żadnego zapytania rysowania (strona zamknięta, telefon w kieszeni) albo na polecenie "zakończ". Wtedy, jeśli są niezapisane zmiany, tablica zapisuje je jako "Szkic" (pytanie 4) i zwalnia pamięć. To ta sama zasada co w `docs/pilot2/ocena.md`: nic nie wymaga otwartego pilota i tablica sama sprząta.
- **Rysunek na czas, strona zamknięta:** tablica pokazuje rysunek do końca czasu, potem wraca do planu. Płótno zostaje jeszcze 10 minut (można wrócić i poprawiać), potem Szkic.
- **Brak płótna przy wejściu na ekran** (np. po restarcie w trybie Na stałe): tablica wczytuje zapisany rysunek do bufora jednorazowo przy wejściu na ekran (odczyt pliku i dekodowanie strumieniowo, poza pętlą rysowania). Plik uszkodzony (suma kontrolna) albo brak: czarny ekran i kafel pokazuje "brak rysunku", wybór wraca do NOTOWAŃ jak przy utracie ekranu (`validateChoice`).
- **Zależność:** polecenie `wybor` z czasem i tabela 17 wierszy już są w rdzeniu (wdrożony układ pilota). Wiersz `inne.rysowanie` jest dziś `programmed=false`; po kodzie `true`, z nowym warunkiem dostępności (PSRAM wystarczy na płótno i kolejkę, patrz sekcja 4).

## 3. Prąd: ograniczenia

Zasada z `CLAUDE.md`: bez pełnoekranowej bieli na pełnej jasności. Rysowanie daje najjaśniejsze obrazy w całym projekcie (użytkownik sam wypełnia ekran), więc zasady nie ma co łagodzić.

- **Rysunek idzie tą samą drogą co każdy ekran:** `renderScreen` kopiuje płótno do klatki, potem `limitedBrightness` (limit z ustawień 3,5 A, twardy sufit `kHardCurrentLimitAmps` 4,0 A) wylicza jasność dla całej klatki. Nic nie omija ogranicznika, także suwak jasności z C12 i polecenia pilota. Test z `docs/pilot2/ocena.md` ("biały pełny ekran i jasny rysunek przy 100% nie przekraczają 4,0 A w modelu") rozszerzymy o rysunek z pamięci i o ścieżkę paczek.
- **Ogranicznik przyciemnia CAŁĄ klatkę równomiernie**, nie tylko białe miejsca. Dorysowanie jasnego kawałka ściemnia cały rysunek. Dla użytkownika to zaskakujące, więc strona: (1) ostrzega tekstem ("tablica przyciemni cały rysunek do X%") i miernikiem, (2) ma podgląd "jak na tablicy" (włącza się jednym dotknięciem), (3) podpowiada: ciemniejsze kolory, mniej wypełnienia.
- **Pulsowanie jasności podczas rysowania:** jasność po limicie zależy od średniej mocy całej klatki, więc rośnie i maleje z każdym pociągnięciem (zaokrąglenie w dół do 0,1%). Przy rysowaniu to akceptowalne (obraz i tak się zmienia), przy stojącym rysunku jasność jest stała. Ewentualne wygładzenie (zmiana jasności najwyżej o 1 punkt na klatkę) rozstrzygnąć na sprzęcie (pytanie 10).
- **Liczby z modelu** (jasność tablicy 60%, limit 3,5 A, 8 bitów; model, nie pomiar): domek 1,9 A, serce 2,0 A, tęcza 2,7 A, gradient 2,3 A (przy 6 bitach 2,3 A, różnica poniżej 1%); pełna biel przy 100%: 16,8 A żądane, **ograniczone do 16,8% jasności = 3,5 A** (`docs/img/pilot_rysowanie_panel.png`). Przy jasności 100% (suwak): domek 2,6 A, serce 2,8 A, gradient 3,3 A (bez ograniczenia), tęcza 3,9 A, ograniczona do 86,9%.
- **Co to jest i czego nie jest:** ograniczenie programowe oparte na modelu (`PowerModel`: 0,8 A pusty i 16 A pełna biel, `docs/02_sprzet.md`; pomiar 2.12.2026: 5,15 W czarny, 11,4 W szary). Nie jest zabezpieczeniem sprzętowym. Do pomiaru watomierzem przy białym ekranie na 100% (Etap 6, ten sam co dla C12) uznajemy je za niepotwierdzone. Ostatnią linią jest bezpiecznik 5 A.
- **Ostrzeżenie na stronie** pojawia się, gdy szacunek przy bieżącej jasności tablicy przekracza limit. Strona liczy je sama z płótna (ten sam wzór co rdzeń, `docs/makiety/pilot_rysowanie.html`), ale to tylko podpowiedź: tablica i tak liczy własny prąd z własnej klatki.

## 4. Architektura i pamięć

### Gdzie leży co

| Element | Gdzie | Rozmiar |
|---|---|---|
| Płótno 128 x 64 RGB (3 bajty na diodę) | PSRAM, jeden blok alokowany jawnie (`heap_caps_malloc` z flagą SPIRAM) przy starcie sesji | **24 576 B** |
| Kolejka cofania i ponawiania | PSRAM, jeden blok, bufor pierścieniowy | budżet **256 KB** (262 144 B), najwyżej 50 kroków |
| Bufor pracy (tablica kolorów przy zapisie i odczycie, tablica haszująca) | PSRAM, jeden blok | 8 KB |
| Stan sesji (wskaźniki, liczniki, numer kroku, czas ostatniego zapytania) | statyczny obiekt, bez alokacji | ok. 100 B |
| Razem w PSRAM w sesji | | ok. 288 KB (z 8 MB, jeśli układ ma N8R8; ile PSRAM jest wolne przy F8 i F5, **nie wiem**, odczyt z Diagnostyki przed kodem) |

**Pamięć wewnętrzna: koszt stały około 0 (rząd 100 B stanu), brak alokacji w pętli.** Nowy bufor na stosie zadania pilota: do 256 B na paczkę (obecnie zapytanie ma bufory ok. 440 B; zapas wolnego stosu pilota to 6 KB z odczytu 748fafc, do potwierdzenia nowym odczytem). Blok płótna nie trafia do pamięci wewnętrznej, bo prośba idzie wprost do PSRAM; ewentualny odmówiony przydział (PSRAM zajęty) to czytelny błąd "za mało pamięci" w odpowiedzi, nie restart i nie wersja z pamięcią wewnętrzną (`docs/11_odpornosc.md`: próg PSRAM 2 KB nie obowiązuje przy jawnym `heap_caps_malloc`, ale nie ma sensu cofać się do pamięci wewnętrznej).

### Kolejka cofania (ile kroków i za ile pamięci)

Krok to zbiór zmienionych diod: pozycja (2 bajty) plus poprzedni kolor (3 bajty), czyli **5 bajtów na zmienioną diodę**. Cofnięcie zamienia kolor diody z zapisanym w kroku (ta sama operacja wykonana drugi raz daje ponowienie: kolor zapisany w kroku jest wtedy tym "nowym"), więc ponawianie nie kosztuje dodatkowej pamięci. Koszt:

- pociągnięcie pędzlem 3 diody na ok. 100 diod długości: ok. 300-400 zmienionych diod, **ok. 1,5-2 KB**;
- 50 takich kroków: ok. 75-100 KB (mieści się w budżecie z zapasem);
- wypełnienie dużej plamy albo "Wyczyść" pełnego rysunku: do 8192 diod, **40 KB na krok**; przy samych takich krokach budżet 256 KB mieści ok. 6 kroków. Dlatego dwa limity naraz: najwyżej 50 kroków i 256 KB, wypadają najstarsze.
- Licznik w makiecie ("8 z 50, ok. 16 KB z 256 KB") liczy to dokładnie tak.

Alternatywa (pytanie 5): kolejka tylko w telefonie (0 B w tablicy), cofnięcie to wtedy paczka z różnicą diod; prostsze po stronie tablicy, ale historia ginie po odświeżeniu strony i drugi telefon nie może cofnąć. Rekomendacja: kolejka w tablicy (PSRAM).

### Protokół (małe polecenia, bez alokacji w pętli)

Zasada przekrojowa z `docs/pilot2/ocena.md`: robotę robi telefon, tablica dostaje tylko pociągnięcia. Dziś polecenia idą jako `POST /api/polecenie?c=...&v=...&min=...` (parametry w adresie, bufor 200 B), bez treści zapytania. Rysowanie potrzebuje treści (listy punktów), więc:

- `POST /api/polecenie?c=rysuj&v=start|stop` (istniejąca trasa, nowe polecenie): otwarcie i zamknięcie sesji (alokacja bloków PSRAM, odpowiedź `{"ok":true}`).
- **`POST /api/rysuj`** (nowa trasa): treść binarna **do 256 B** (limit sprawdzany z `Content-Length` PRZED czytaniem; większe: 413, bez czytania), czytana do bufora na stosie. Te same bramki co inne polecenia (`admit`: ciasteczko parowania, nagłówek Origin). Brak sesji: 409.
  - `0x01` linia łamana: `[op][seq u16][flagi][r][g][b][n][n x (x,y)]`, flagi: bit 0 koniec pociągnięcia (zamyka krok cofania), bit 1 gumka, bity 2-3 grubość minus 1. Długość 8 + 2n bajtów, **n do 120, czyli najwyżej 248 B**. Tablica rysuje odcinki między kolejnymi punktami (Bresenham, kwadrat pędzla), bez alokacji. Pierwszy punkt kolejnej paczki to ostatni punkt poprzedniej (linia się nie rwie).
  - `0x02` cofnij, `0x03` ponów, `0x04` wyczyść: `[op][seq u16]`, 3 B.
  - `seq` rośnie o 1; paczka z numerem, który już był (ponowienie po błędzie sieci, strona ponawia do 4 razy), jest potwierdzana bez ponownego wykonania. Luka w numerach: odpowiedź 409 i strona pobiera płótno od nowa (`GET /api/plotno`).
- Odpowiedź: `{"ok":true,"k":12,"r":0}` (ok. 25 B; k kroków do cofnięcia, r do ponowienia). Stała, zbudowana `snprintf` w buforze na stosie.
- **Rytm:** strona wysyła jedną paczkę naraz, najwyżej co ok. 80 ms (do 12 na sekundę), ruch palca zbiera między wysyłkami. Typowa paczka 20-60 B. Ogranicznik po stronie tablicy: 20 paczek/s (ponad to 429, strona czeka), jak `refreshLimiter`. Kolejka poleceń strony (jedno po drugim, ponawianie) już jest w pilocie.
- `GET /api/plotno`: surowe RGB 24 576 B (jak `/api/klatka`, wysyłane z bufora PSRAM kawałkami), pobierane raz przy otwarciu sekcji i po błędzie `seq`. Nie co klatkę.
- `GET /api/rysunki` (lista: numer, nazwa, bajty, suma kontrolna, ok. 48 B na pozycję, do ok. 800 B) i `POST /api/rysunek?a=zapisz|otworz|usun|pokaz&n=3&nazwa=...` (nazwa w adresie do 24 B, URL-zakodowana, mieści się w 200 B), `GET /api/rysunek?n=3` (plik jak leży we flashu, dekoduje telefon). Listy i miniatury pobiera strona tylko po rozwinięciu "Moje rysunki", z pamięcią podręczną po sumie kontrolnej; w `/api/stan` dochodzi tylko krótkie pole `rys` (sesja, kroki, liczba rysunków, ok. 45 B).
- Parsowanie paczki: zakresy x 0-127, y 0-63 sprawdzane (poza zakresem: 400), nieznany `op`: 400, `n` 0 lub większe niż wynika z długości: 400. Bez wyjątków i bez alokacji.
- **Współbieżność:** paczki wykonuje zadanie pilota pod krótką blokadą stanu, pętla rysowania kopiuje płótno do klatki pod tą samą blokadą (24 KB z PSRAM, rząd milisekund: **czas niezmierzony**, do odczytu w Diagnostyce jako czas klatki ekranu RYSOWANIE). Jedna sesja naraz: drugi telefon dostaje 409 "rysuje inny telefon" (pytanie 6).

### Format zapisu w LittleFS i ile się mieści

Plik `/r/NN.rys` (NN 01-16, `00` to Szkic), zapis atomowy jak ustawienia (`.tmp` i `rename`, wzór z `main.cpp`):

- nagłówek 48 B: `RYS1`, wersja, tryb (0 surowy RGB, 1 paleta + RLE), szerokość i wysokość (128, 64), liczba kolorów, długość danych, nazwa (24 B, UTF-8), czas zapisu, **CRC32** danych;
- tryb 1: paleta (3 B na kolor, do 256 kolorów) i przebiegi po 2 B (indeks palety, długość 1-255) po kolei po wierszach;
- tryb 0 (więcej niż 256 kolorów, np. gradient): surowe 24 576 B.
- **Rozmiary policzone w makiecie na przykładach** (program tej samej logiki co powyżej, rysunki generowane kodem, nie odręczne): serce 0,3 KB, domek 0,5 KB, gwiazdy 0,5 KB, tęcza 1,4 KB, gradient 24,0 KB (tryb surowy). Rysunek odręczny leży pewnie między domkiem a tęczą (**to ocena, niezmierzona**); najgorszy przypadek paleta + RLE to 17,2 KB (8192 przebiegi po 2 B plus paleta), a surowy 24 624 B z nagłówkiem.
- **Miejsce:** partycja plików `spiffs` ma 0x170000 = **1,44 MB** (`firmware/partycje.csv`). LittleFS zajmuje bloki po 4 KB, więc typowy mały rysunek to 4 KB, a najgorszy 28 KB. 16 rysunków: typowo 64 KB, **najgorzej 16 x 28 KB = 448 KB (31% partycji)**, plus Szkic 28 KB. Ile miejsca zajmują inne pliki (pliki dodatkowe, ustawienia), **nie sprawdzałem**; tablica przed zapisem sprawdza wolne miejsce z LittleFS (`totalBytes` minus `usedBytes`) i zostawia rezerwę 128 KB, a strona pokazuje zajęte miejsce. Limit 16 rysunków (liczbą) jest więc ograniczeniem wygody, nie pamięci.
- **Zapis tylko na żądanie ("Zapisz") i raz przy zakończeniu sesji (Szkic)**, nigdy w trakcie rysowania. Zużycie flasha: LittleFS rozkłada zapisy po blokach; nawet 20 zapisów dziennie przez 10 lat to ok. 73 tys. zapisów jednego pliku na ok. 360 wolnych bloków, daleko od limitu (rząd 100 tys. cykli na blok; **ocena z danych katalogowych**, nie pomiar).
- **Zapis a rysowanie panelu:** zapis do flash wstrzymuje na chwilę dostęp do pamięci zewnętrznej (cache); strumień 24 KB trwa rząd kilkudziesięciu ms. Panele rysuje DMA z pamięci wewnętrznej, więc obraz nie powinien migać, ale **nie sprawdziłem**, czy klatka nie zacina się w czasie zapisu (dziś ustawienia też trafiają do NVS w trakcie pracy). Do sprawdzenia na sprzęcie.
- Kodowanie i dekodowanie strumieniowe: dwa przejścia po płótnie (pierwsze zlicza kolory w tablicy haszującej w buforze pracy 8 KB w PSRAM, drugie pisze przebiegi do pliku przez bufor zapisu LittleFS), bez `std::vector` i `std::string`.

### Rozmiar odpowiedzi stanu

`/api/stan` buduje się w stałym buforze **20 KB** (`kStatusJsonCapacity` = 20 480 B w `firmware/logika/pilot.h`, jeden blok w PSRAM; test `tests/test_wybor.cpp` buduje najgorszy możliwy stan i pilnuje zapasu). Ostatni pomiar największej odpowiedzi to 12 798 B (5.12.2026, bufor wtedy 16 KB; od tego czasu doszły pola wyboru z czasem i heat, bieżącej wartości nie mierzyłem). **Rysowanie dokłada do stanu ok. 45 B** (pole `rys`), listę rysunków i miniatury biorą osobne zapytania, więc zapas w buforze 20 KB praktycznie się nie zmienia.

### Test pamięci jak dla pilota

Nowy test hostowy `tests/test_rysowanie.cpp` obok `tests/test_wytrzymalosc.cpp` (ten sam licznik `operator new` z klasyfikacją **progiem PSRAM 2 KB**: alokacja od 2048 B to "PSRAM", mniejsza to "pamięć wewnętrzna"; jawne bloki sesji przechodzą przez wstrzykiwany alokator, który też je liczy):

1. **500 poleceń `/api/rysuj` netto 0 B:** mieszanka linii łamanych (różne grubości, gumka), cofnij, ponów, wyczyść, zapis i otwarcie rysunku (z plikiem w pamięci), po rozgrzewce i w otwartej sesji. Sprawdza: netto 0 B, **0 alokacji małych (poniżej progu, czyli pamięć wewnętrzna) w pętli**, żywe alokacje bez zmian, te same wskaźniki trzech bloków sesji, 0 alokacji w parsowaniu paczki.
2. **Cykl sesji:** start, 100 poleceń, stop, powtórzony 50 razy: bloki PSRAM wracają do zera (brak wycieku i brak rozdrabniania przez jawne przydziały).
3. **Poprawność:** po losowych pociągnięciach cofnięcie do zera daje płótno identyczne co do diody z początkowym, ponowienie z końcowym; wypadanie najstarszych kroków przy przepełnieniu budżetu 256 KB; kodek (paleta + RLE oraz tryb surowy) w obie strony, odrzucenie pliku z błędną sumą CRC i ze złą długością, granice współrzędnych, powtórzone `seq`, długi przebieg (powyżej 255 diod tego samego koloru).
4. **Prąd:** biały pełny ekran i jasny rysunek przy 100% nie przekraczają 4,0 A w modelu, także przy skalibrowanym modelu (rozszerzenie testu C12).
5. **Test sprzętowy (nie na komputerze):** w Diagnostyce przed i po 100 paczkach: różnica najmniejszej wolnej pamięci wewnętrznej 0 KB, największy blok bez spadku, po 130 s ciszy netto bliskie 0, jak w `docs/11_odpornosc.md`. Plus 24 h bez otwierania pilota (zasada przekrojowa: tablica działa sama).

Rdzeń: nowy przenośny moduł `core/drawing.{h,cpp}` (płótno, kolejka cofania, parser paczek, kodek). Firmware dostarcza tylko pamięć (PSRAM) i plik (LittleFS), symulator ma ten sam kod, więc ekran i polecenia są sprawdzane w testach komputerowych i w symulatorze jak reszta (zgodnie z zasadą jednego kodu rysującego). Rdzeń bez wyjątków i RTTI.

### Wpływ na plan doby i scheduler

- Ekran poza planem (jak kalendarz): dopisujemy `Screen::kDrawing` i wiersz tabeli (`inne.rysowanie`, `programmed=true`, nowy warunek dostępności). `core/scheduler` nie zmienia logiki planu; testy 14-dobowe (`tests/test_wytrzymalosc.cpp`) i wzorce golden ekranów planu bez zmian (nowy ekran nie występuje w planie).
- Pętla ekranów: `renderScreen` dostaje nowy przypadek (kopiowanie płótna do klatki). `kScreenCount` rośnie, trzeba przejrzeć testy iterujące po wszystkich ekranach.
- Pokaz wszystkich ekranów (20 s): bez rysowania (pytanie 8).
- Czas klatki i obciążenie: kopiowanie 24 KB na klatkę to rząd 1-3 ms (ocena, niezmierzona), ekran statyczny, więc przerysowanie tylko po zmianie płótna. Do odczytu w Diagnostyce ("czas klatki per ekran").

## 5. Decyzje do podjęcia

| # | Decyzja | Rekomendacja |
|---|---|---|
| 1 | Ile kroków cofania | 50 kroków i budżet 256 KB (ok. 6 kroków przy samych pełnych wypełnieniach) |
| 2 | Cofanie w tablicy (PSRAM) czy w telefonie | w tablicy: historia przeżywa odświeżenie strony, koszt 256 KB PSRAM |
| 3 | Ponów obok Cofnij | tak, bez dodatkowej pamięci (zamiana kolorów) |
| 4 | Szkic (autozapis po 10 min bez rysowania) | tak, jedna kopia nadpisywana: nic nie ginie, jeden zapis do flash na sesję |
| 5 | Na stałe tylko zapisany rysunek | tak (po restarcie tablica musi mieć co pokazać) |
| 6 | Jeden telefon rysuje naraz | tak (drugi dostaje komunikat), prostsze i bezpieczniejsze |
| 7 | Limit 16 rysunków | tak; miejsce nie jest ograniczeniem |
| 8 | Rysunek w pokazie wszystkich ekranów | nie |
| 9 | Zakres narzędzi na start | to, co w makiecie (pędzel 1-3, gumka, cofnij, ponów, wyczyść, zapis); wypełnianie, kształty, napisy, zdjęcie, nakładka na bieżący ekran jako osobne późniejsze etapy |
| 10 | Wygładzanie jasności po limicie w trakcie rysowania | zdecydować po obejrzeniu na sprzęcie |

## 6. Pytania do właściciela

1. Czy zakres narzędzi z makiety wystarcza na pierwszą wersję (kolory, grubość 1-3, gumka, cofnij, ponów, wyczyść, zapis)? Czego jeszcze brakuje najbardziej: wypełniania, linii prostej, kółka, tekstu?
2. Czy paleta 14 kolorów plus własny kolor jest dobra, czy chcesz inne (np. bez brązowego, z kilkoma odcieniami szarości)? Czy ostrzeżenie o bieli jest wystarczające, czy biały ma być w palecie z oznaczeniem?
3. Czy 50 kroków cofania wystarcza? (Pamięć na to jest, więcej to kwestia kosztu 5 B na zmienioną diodę.)
4. Czy autozapis "Szkic" po 10 minutach bez rysowania ma być (rekomendacja: tak)? Czy 10 minut to dobry czas?
5. Czy "Na stałe" ma pokazywać wyłącznie zapisany rysunek (rekomendacja)? A czy po restarcie tablica ma wracać do tego rysunku, czy do planu doby?
6. Czy tablica ma pozwalać rysować jednocześnie z dwóch telefonów, czy tylko z jednego (rekomendacja: z jednego)?
7. Czy obrót płótna w pełnym ekranie (o ok. 40% większe pole przy telefonie pionowo) jest wygodny, czy wolisz zawsze poziomo?
8. Czy rysunki mają wchodzić do "Pokazu wszystkich ekranów" i do jakiegokolwiek planu godzinowego (dziś: nie)?
9. Czy jasny rysunek ma być przyciemniany całościowo (tak działa ogranicznik prądu dla wszystkich ekranów), czy wolisz ostrzeżenie i blokadę zbyt jasnego koloru już w telefonie? Rekomendacja: zostawić ogranicznik tablicy i ostrzeżenie na stronie.
10. Czy 16 rysunków wystarczy i czy nazwa do 16 znaków (z polskimi znakami, tylko na telefonie) jest dobra?

## 7. Niesprawdzone

- **Dotyk na prawdziwym iPhonie z Safari:** blokada przewijania i powiększania, pasek adresu, gest "wstecz" od krawędzi, obrót płótna, przewijanie palety w pełnym ekranie, wybierak własnego koloru, zachowanie przy dotknięciu dłonią. Makietę oglądałem tylko w Chrome (okno 390 px) i testowałem myszą.
- **Tablica:** nic z tego nie było uruchomione. Zużycie PSRAM i wolne miejsce w PSRAM przy F8 i F5, rzeczywisty rozmiar `/api/stan`, czas kopiowania płótna, zacinanie klatki podczas zapisu do flash, pulsowanie jasności po limicie, prąd (model, nie pomiar watomierzem), wolne miejsce w LittleFS.
- **Rozmiary plików:** policzone na rysunkach generowanych kodem, nie na odręcznych. Typowy rozmiar odręcznego rysunku to ocena.
- **Ocena trwałości flasha** i **czas zapisu 24 KB** z danych katalogowych, nie z pomiaru.
- **Test pamięci:** opis testu, nie wynik. Dopiero po kodzie.
- Zgodność tej makiety z aktualnym kodem pilota (gałąź `pilot2`: tabela 17 wierszy, polecenie `wybor` z czasem, bufor stanu 20 KB) sprawdzona czytaniem kodu i dokumentów, nie uruchomieniem strony pilota z tablicą.

## 8. Decyzje wlasciciela 6.12.2026

Makieta zaakceptowana z rekomendacjami z sekcji 5 (commit 1e72ae8). Rozstrzygniecia:

1. Narzedzia i paleta jak w makiecie (pedzel 1-3, gumka, cofnij, ponow, wyczysc, zapis; 14 kolorow plus wlasny).
2. Cofanie: 50 krokow, kolejka w PSRAM (budzet 256 KB).
3. Autozapis "Szkic" po 10 minutach bez rysowania.
4. Na stale tylko zapisany rysunek.
5. Jeden telefon rysuje naraz; drugi widzi komunikat "rysuje inny telefon".
6. Obrot plotna w pelnym ekranie zostaje; ocena wygody na iPhonie po wydaniu.
7. Rysunek poza pokazem wszystkich ekranow.
8. Ogranicznik pradu ZAWSZE dziala i nigdy go nie omijamy. W telefonie tylko ostrzezenie z miernikiem, bez blokady kolorow.
9. 16 rysunkow, nazwa do 16 znakow.

Kolejnosc wdrozenia: druga siec WiFi, potem plan doby, potem rysowanie. **Kodu rysowania nie piszemy, dopoki wlasciciel nie da osobnego polecenia.**

Wymog przed wydaniem rysowania: test pamieci z sekcji 4 (500 polecen `/api/rysuj`, netto 0 B, pamiec wewnetrzna bez spadku: 0 malych alokacji w petli na komputerze, a na tablicy po 100 paczkach roznica najmniejszej wolnej pamieci wewnetrznej 0 KB wedlug Diagnostyki).

## 9. Wdrozenie (C11, 6.12.2026)

Kod napisany na polecenie wlasciciela po akceptacji makiety. **Na tablicy nieuruchomiony**: `rysowanie.cpp`, `pilot_serwer.cpp`, `main.cpp` i `pamiec.cpp` kompiluje tylko CI (galaz `firmware`); wszystko inne jest testowane na komputerze.

**Gdzie co jest**
- Rdzen: `core/drawing.*` (plotno 128x64, kolejka cofania 50 krokow i budzet 256 KB, parser paczek), `core/drawing_codec.*` (plik `.rys`: naglowek 48 B z CRC32, paleta + RLE albo surowy RGB, sprawdzenie calego pliku przed zapisem na plotno), ekran `Screen::kDrawing` (12) w `core/render.cpp`, wiersz `inne.rysowanie` jest teraz zaprogramowany (kolejnosc wierszy i stare numery bez zmian).
- Logika bez Arduino: `firmware/logika/rysunki.*` (sesja jednego telefonu, limit 20 paczek na sekunde, 16 rysunkow plus Szkic, autozapis po 10 minutach, rysunek na stale w osobnym buforze). Pamiec plikow jest wstrzykiwana, testy na komputerze.
- Tablica: `firmware/src/tablica/rysowanie.*` (LittleFS `/r/NN.rys`, bloki w PSRAM, jeden mutex), trasy w `pilot_serwer.cpp`, render i dostepnosc wyboru w `main.cpp`, numer rysunku na stale w NVS (`rysnr`).
- Strona: `firmware/pilot/rysuj.js` (sekcja "Rysowanie" w `index.html`, style w `pilot.css`), kafel RYSOWANIE otwiera sekcje. Symulator: ta sama usluga w `sim/api.cpp`, rysowanie dziala tez w `/pilot/` symulatora (rysunki gina po odswiezeniu strony).

**Protokol** (wszystkie zapytania z `?o=` = numer strony, losowy, trzymany w telefonie; bledy w polu `kod`):
- `POST /api/rysuj/sesja?o=&k=start|stop`, `POST /api/rysuj?o=` (tresc do 256 B, ponad to 413; limit 20 na sekunde, 429), `GET /api/plotno?o=` (24 576 B RGB, naglowek `X-Seq`).
- `GET /api/rysunki` (lista), `POST /api/rysunki/zapisz?o=&n=` (nazwa w tresci; n=0 pierwszy wolny), `.../otworz`, `.../usun`, `.../stale?n=` (n=0 zwalnia).
- Paczka: `[op][seq u16][...]`; linia lamana (op 1: flagi, kolor, do 120 punktow), cofnij, ponow, wyczysc (3 B). Powtorzony ostatni numer jest potwierdzany bez wykonania, inny to 409 `seq`, wtedy strona pobiera plotno z tablicy i zaczyna od numeru z tablicy.
- `/api/stan`: nowe pola `rysS` (ktos rysuje), `rysN` (zapisane), `rysP` (na stale, -1 brak), `rysK` (kroki do cofniecia), razem 39 B.

**Pamiec** (test `rysowanie_500_polecen_i_cykle_sesji_netto_zero_pamiec_wewnetrzna_bez_zmian`, komputer, licznik globalnego `operator new`, bloki od 2048 B liczone jako PSRAM):
- Sesja rysowania: 0 B pamieci wewnetrznej, 294 912 B PSRAM (plotno 24 576 + kolejka cofania 262 144 + bufor roboczy 8 192). Rysunek na stale: 24 576 B PSRAM. Bufor listy: 2048 B PSRAM.
- 500 polecen `/api/rysuj` plus zapis i wczytanie: netto 0 B, 0 alokacji w petli, pamiec wewnetrzna +0; 50 cykli sesji wraca do stanu wyjsciowego.
- `/api/stan` najwiekszy: 15 645 B z 20 480 B (zapas 4 835 B, wymog 2 KB).
- Obiekty statyczne i mutex w pamieci wewnetrznej: rzad 1 KB, NIE zmierzone na tablicy.

**Zachowanie**: na czas pokazuje biezace plotno (takze niezapisane), na stale tylko zapisany rysunek (bez niego rdzen odrzuca wybor, a utrata pliku cofa wybor jak brak danych). Rysunek nie wchodzi do pokazu wszystkich ekranow ani do planu doby. Ogranicznik pradu dziala jak dla kazdego ekranu (`limitedBrightness` w petli rysowania, bez wyjatku); telefon pokazuje tylko ostrzezenie z miernikiem (ten sam model co `core/power_estimate`, przyblizenie).

**Niesprawdzone**: kompilacja i dzialanie na ESP32 (zapis 24 KB we flashu pod mutexem: klatka ekranu rysowania moze sie wtedy raz pominac), dotyk i obrot plotna na iPhonie, czas `GET /api/plotno` przez WiFi, pamiec wewnetrzna po 100 paczkach wedlug Diagnostyki, kilka kart tego samego telefonu. Brak miniatur w galerii (lista z nazwa, rozmiarem i trybem pliku; miniatury wymagalyby dekodowania na tablicy albo w telefonie).
