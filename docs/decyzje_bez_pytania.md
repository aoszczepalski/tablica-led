# Decyzje podjete bez pytania wlasciciela

Tryb pracy od 6.12.2026: kolejka zadan bez pytania o kazdy krok (polecenie wlasciciela). Przy pytaniach z rekomendacja w dokumentach przyjmuje sie rekomendacje i zapisuje tutaj: punkt, pytanie, wybor, powod. Wlasciciel przeglada hurtem.

| Punkt | Pytanie | Wybor | Powod |
|---|---|---|---|
| 2. Druga siec WiFi | CI dla 7dc0904 | zielone (rdzen, kompilacja g++) 6.12.2026 | sprawdzone w check-runs; poprzedni czerwony commit 68e78d7 naprawiony w c8b5852 (literaly printf z lamaniem wiersza) |
| C5 (docs/20) | Zakres | jeden napis i 3 odliczania do daty; napis na pasku (15 min, 1 h, 3 h, 24 h) albo pelny ekran (kafel inne.napis, na stale/15 min/1 h/3 h) | trzy odliczania kosztuja 66 B, ekran korzysta z istniejacego wyboru |
| C5 | Kolory i wyglad | 4 kolory (bursztyn domyslny, bialy, blekit, zolty), bez zieleni i czerwieni; beż zamiast szarosci obok blekitu | zasady wlasciciela o kolorach |
| C5 | Polskie znaki i limit | transliteracja (L, Z itd.), duze litery, znaki spoza F5 pomijane z komunikatem, limit 40 po normalizacji, zrodlo prawdy: tablica | czcionki F3/F5 maja tylko A-Z, cyfry i czesc znakow |
| C5 | Odliczanie | dokladnosc do dnia, w dniu docelowym DZIS, dzien pozniej samo znika, domyslnie tez w pasku | prosto, bez recznego sprzatania |
| C5 | Trwalosc | dane w NVS (ok. 116 B), pokazywanie jako nadpisanie w RAM | regula Pilota 2.0: po restarcie wraca plan |
| C6 (docs/21) | Wyzwalanie | na zboczu, nowy alarm tylko po przekroczeniu progu od strony przeciwnej; prog juz przekroczony przy ustawieniu nie zapala alarmu | brak falszywego alarmu przy zapisie |
| C6 | Histereza | 0,5% progu, jedna stala; powrot do gotowosci po cofnieciu o histereze | przeciw migotaniu przy cenie krazacej wokol progu |
| C6 | Baner | tylko na ekranie Notowania, zamiast paska, bez migania, zolty (gorny) i pomaranczowy (dolny) plus ksztalt trojkata i slowo; znika po cofnieciu, po 6 h albo recznie | kierunek nie tylko kolorem, bez pary czerwony/zielony |
| C6 | Stare dane | bez nowych alarmow i bez uzbrajania; baner zostaje z zolta cena i data Z dd.mm | zgodnie z regula swiezosci i kontrola serii |
| C6 | Zapis | blob `alarmy` 10 B na pozycje (8 B progow), do 20 pozycji, 206 B; stany tylko w RAM | po restarcie bez falszywych alarmow |
| C10 (docs/23) | Czy cos zostaje po edytorze planu | nic: godziny, ekrany i przelacznik F5 swieta sa w edytorze planu (docs/19), F5 caly rok jest wyborem ekranu; osobny wlacznik w rdzeniu nie powstaje | unikamy dwoch miejsc tej samej decyzji; waska luka (plan wbudowany po odznaczeniu "tylko Notowania") jest pokryta planem wlasnym |
| C2 (docs/22) | Zrodlo i zakres | aktualizacja z pilota tylko przez pobieranie z naszych wydan (adres w kodzie), bez wgrywania pliku z telefonu | brak drogi dla obcego pliku |
| C2 | Weryfikacja | wersja.json z sha256, rozmiarem, numerem i opisem; odmowa starszej wersji; podpis Ed25519 na razie NIE (wymaga kluczy wlasciciela, otwarta decyzja przed main) | prosta ochrona przed uszkodzeniem; uwierzytelnienie wymaga kluczy |
| C2 | Potwierdzenie | kod 4 cyfry z tablicy przy kazdej instalacji, limity: sprawdzenie 30 s, instalacja 10 min | tylko ktos przy tablicy uruchomi zapis |
| C2 | Rollback | blokada instalacji, gdy biezaca wersja czeka na potwierdzenie (takze w portalu, poprawka luki); zakaz potwierdzania i skracania 5 minut z pilota | drugi slot to jedyna znana dobra kopia |
| C2 | Pamiec i panele | panele wygaszone na czas zapisu, bufor 4 KB wewnetrzny, operacja w istniejacym zadaniu pobierania, odmowa przy najwiekszym bloku ponizej 21 KB (do zmierzenia) | nie dokladamy stosu zadania; prog z liczb Diagnostyki |
| C2 | Kolejnosc wdrozenia | proby na galezi firmware, na main po czterech udanych probach na sprzecie, opis wydania reczny w firmware/opis_wydania.txt | najbardziej ryzykowna pozycja Pilota 2.0 |
| 1. Plan doby | Mandelbrot w planie wlasnym | dozwolony | jest w zaakceptowanej makiecie (docs/makiety/pilot_plan_doby.html); lista decyzji wlasciciela go nie wymieniala, ale nie wykluczala |
| Poprawka OTA | /wgraj bez znanej wersji pliku | wymaga zaznaczonego pola potwierdzenia (dodatek poza zadaniem) | tablica nie zna wersji wgrywanego pliku, wiec nie moze sama ocenic downgrade; zmiana jest jedna w konfiguracja.cpp i portal.cpp |
| Poprawka OTA | porownanie wersji | numer wydania = GITHUB_RUN_NUMBER workflow firmware (NUMER_WERSJI, wersja.json pole numer); brak numeru = odmowa; build lokalny numer 0 | skrot commitu nie ma kolejnosci; pierwsze wydanie z poprawka trzeba wgrac kablem lub starym mechanizmem (stary program nie zna numeru) |
| C11 (docs/18) | Nazwa rysunku | do 16 znakow (UTF-8, polskie znaki), do 24 B w pliku, bez cudzyslowu i ukosnika | nazwa idzie do JSON bez zamiany znakow; 16 znakow z polskimi literami miesci sie w 24 B tylko po obcieciu, wiec obcinamy po znakach i bajtach |
| C11 | Rysunek na stale | wczytywany do osobnego bufora 24 KB w PSRAM (poza sesja), numer w NVS (`rysnr`), po restarcie wraca; utrata pliku cofa wybor | "na stale" musi dzialac bez telefonu i bez sesji, a czytanie pliku w kazdej klatce byloby zbyt wolne |
| C11 | Plotno na czas | bieżące płótno zostaje w pamięci tak długo, jak jest pokazywane (wybór na czas), nawet po końcu sesji; potem się zwalnia | rysunek ma byc na tablicy do konca czasu, takze po zamknieciu strony |
| C11 | Numer telefonu | losowy numer strony z `localStorage` w kazdym zapytaniu (`?o=`), nie adres IP ani ciasteczko | jeden telefon moze miec kilka kart, a ciasteczko parowania jest wspolne; numer odroznia karty |
| C11 | Zgubione paczki | numer kolejny paczki, powtorzony ostatni potwierdzany bez wykonania, inny to 409 `seq` i strona pobiera plotno z tablicy | ponowienie po zerwaniu WiFi nie rysuje dwa razy, a rozjazd naprawia sie bez bledu dla uzytkownika |
| C11 | Cofnij i ponow | liczy tablica (kolejka krokow jest u niej); strona po paczce pobiera plotno | jedno zrodlo prawdy, bez drugiej kolejki w telefonie |
| C11 | Szkic | autozapis z zadania pilota (co 50 ms sprawdza bezczynnosc), pod mutexem rysowania; petla rysowania probuje mutex 5 ms i pomija klatke | zapis 24 KB we flashu trwa chwile, a ekran rysowania nie ma animacji, wiec pominiecie jednej klatki nie jest widoczne |
| C11 | Bufor listy | stały bufor 2048 B (jeden blok w PSRAM), najdluzsza mozliwa lista (17 pozycji) ma ok. 1,5 KB z rachunku, test mierzy krotsza (348 B) | zero alokacji w obsludze zapytan |
| C11 | Miniatury | brak w galerii (nazwa, rozmiar, tryb, liczba kolorow) | dekodowanie plikow na tablicy pod zapytanie wymagaloby trzeciego bufora; do rozwazenia po sprawdzeniu pamieci na sprzecie |
| C11 | Miernik pradu na telefonie | liczony w telefonie tym samym modelem co rdzen (0,8 A pusty, 16 A biel, limit z `/api/stan`), tylko ostrzezenie | ostrzezenie przed pokazaniem; prawde i tak wymusza ogranicznik na tablicy |
| C11 | Symulator | usluga z rdzenia w WASM, pamiec plikow w RAM strony (rysunki znikaja po odswiezeniu) | to samo zachowanie co na tablicy bez LittleFS |

