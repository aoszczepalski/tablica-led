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

## Blokady

Tu zapisuje sie punkty kolejki, ktore utknely (czerwone CI po 2 probach, brak dostepu, decyzja z listy "pytaj"). Punkt jest pomijany, praca idzie dalej.

| Punkt | Co utknelo | Co probowano | Czego potrzeba |
|---|---|---|---|
