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

## Blokady

Tu zapisuje sie punkty kolejki, ktore utknely (czerwone CI po 2 probach, brak dostepu, decyzja z listy "pytaj"). Punkt jest pomijany, praca idzie dalej.

| Punkt | Co utknelo | Co probowano | Czego potrzeba |
|---|---|---|---|