## Diagnostyka tablicy po 4 h 33 min (6.12.2026, wydanie aef37bd)

| Punkt | Pytanie | Wybor | Powod |
|---|---|---|---|
| Pamiec 1 | Gdzie trzymac listy Diagnostyki (historia pamieci, ostatnie pobrania, etapy startu, zaciecia klatek, stan pilota)? | Stale sloty zarezerwowane raz na starcie w PSRAM (`TextRing`, `LineList::reserve`, `PilotStatus::reserveDiagnostics`), dluzsze wiersze skracane na granicy znaku UTF-8 | kazdy wpis byl osobnym blokiem w pamieci wewnetrznej tworzonym dopiero przy pierwszym uzyciu slotu, w trzech kopiach; to tlumaczy wzrost "blokow zajetych" o 24 do 180 min (18 wpisow historii co 10 min) i ubytek ok. 5 KB |
| Pamiec 1 | Czy wspolna blokade 16 B (`ModelInPsram`) zostawic jak byla? | Licznik zagniezdzen (`pamiec_modelu.h`) | dwa zakresy w roznych zadaniach przywracaly sobie nawzajem prog 2048 B zanim drugi skonczyl |
| Pamiec 1 | Zbieranie odpowiedzi HTTP | `BodyCollector`: rezerwacja z `Content-Length` albo 8 KB jednym blokiem (PSRAM) zamiast podwajania od pustego napisu | okolo 7 realokacji ponizej progu 2 KB na kazde pobranie, zwalnianych miedzy pracujacymi zadaniami |
| Pamiec 1 | Czy ograniczyc `configTime` (SNTP) do raz na 2 h? | Tak, poza tym SNTP dziala samo | `configTime` przy kazdym pobraniu restartuje SNTP i ustawia TZ (prawdopodobny maly wyciek newlib); niezmierzone na sprzecie, ryzyko dryfu zegara pomijalne (minuty, nie sekundy) |
| Pamiec 1 | Wspolne polaczenie TLS dla dane.json, spolki, kalendarza, heat (jedno zestawienie zamiast czterech) | NIE zrobione, do rozwazenia po pomiarze | zmniejszyloby koszt i TIME_WAIT, ale to wieksza zmiana w sesjach TLS bez mozliwosci sprawdzenia na sprzecie |
| Pilot 2 | `Connection: close` w odpowiedziach pilota (zalecenie dowodcy) | NIE dodane | TIME_WAIT zostaje po stronie tego, kto zamyka pierwszy; zamykanie przez serwer po kazdej odpowiedzi przeniosloby TIME_WAIT na tablice przy kazdym zapytaniu (gorzej niz keep-alive, gdzie zwykle zamyka telefon). Zamiast tego pomiar, kto zamyka (licznik w close_fn) i okno pomiaru 130 s |
| Pilot 2 | Okno pomiaru "po ciszy" | 70 s -> 130 s | TIME_WAIT w lwIP to 2 x MSL, domyslnie MSL 60 s, czyli 120 s; 70 s bylo za wczesne i pokazywalo jeszcze nie zwolnione bloki |
| Kalendarz | Progi zgody pamieci dla plikow dodatkowych | 26 KB wolnej i blok 16 KB (bylo 36 KB i 20 KB); F8 bez zmian | koszt polaczenia 11 KB (zmierzony) + 15 KB zapasu; blok 16 KB to ok. 1,8 razy blok 9 KB w trakcie polaczenia; patrz `pliki_dodatkowe.h` |
| Ekran | Pasek Notowan po zmianie dlugosci paska | Polozenie jako calka z przyrostow, trzymana w zakresie biezacej dlugosci; przy stalej dlugosci identyczne ze wzorem | wzor "czas ekranu modulo dlugosc" po zmianie dlugosci przesuwa pasek o (liczba okrazen x roznica dlugosci); wzorce golden bez zmian |
| Ekran | Skok zegara ekranu (nowy pokaz tego samego ekranu) | zostaje jak dawniej: pasek zaczyna od poczatku | to decyzja o animacji (zegar rusza od zera przy nowym pokazie), nie objaw ze zgloszenia |
| Pogoda | Co robic, gdy Open-Meteo milczy ponad 3 h | Pipeline bierze "teraz" z zapisanej prognozy godzinowej (do 24 h; ostrzezenie dopiero po 12 h); tablica zatrzymuje poprzednia pogode do 6 h, gdy plik jej nie ma | temperatura z prognozy mylila sie o 1-2 stopnie, a brak kafla jest gorszy; ikona dnia/nocy z przyblizenia dlugosci dnia |
| C5 kod | Ekran napisu w "Nastepny", pokazie i poleceniu ekran | nie wchodzi; mozna go wybrac kaflem i uzyc w planie wlasnym | bez zapisanej tresci bylby pusty |
| C5 kod | Plan wlasny wskazuje napis, a tresci brak | NOTOWANIA; pelny ekran wywolany bez tresci pokazuje BRAK NAPISU | nigdy pusty ekran z planu |
| C5 kod | Odliczanie po terminie | znika z tablicy i strony, miejsce wolne (zapis w NVS zostaje do nadpisania) | bez zapisu flash o polnocy |
| C5 kod | Co konczy napis na pasku | koniec czasu (15 min, 1 h, 3 h, 24 h), "Wroc do planu", usuniecie napisu, restart | jak inne nadpisania pilota |
| C5 kod | Dlugi napis na pasku | przewija sie od prawej, okres szerokosc napisu + 128 kolumn, predkosc paska (28 diod/s przy 1x) | napis wchodzi caly i wychodzi caly |
| C5 kod | Odliczania w pasku | po ostrzezeniach, przed pierwsza pozycja notowan | ostrzezenia sa wazniejsze |
| C5 kod | Dodatkowe zamiany znakow | takze Y, R, D, N, O, I, U ze znakami czeskimi i zachodnimi; plus w adresie zostaje plusem | strona koduje encodeURIComponent |
| C5 kod | Ikona braku WiFi na ekranie napisu | kolumna 40, wiersz 1 (miedzy zegarem a "WRACA ZA") | tam nic nie jest rysowane |
| C5 kod | Symulator | napis i odliczania tylko w pamieci strony, znikaja po odswiezeniu | symulator nie ma NVS |
| Poprawka przy C5 | Serwer pilota mial 24 miejsca na trasy, a tabela miala ich 26 od rysowania | liczba miejsc liczona z tabeli tras | ostatnie trasy (/api/paruj, /api/wyloguj) nie rejestrowaly sie, wiec parowanie na tablicy by nie dzialalo |
| C6 kod | Co wygrywa na pasku: alarm czy wlasny napis | baner alarmu | alarm jest pilniejszy, napis wraca po banerze |
| C6 kod | Kiedy tablica ocenia progi | przejscia tylko przy nowym pliku (wygenerowano_utc) i raz dla swiezo ustawionego progu; co sekunde tylko 6 godzin i oznaczenie starej ceny | zgodnie z docs/21, bez czekania do nastepnego pliku na stan nowego progu |
| C6 kod | Dane przykladowe (mock) | nie starzeja sie i nie podlegaja regule sesji | tak samo traktuje je reszta rdzenia; symulator moze pokazac alarm |
| C6 kod | Dodatkowy powod "cena niewiarygodna" | takze ostrzezenie PASEK_ tej pozycji (zolta cena na pasku) i brak pozycji w pliku | baner i pasek mowia to samo |
| C6 kod | Cena i prog za szerokie na banerze | slowo PROG znika, a gdy nadal sie nie miesci (waluty z 4 miejscami z licznikiem), prog nie jest rysowany; cena zawsze | nic nie wychodzi poza ekran ani nie nachodzi na licznik |
| C6 kod | Zapis progow | strona wysyla zmienione pozycje, zap=1 tylko przy ostatniej; usuniecie pozycji zapisuje od razu | jeden zapis flash na "Zapisz progi" |
| C6 kod | Porownanie ceny z progiem | w precyzji float (tak jak zapisany prog) | cena rowna progowi 4,2 ma go osiagac |
| C6 kod | Bufor /api/alarmy | 4096 B, raz zarezerwowany w PSRAM (docs/21 szacowal ok. 800 B samych progow) | odpowiedz niesie tez 20 cen |
| C6 kod | Wzorce golden baneru (docs/21, punkt 2) | nie dodane; sa testy diod (pasmo, trojkat, rotacja, ekran bez alarmu bez zmian) | wzorce golden pochodza z makiet w design/, ktorych nie ruszamy |
| C6 kod | Ile alarmow w /api/stan | najwyzej jeden wpis na pozycje (pozniej wywolany prog) | zapas co najmniej 2 KB w najwiekszym stanie; kasowanie i tak obejmuje oba progi |
| C6 kod | Symulator | progi tylko w pamieci strony; alarm zapala dopiero nowy plik danych (z tokenem), na samym mocku widac progi i stany | symulator liczy jak tablica |
| C2 kod | Gdzie stan aktualizacji | osobny adres GET `/api/akt`, `/api/stan` bez zmian | najwiekszy stan ma tylko 2071 B zapasu przy wymaganych 2048 B |
| C2 kod | Ktore zadanie pobiera i zapisuje | istniejace zadanie pobierania (stos 10240 B, nie 16 KB jak pisalo docs/22) | nowe zadanie kosztowaloby stos na stale; zapas stosu do pomiaru na sprzecie |
| C2 kod | SHA-256 | wlasna implementacja w `firmware/logika/sha256` zamiast mbedtls | ten sam kod w testach, symulatorze i tablicy |
| C2 kod | Sprawdzanie nazwy programu w obrazie (esp_app_desc_t, docs/22 zasada 4) | nie dodane | biblioteki Arduino sa gotowe, wartosci pol niesprawdzone; zly warunek zablokowalby aktualizacje. Zostaja: staly adres, rozmiar, suma, numer, kontrola obrazu |
| C2 kod | Data i opis obecnej wersji na stronie | nie wkompilowane; opis wydania widac, gdy "masz najnowsza" | unikamy napisow z cudzyslowami w opcjach kompilacji |
| C2 kod | Przekierowania HTTP | nie sa sledzone | adres wydan jest jeden i odpowiada wprost |
| C2 kod | Portal /aktualizuj i /wgraj | bez zmian (tylko wspolna stala adresu) | to droga ratunkowa, nie dokladamy do niej warunkow |
| C2 kod | Kod i limity | 4 cyfry, 60 s, 3 bledne proby i minuta przerwy; sprawdzanie co 30 s; instalacja co 10 min, po nieudanej po 2 min | jak docs/22, przerwa po nieudanej krotsza, zeby dalo sie powtorzyc |
| C2 kod | Opis wydania | recznie w `firmware/opis_wydania.txt` | opisy commitow bywaja techniczne i moga niesc dane, ktorych nie chcemy na tablicy |
| C2 kod | Prog 21 KB najwiekszego bloku | jak w zadaniu, mimo ze Diagnostyka pokazywala 20-22 KB po 4,5 h | nie obnizac bez pomiaru; po restarcie bloku jest wiecej |
| Symulator pilota | Skad lista skryptow /pilot/ | z index.html pilota, bez drugiej listy w buduj_symulator.py | druga lista byla przyczyna braku plan.js |
| Symulator pilota | Udawana aktualizacja | ten sam sterownik i przebieg co na tablicy, udawane wydanie i plik, potwierdzenie 30 s zamiast 5 min | pokazuje wszystkie etapy bez czekania; wyraznie opisana jako symulacja |
| Symulator pilota | Druga siec w Diagnostyce | udawane nazwy SYMULACJA-DOM i SYMULACJA-TELEFON | symulator nie ma WiFi, a wiersz ma byc widoczny |
| Symulator pilota | Test przed publikacja strony | w proby blokuje, w strona tylko ostrzega (continue-on-error) | blad strony pilota nie moze wstrzymac danych ani instalatora |
| Test po wgraniu | Dlugosc ciszy (wlasciciel pisal 70 s) | 130 s | TIME_WAIT w lwIP trwa 120 s; tak samo mierzy `pilot_serwer.cpp` (kSettleMs) |
| Test po wgraniu | Cisza takze przed pierwszym pomiarem | tak, 130 s (caly test 29 min 32 s zamiast ok. 27 min) | oba pomiary w tych samych warunkach; bez tego bloki z wczesniejszego uzywania pilota zawyzalyby netto i mogly ukryc ubytek |
| Test po wgraniu | Ile probek w pomiarze | 3 co 3 s, liczy sie najwieksza wolna pamiec i blok | chwilowe pobieranie danych nie udaje ubytku; trwaly ubytek widac w kazdej probce |
| Test po wgraniu | Netto "ok. +-1 KB" | dokladnie 1024 B w obie strony; duzy przyrost tez NIEZALICZONY z podpowiedzia powtorzenia | przyrost ponad prog znaczy zly punkt odniesienia |
| Test po wgraniu | "Blok bez spadku" | zaden spadek, nawet o 1 B | doslownie wg wymagania; gdyby na sprzecie blok drgal, prog do decyzji po pomiarze |
| Test po wgraniu | Zmiana pojemnosci bufora stanu i zapytania z innego telefonu | uwaga w wyniku, bez zmiany oceny | progi wlasciciela to pamiec i blok |
| Test po wgraniu | Zgaszony ekran w czasie ciszy | tez przerywa test | jedna prosta zasada: strona zniknela, test niewazny |
| Test po wgraniu | Podglad klatki w trakcie | wstrzymany razem z reszta strony | 500 zapytan stanu co 3 s to mniej niz zwykle uzycie (stan co 3 s i klatka co 1 s) |
| Test po wgraniu | Symulator | cisza 5 s, zapytania co 20 ms, liczby udawane i stale | 30 minut czekania na udawane liczby nic by nie sprawdzilo |

## Kolejka z 11.12.2026 (stan 9c569bc na tablicy, praca na gałęzi firmware, nic na main)

| Punkt | Pytanie | Wybor | Powod |
|---|---|---|---|
| 1. Pasek | Przyczyna szarpania WIG20 i MAG 7 | Te ekrany rysowały 10 klatek/s (pętla: reszta ekranów 100 ms), a pasek idzie 22 diody/s: krok 2-3 diody naraz, nierówny. Pomiar czasów klatek (28 ms) był dobry, bo klatki były rzadkie, nie wolne | wzór położenia był poprawny; zła była częstotliwość klatek |
| 1. Pasek | Wspólny komponent | `core/strip_motion` (klasa `StripMotion`: wzór z czasu ekranu, pauza i tempo, ciągłość po zmianie długości) dla Notowań, WIG20 i MAG 7; dawny kod z day_screen.cpp przeniesiony bez zmiany zachowania | jedna implementacja zamiast dwóch |
| 1. Pasek | Prędkość | Notowania zostają 28 diod/s, WIG20 i MAG 7 22 diody/s (stałe `kTickerSpeed`, `kSpolkiTickerSpeed`), nie ujednolicam do 22 | 28 to wzorzec makiety F1 (wzorce golden piksel w piksel), 22 to makieta spółek; zmiana to decyzja o wyglądzie. Jedna stała w jednym miejscu, jeśli chcesz zmienić |
| 1. Pasek | Równe odstępy | `frameWaitMs` (core/render): pętla klatek śpi do następnej granicy diody paska (`stripStepWaitMs`), czyli co 45/46 ms przy 22/s i 35/36 ms przy 28/s, zamiast stałych 33/100 ms. Pauza i tempo 0,5x/2x Notowań zostają przy 33 ms | każda klatka to dokładnie jedna dioda; stały odstęp nie dzieli się przez okres diody i daje kroki 0/1 w nierównych odstępach |
| 1. Pasek | Własny napis na pasku | `drawStripText` (text_screen.cpp) zostaje osobną implementacją | to napis użytkownika, nie notowania; do ujednolicenia w etapie stabilizacji (raport) |
| 2. Rysowanie | Przyczyna niewidocznej kreski | Stary kod: pierwsze dotknięcie tylko otwierało sesję i czekało na sieć (`await start()`), rysowało się dopiero od następnego dotknięcia; płótno z tablicy po otwarciu sesji nadpisywało lokalne kreski (`pix.set`, `kolejka.zeruj`). Nie umiem sprawdzić iOS Safari na żywo: zachowania Safari (Pointer Events, `touch-action`, `passive:false`) są w kodzie, test jest na udawanym DOM | zgłoszenie: kreska się zapisywała, ale nie było jej widać pod palcem |
| 2. Rysowanie | Nowy układ | `Pedzel` (rysuj.js): punkt rysuje się synchronicznie w zdarzeniu dotyku (przemalowanie prostokąta odcinka), sesja otwiera się w tle, kreski czekają w kolejce i po pobraniu płótna z tablicy są na nim rysowane ponownie, paczki co 60 ms (limit tablicy 20/s), pierwsza od razu; bez Pointer Events działa zdarzenie dotyku; prostokąt sceny liczony raz na dotknięcie | kreska niezależna od sieci; opóźnienie na tablicy = do 60 ms + zapytanie, w teście symulatora pierwsza paczka po 64 ms |
| 2. Rysowanie | Gdy rysuje inny telefon | dotknięcie tylko próbuje otworzyć sesję i nic nie rysuje lokalnie | kreska, która nigdy nie dojdzie na tablicę, byłaby myląca |
| 2. Rysowanie | Pojedyncza kreska po błędzie `seq` | niewysłane pociągnięcia zostają (`zeruj(seq, true)`), operacje cofnij i wyczyść giną | płótno z tablicy jest prawdą, kreski użytkownika nie znikają; skutek uboczny: powtórzona linia może dać dodatkowy krok cofania |
| 3. Pierwsza klatka | Przyczyna i zmiana | Mapa liczy 8192 diod w jednej klatce co minutę i przy wejściu, niebo F5 przy wejściu robi całe przejście (`!near` w `currentPass`). Teraz `prewarmCaches` (core/render) składa mapę na następną minutę (od 15. sekundy) i niebo F5 (tylko w sezonie świątecznym) po jednym wierszu, w wolnej chwili klatki, gdy zmieści się jeszcze jeden wiersz (oszacowanie czasu wiersza z poprzednich); wejście = kopiowanie bufora. Ten sam obraz co bezpośrednie liczenie (test) | na renderze, bez nowego zadania: stos i pamięć wewnętrzna bez zmian, bez wyścigów. Skutek uboczny: ekrany z paskiem (Notowania, WIG20, MAG 7) nie mają luzu i nie przygotowują nic, więc po długim siedzeniu na nich pierwsza klatka mapy może jeszcze liczyć się w całości |
| 3. Pierwsza klatka | Czego nie zrobiłem | Księżyc i niebo (etap 0 monolityczny, 759 ms) i Układ Słoneczny (686 ms) nadal liczą się w pierwszej klatce; nie mierzyłem czasu na tablicy (komputer jest 500-1000 razy szybszy, test liczy wywołania pełnego liczenia, nie milisekundy) | wymagałoby podziału `moonState` i `drawSolarEvening` na etapy albo zadania w tle z drugim buforem; do decyzji w raporcie |
| 4. Stos | Pomiar per ekran | po każdej klatce `uxTaskGetStackHighWaterMark` loopTask; spadek najmniejszego zapasu liczy się ekranowi, który właśnie rysował (pole `stackFree` w `ScreenTiming`: zapas po jego ostatniej klatce, która go obniżyła; ekran z najmniejszą liczbą jest sprawcą); Diagnostyka: wiersz "Stos rysowania (loopTask) per ekran" z oznaczeniem "PONIŻEJ 4 KB: poprawka" | zapas stosu spada tylko w klatce, która poszła głębiej niż dotąd, więc ekran z największym spadkiem jest sprawcą; na komputerze nie da się zmierzyć stosu Xtensa, więc wskazanie sprawcy dopiero z tablicy |
| 5. Pamięć po zerwaniu WiFi | Przyczyna | każdy powrót WiFi robił `MDNS.end()` + `MDNS.begin()` (po zerwaniu 2 s też): to jedyna rzecz po powrocie sieci, która alokuje i zwalnia w pamięci wewnętrznej; 34 bloki zostały na stałe (507 -> 541) | podejrzenie, nie dowód: nie mam tablicy |
| 5. Pamięć po zerwaniu WiFi | Zmiana | mDNS restartuje się po powrocie WiFi tylko po przerwie od 10 s (`kMdnsRestartMinDownMs`) albo przy zmianie adresu IP; krótkie zerwanie zostawia ogłaszanie ESP-IDF. Test: 50 zerwań po 2 s = 0 restartów mDNS, 50 po 20 s = 50 restartów i stan bez narastania. Diagnostyka: wiersz "mDNS: ponowne uruchomienia zmierzone N, razem wolna pamięć ... B" | po krótkim zerwaniu ESP-IDF sam ogłasza po powrocie interfejsu (do sprawdzenia na tablicy: czy tablica.local odpowiada po zerwaniu 2 s); netto realnej sterty z tablicy dopiero po wgraniu |
| 6. Pomiar pilota | Netto po ciszy | liczba tylko przy wszystkich gniazdach zamkniętych i po TIME_WAIT; przy otwartych "pomiar niemożliwy: N gniazd otwartych"; dawny wynik przy otwartych gniazdach usunięty | wynik przy otwartych gniazdach dawał fałszywe liczby (-4620 B, +688 B) |
| 7. Błąd pobrania | "wynik 2" w historii | to `kNotModified`, czyli HTTP 304: norma, nie błąd (parsowanie 0 jest wtedy oczekiwane); wiersz historii mówi teraz "wynik: bez zmian (norma) (HTTP 304)" | stary zapis liczbą 0/1/2 był nieczytelny |
| 7. Błąd pobrania | Przyczyna ostatniego błędu | tekst przyczyny zostaje po późniejszych udanych pobraniach (Diagnostyka: "Przyczyna ostatniego nieudanego pobrania"), z kodem HTTP i brakiem tokenu jako osobną przyczyną | stary kod kasował przyczynę po pierwszym sukcesie; przyczyny błędu z 10.12 00:07 nie da się odtworzyć (zostało 5 ostatnich wierszy historii), poprawka działa od następnego błędu |

## Stabilizacja 12.12.2026 (punkty 1, 2, 5, 6, 8, 9, 10)

| Punkt | Pytanie | Wybor | Powod |
|---|---|---|---|
| 6 | Jak zwiekszyc zapas odpowiedzi stanu | listy Diagnostyki pod osobnym adresem `/api/diagnostyka`, pobierane tylko przy rozwinietej sekcji | zapas w tescie najwiekszego stanu 12 958 B (cel 4 KB), ten sam bufor, bez nowych alokacji |
| 5 | Jak dzielic `main.cpp` | `main.cpp` (start), `fetch_task` (pobieranie), `frame_loop` (klatka), `frame_report` (stan dla pilota) | kazdy plik ma jedno zadanie, kod przeniesiony bez zmian logiki |
| 8 | Ktore znaleziska cppcheck zatrzymuja CI | tylko martwy kod i bledy, bez uwag o stylu | prosba dotyczyla martwego kodu; reszta to szum |

## Zlecenie z 15.12.2026 (sanie, kalendarz, lista wydania)

| Punkt | Pytanie | Wybor | Powod |
|---|---|---|---|
| Sanie | O ile wydluzyc przelot | o 38 diod drogi przy tej samej predkosci (ogon iskier ma 37 diod): 18,5 s zamiast 15,5 s, w swieta 11,3 s zamiast 9,5 s | ostatnia iskra zjezdza za brzeg przed koncem przelotu; okres bez zmian |
| Sanie | Tryb makiety (przelot za przelotem) | bez zmian | wydluzenie nakladaloby kolejne przeloty, a wzorzec golden dla tego trybu jest z makiety |
| Sanie | Wzorzec golden w zwyklym trybie | odstepstwo w `tools/podglad/makieta_f5.js` (czwarte), makieta w design/ nietknieta | przelot w kilku wzorcach swiatecznych wypada w nowym ogonie |
| Kalendarz | Fed: data protokolu 9.12 | zostaje bez daty z `oczekiwana` 30.12 | strona Fed podaje regule (3 tygodnie po decyzji), ale nie date; przypomnienie dziala dalej |
| Kalendarz | Pozostale 7 pozycji | tylko adnotacja zrodla i terminu ponownego sprawdzenia | oficjalne strony nie mialy dat na 15.12.2026; PKO BP, Orlen, Allegro i spolki WIG20 (dywidendy) nie sprawdzone, brak adresow w repo |

## Blokady

Tu zapisuje sie punkty kolejki, ktore utknely (czerwone CI po 2 probach, brak dostepu, decyzja z listy "pytaj"). Punkt jest pomijany, praca idzie dalej.

| Punkt | Co utknelo | Co probowano | Czego potrzeba |
|---|---|---|---|
