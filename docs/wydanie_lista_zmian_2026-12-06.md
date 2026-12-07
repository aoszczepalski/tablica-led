# Lista zmian do wydania (6.12.2026)

## Poprawka OTA w portalu

**Co:** trzy zmiany w portalu ustawień (`/aktualizuj` i `/wgraj`), cała logika decyzji w `firmware/logika/ota_zasady` z testami `tests/test_ota_zasady.cpp`, `portal.cpp` tylko ją woła:
- Odmowa zapisu, gdy działająca wersja czeka na potwierdzenie (`ESP_OTA_IMG_PENDING_VERIFY`): komunikat "Bieżąca wersja jeszcze nie została potwierdzona. Zapis nadpisałby jedyną znaną dobrą kopię. Poczekaj kilka minut po starcie albo uruchom ponownie." Do drugiego slotu nie trafia żaden bajt (przy `/wgraj` decyzja przed `Update.begin`, przy `/aktualizuj` przed połączeniem z WiFi).
- `/aktualizuj` instaluje tylko wersję nowszą. Skrót commitu nie ma kolejności, więc doszedł numer wydania: numer przebiegu workflow `firmware` (`GITHUB_RUN_NUMBER`) jako `NUMER_WERSJI` w programie (`firmware/wersja.py`) i `numer` w `wersja.json` (`firmware/wydanie.py`). Ten sam skrót lub ten sam numer: "Masz najnowszą wersję". Starszy lub brak numeru w opisie: odmowa, bez zmian. Program zbudowany lokalnie ma numer 0 i uznaje każde wydanie za nowsze.
- Powrót do starszej wersji tylko osobnym przyciskiem **Zainstaluj starszą wersję** z ostrzeżeniem i polem potwierdzenia (puste, wymagane). **Wgraj plik** wymaga zaznaczenia potwierdzenia, bo wersji pliku nie znamy.

**Dlaczego:** znalezisko z `docs/22_c2_aktualizacja_z_pilota.md`: zapis tuż po aktualizacji (BOOT 3 s) nadpisywał jedyną znaną dobrą kopię, a równość skrótu pozwalała zainstalować starszą wersję.

**Co sprawdzić w portalu (sprzęt, niesprawdzone):**
1. Zaraz po aktualizacji przez WiFi, przed upływem 5 minut: BOOT 3 s, **Pobierz i zainstaluj nowszą** oraz **Wgraj plik** (z zaznaczonym potwierdzeniem) dają komunikat o niepotwierdzonej wersji, wersja po restarcie bez zmian.
2. Po potwierdzeniu (Diagnostyka: "potwierdzona"): przy tej samej wersji "Masz najnowszą wersję"; po opublikowaniu nowszego wydania instalacja przebiega.
3. Przycisk **Zainstaluj starszą wersję** bez zaznaczonego pola nie wysyła formularza; z polem instaluje opublikowane wydanie (do próby trzeba mieć w internecie wydanie o niższym numerze niż w tablicy).
4. Pierwsze wydanie z tą poprawką musi być wgrane kablem albo starym mechanizmem (stary program nie zna numeru); `wersja.json` ma od teraz pole `numer`.

**Niekompilowane lokalnie:** `portal.cpp` i skrypty PlatformIO (kompiluje je tylko workflow `firmware`). Logika i strona ustawień są w testach na komputerze.

## (sekcje z gałęzi rysowania)

Ten plik ma w gałęzi `firmware` inne sekcje (Pilot 2.0 i poprawki). Przy scalaniu zachować tamte i dopisać poniższą.

## Rysowanie (C11)

**Co to jest.** Rysowanie palcem z telefonu na tablicy: sekcja "Rysowanie" na stronie pilota i kafel RYSOWANIE (grupa Inne). Płótno 128 x 64, 14 kolorów i własny, grubość 1-3, gumka, cofnij i ponów (50 kroków), wyczyść (dwa dotknięcia), pełny ekran z obrotem. Do 16 zapisanych rysunków (nazwa do 16 znaków) plus "Szkic", który zapisuje się sam po 10 minutach bez rysowania. Na czas (15 min, 1 h, 3 h) tablica pokazuje bieżące płótno, na stałe tylko zapisany rysunek (wraca po restarcie). Rysuje jeden telefon naraz, drugi widzi "Rysuje inny telefon". Rysunek jest poza pokazem wszystkich ekranów i poza planem doby. Ogranicznik prądu działa bez wyjątku, telefon pokazuje tylko ostrzeżenie z miernikiem.

**Wymaga wgrania** (firmware: `rysowanie.cpp`, `pilot_serwer.cpp`, `main.cpp`, `pamiec.cpp`; rdzeń: ekran `kDrawing`, wiersz `inne.rysowanie` zaprogramowany; strona pilota jest we flashu). Nowe pliki w pamięci plików: `/r/NN.rys` (do 24 624 B każdy, razem najwyżej ok. 400 KB). Klucz NVS `rysnr`.

**Co sprawdzić w Diagnostyce** (po wgraniu, przed pierwszym rysowaniem i po)
1. Pamięć wewnętrzna: "najmniejsza wolna" i "największy blok" zapisać przed. Wykonać 100 pociągnięć palcem (paczka co ok. 80 ms), zapisać po: różnica ma być 0 KB. Linie "pamięć pilota": netto po serii zapytań (`settledNet`) bez trendu w dół.
2. Stan pilota: `/api/stan` ma pola `rysS`, `rysN`, `rysP`, `rysK`; rozmiar stanu najwyżej 15,6 KB z 20 KB (zapas ponad 4 KB).
3. Czas klatki ekranu RYSOWANIE w Diagnostyce (`Rysowanie: ... ms`): ekran bez animacji, powinien być jak inne ekrany statyczne. Zapis rysunku (24 KB we flashu) może raz pominąć klatkę.
4. Brak restartów nadzorcy i brak wpisów o awarii po godzinie rysowania.

**Co sprawdzić na iPhonie (Safari, strona dodana do ekranu początkowego i w karcie)**
1. Dotyk: rysowanie nie przewija i nie powiększa strony, gest "wstecz" od krawędzi nie przeszkadza w pełnym ekranie.
2. Pełny ekran w pionie z obrotem płótna: kreska idzie tam, gdzie palec; obrót wyłączony przyciskiem "Obróć" też działa. Pasek adresu nie zasłania narzędzi (100dvh).
3. Paleta w pełnym ekranie przewija się palcem w bok; własny kolor (wybierak systemowy) działa.
4. Cofnij i Ponów po kilku pociągnięciach, "Wyczyść" wymaga dwóch dotknięć.
5. Zapis rysunku, zamknięcie karty, otwarcie z listy, usunięcie (dwa dotknięcia); restart tablicy: rysunek "na stałe" wraca.
6. Dwa telefony: drugi ma widzieć "Rysuje inny telefon" i nie psuć rysunku; po 10 minutach bez rysowania drugi może zacząć, a pierwszy rysunek jest w Szkicu.
7. Bardzo jasny rysunek (biała plama): ostrzeżenie z miernikiem, tablica przyciemnia całość, prąd nie przekracza limitu 3,5 A.

**Test pamięci 500 poleceń** (`tests/test_wytrzymalosc.cpp`, test `rysowanie_500_polecen_i_cykle_sesji_netto_zero_pamiec_wewnetrzna_bez_zmian`, uruchamia go `tools/testy.py`): 500 poleceń `/api/rysuj`, zapis i wczytanie rysunku, 50 cykli sesji. Wynik 6.12.2026: netto 0 B, 0 alokacji w pętli, pamięć wewnętrzna +0 B, sesja 294 912 B w PSRAM (płótno 24 576 + cofanie 262 144 + bufor roboczy 8 192), rysunek na stałe 24 576 B. To wynik na komputerze (licznik `operator new`, bloki od 2048 B jako PSRAM), na tablicy sprawdza go punkt 1 powyżej.

**Zmiany wspólne**: `/api/stan` ma cztery nowe pola (39 B). Strona pilota ma nowy skrypt `/rysuj.js` (osobna trasa, bo polityka treści pozwala tylko na skrypty z własnego adresu). Nowe zapytania: `/api/rysuj`, `/api/rysuj/sesja`, `/api/plotno`, `/api/rysunki` i `/api/rysunki/zapisz`, `otworz`, `usun`, `stale`. Test 14 dób i wzorce golden bez zmian. Symulator `/pilot/` też rysuje (bez trwałości).

**Niesprawdzone**: wszystko na sprzęcie; kompilacja `rysowanie.cpp`, `pilot_serwer.cpp`, `main.cpp`, `pamiec.cpp` dopiero w CI; dotyk na iPhonie; czas `GET /api/plotno` przez WiFi; trwałość flasha przy częstym zapisie Szkicu (zapis tylko po 10 minutach bezczynności i po "Zakończ rysowanie").


## Diagnostyka po 4 h 33 min: pamięć, pilot, kalendarz, pasek i pogoda (6.12.2026, wydanie aef37bd)

**Co zrobiono (kod, niewgrany na sprzęt; kompilacja g++ tylko w CI):**

1. **Powolny ubytek pamięci wewnętrznej.** Przyczyna w kodzie: listy Diagnostyki (historia pamięci co 10 min, 18 wpisów; ostatnie pobrania, 5; etapy startu; zacięcia) były `std::string` tworzonymi dopiero przy pierwszym użyciu slotu, każdy osobnym blokiem w pamięci wewnętrznej (napisy poniżej 2 KB nie idą do PSRAM), w trzech kopiach (`main.cpp`, stan pętli `PilotStatus`, bufor pilota `StatusBuffer`). To zgadza się z odczytem: zajęte bloki rosły o 24 do 180 min (18 wpisów historii) i potem stałe, wolna pamięć spadła o kilka KB, "po pobraniu" -1 KB na pobranie aż do zapełnienia listy ostatnich pobrań (5 pobrań, 31 KB stałe). Poprawka: stałe sloty zarezerwowane raz na starcie w PSRAM (`firmware/logika/tekst_pierscien.h`, `LineList::reserve`, `PilotStatus::reserveDiagnostics`), `ModelInPsram` z licznikiem zagnieżdżeń (`firmware/src/tablica/pamiec_modelu.h`). Dodatkowo: zbieranie odpowiedzi HTTP jednym blokiem (`firmware/logika/odpowiedz_http.h`, dawniej ok. 7 realokacji poniżej 2 KB na pobranie), nagłówek `Authorization` z bufora na stosie, `configTime` (SNTP) najwyżej co 2 h.
2. **Pilot dalej traci pamięć.** Hipoteza z kodu: okno pomiaru było za krótkie. TIME_WAIT w lwIP trwa 2 x MSL = 120 s (MSL domyślnie 60 s), a "po ciszy" mierzyliśmy po 70 s, więc -4,8 KB po 93 zapytaniach to jeszcze nie zwolnione połączenia, nie wyciek. Okno zmienione na 130 s. Doszedł licznik, kto zamyka połączenie pierwszy (`close_fn`): klient (bez TIME_WAIT u nas) czy serwer (TIME_WAIT u nas). `Connection: close` NIE dodane (powód w `docs/decyzje_bez_pytania.md`: przeniosłoby TIME_WAIT na tablicę przy każdym zapytaniu).
3. **Kalendarz odkładany.** Progi zgody pamięci dla plików dodatkowych: wolne 26 KB (było 36), największy blok 16 KB (było 20); z kosztu połączenia 11 KB i bloku w trakcie 9 KB (`firmware/logika/pliki_dodatkowe.h`). F8 bez zmian.
4. **Ekran.** Pasek Notowań: po pobraniu nowych danych długość paska się zmienia, a wzór "czas ekranu modulo długość" przesuwał pasek o (liczba okrążeń x różnica długości), stąd "znowu WIG od nowa". Teraz pasek płynie dalej od bieżącego miejsca (`core/screens/day_screen.cpp`). Brak pogody: gdy Open-Meteo milczy ponad 3 h, automat wstawiał ostrzeżenie "BRAK: POGODA" i pustą pogodę "teraz"; teraz bierze temperaturę z zapisanej prognozy godzinowej (do 24 h, ostrzeżenie dopiero po 12 h), a tablica zatrzymuje poprzednią pogodę do 6 h, gdy nowy plik jej nie ma (`carryOverWeather`).

**Testy:** `tests/test_wytrzymalosc.cpp` (`pobieranie_200_cykli_wszystkich_plikow_netto_zero_w_pamieci_wewnetrznej`: 200 cykli dane.json, spolki, kalendarz, heat, diagnostyka i stan pilota, pamięć wewnętrzna netto 0 B i 0 nowych bloków; `pierscien_tekstu_*`, `wiersze_stanu_po_rezerwacji_*`, `pobieranie_*zbieranie_tresci*`), `tests/test_pliki_dodatkowe.cpp` (progi), `tests/test_pasek_pogoda.cpp` (pasek, pogoda), `pipeline/testy/test_automat.py` (pogoda z prognozy).

**Czego test na komputerze NIE pokazuje:** prawdziwego największego bloku sterty ESP-IDF (test pilnuje warunku koniecznego: liczba i suma żywych bloków wewnętrznych nie rosną), TIME_WAIT i zachowania `esp_http_server`, mbedTLS i lwIP.

**Co odczytać w Diagnostyce po wgraniu (sprzęt, niesprawdzone):**
1. Pamięć co 10 minut: "wolne" ma być stałe od pierwszych minut (bez zjazdu o ok. 5 KB przez pierwsze 3 godziny); "bloki zajęte" bez wzrostu po starcie. Odczyt po 4-5 godzinach, tak jak ostatnio (najmniej od startu było 14 KB, wolne 31 KB, największy blok 20-22 KB).
2. "Po pobraniu wolne" w kolejnych pobraniach: bez spadku o 1 KB na pobranie.
3. Pilot: seria zapytań (np. 90 odświeżeń), potem 130 s ciszy bez dotykania pilota: "po 130 s ciszy" bliskie 0 (do ok. 1 KB). Jeśli nadal wyraźnie ujemne, nowy wiersz "zamknięcia połączeń pilota" mówi, czy zamykał serwer (wtedy TIME_WAIT u nas, trzeba ograniczyć zamykanie przez serwer) czy klient (wtedy to nie TIME_WAIT, szukać w httpd i lwIP).
4. Kalendarz: wiersz pobierania kalendarza ma nie pokazywać kolejnych odłożeń przy wolnych 31 KB i bloku 21-22 KB. Jeśli koszt połączenia przy 26 KB wolnych zepchnie "najmniej od startu" poniżej 12 KB, podnieść próg do 30 KB.
5. Pasek Notowań: po pobraniu nowych danych (zmiana "DANE Z", nowa cena) pasek nie cofa się na początek. Pogoda: kafel temperatury zostaje przy chwilowym braku Open-Meteo; w uwagach automatu "pogoda teraz z prognozy sprzed N h".

## Własny napis i odliczania (C5, 7.12.2026, na sprzęcie nieuruchomione)

**Zmiany:**
- Strona pilota ma sekcję **Napis i odliczanie**: napis do 40 znaków w 4 kolorach (bursztyn, biały, błękit, żółty) oraz do 3 odliczań do daty (nazwa do 16 znaków). Polskie znaki zamieniane na litery bez ogonków, tablica sprawdza tekst jeszcze raz.
- Napis można dać na pasek Notowań (15 min, 1 h, 3 h, 24 h) albo na pełny ekran (kafel **NAPIS I ODLICZANIE** w grupie Inne, także w planie doby). Odliczania mogą też jechać w pasku notowań; dzień po dacie znikają.
- Zapis w pamięci nieulotnej: klucze `napis` (do 45 B) i `odlicz` (do 76 B), każdy z sumą kontrolną.
- Poprawka znaleziona przy okazji: serwer pilota miał miejsce na 24 trasy, a tras było 26 od czasu rysowania, więc `/api/paruj` i `/api/wyloguj` by się nie zarejestrowały (parowanie z telefonem by nie działało). Teraz liczba wynika z tabeli.

**Co odczytać w Diagnostyce:** wiersze pamięci (wewnętrzna wolna i największy blok) przed i po kilku zapisach napisu; oczekiwana różnica ok. 0. Wiersz czasu rysowania ekranu 13 (napis) i, jak zwykle, powód ostatniego restartu.

**Co przetestować na iPhonie (Safari):**
1. Sparuj telefon od nowa (sprawdzenie poprawki tras).
2. Wpisz napis z polskimi znakami i emoji: podgląd "Na tablicy: ..." ma zgadzać się z tablicą.
3. Zapisz, daj na pasek na 15 min, potem **Zdejmij z paska**; daj na pełny ekran na 15 min i na stałe.
4. Dodaj 3 odliczania (jedno na dziś), usuń jedno; sprawdź wybór daty w polu iOS.
5. Odłącz zasilanie i włącz: napis i odliczania zostają, napis na pasku nie wraca.
6. Na panelu: czytelność małego układu (5 wierszy) i beżowej daty przy nocnej jasności.

## Alarmy cen (C6, 7.12.2026, na sprzęcie nieuruchomione)

**Zmiany:**
- Sekcja **Alarmy cen** na stronie pilota: próg górny i dolny dla 20 pozycji paska. Alarm zapala się raz po przekroczeniu, uzbraja ponownie po cofnięciu ceny o 0,5% progu, znika też po 6 godzinach albo przyciskiem **Skasuj alarm**. Próg już przekroczony przy ustawieniu jest cichy (strona o tym mówi).
- Na ekranie Notowania baner zastępuje pasek: trójkąt w górę lub w dół, nazwa, cena, próg; kilka alarmów zmienia się co 3 s. Nie miga.
- Stare, zamrożone albo niedostępne dane: żadnych nowych alarmów i żadnego uzbrajania, baner zostaje z żółtą ceną i datą. Tylko dane z `dane.json`, bez nowych źródeł.
- Progi w pamięci nieulotnej (klucz `alarmy`, do 206 B, z sumą kontrolną), stany tylko w pamięci roboczej.

**Co odczytać w Diagnostyce:** wiersz "Alarmy cen: pozycje z progami N, wstrzymane przez stare dane M, wywołane K"; pamięć wewnętrzna (wolna i największy blok) przed i po ustawieniu progów, oczekiwana różnica ok. 0.

**Co przetestować na iPhonie (Safari):**
1. Rozwiń **Alarmy cen**, dodaj pozycję: ceny na liście mają zgadzać się z paskiem. Wpisz próg z przecinkiem (klawiatura dziesiętna).
2. Próg tuż nad bieżącą ceną BTC: po następnym pliku z wyższą ceną baner na tablicy i karta na stronie. **Skasuj alarm**.
3. Próg już przekroczony: ostrzeżenie przed zapisem, brak alarmu.
4. Restart tablicy: progi zostają, banery nie wracają.
5. W weekend: pozycje giełdowe "DANE STARE: wstrzymany" albo gotowe wg reguł świeżości paska, bez nowych alarmów.
6. Na panelu: czytelność F3 w banerze i bursztynowego pasma przy nocnej jasności.

## Aktualizacja programu z pilota (C2, 7.12.2026, na sprzęcie nieuruchomione)

**Zmiany:**
- Sekcja **Aktualizacja programu** na stronie pilota (przed Diagnostyką): **Sprawdź aktualizacje**, karta nowego wydania (wersja, numer, data, rozmiar, skrócona suma SHA-256, opis), **Zainstaluj**, czterocyfrowy kod z panelu, postęp i **Przerwij**.
- Tablica pobiera tylko z naszych wydań (ten sam adres co portal). Telefon nie wysyła pliku ani adresu.
- Przed przełączeniem: zgodny rozmiar, suma SHA-256 i sprawdzenie obrazu, numer wydania większy od obecnego, bieżąca wersja potwierdzona, największy wolny blok pamięci wewnętrznej co najmniej 21 KB.
- Zerwane pobieranie, 3 kolejne przekroczenia czasu odczytu, zła suma, zły rozmiar, **Przerwij** albo ponad 5 minut: zapis porzucony, działająca wersja zostaje aktywna, nic się nie zmienia. Wznawiania w połowie nie ma, nową próbę można zacząć po 2 minutach.
- Panele są czarne od rozpoczęcia zapisu do restartu.
- `wersja.json` w wydaniu ma nowe pola: `rozmiar`, `sha256`, `czas`, `opis` (opis pisany ręcznie w `firmware/opis_wydania.txt`, pierwszy wiersz, do 80 bajtów; **przed każdym wydaniem warto go zmienić**). Instalator przez kabel i portal działają jak dotąd, workflow bez zmian.
- Bez podpisu Ed25519: zaufanie opiera się na TLS i koncie GitHub (`docs/22`).
- Tablica partycji, bezpieczniki układu i instalator przez kabel bez zmian: cofnięcie wersji kablem działa jak dotąd.

**Pierwsze wydanie z C2 trzeba wgrać portalem (BOOT 3 s) albo kablem.** Z pilota da się instalować dopiero następne. Wydania bez pól `rozmiar` i `sha256` tablica odrzuca jako niepełne.

**Ryzyko do sprawdzenia:** próg 21 KB. Diagnostyka po 4,5 h pracy pokazywała największy blok ok. 20-22 KB, więc instalacja może być odmawiana, dopóki tablica nie zostanie uruchomiona ponownie (strona pokazuje wtedy zmierzoną wartość). Progu nie obniżać bez pomiaru.

**Co odczytać w Diagnostyce:** przed instalacją największy wolny blok pamięci wewnętrznej i wolny stos pobierania; po restarcie nową wersję, partycję (zmienioną na drugą), stan "do potwierdzenia" przez 5 minut, potem "potwierdzona", i wpis "aktualizacja z pilota: ..." w dzienniku. Po nieudanej próbie: wpis z nazwą błędu i procentem, wersja bez zmian.

**Co przetestować na iPhonie (Safari):**
1. Rozwiń **Aktualizacja programu**, **Sprawdź aktualizacje**: przy braku nowego wydania "Masz najnowszą wersję".
2. Po opublikowaniu nowszego wydania: karta z opisem, **Zainstaluj**, na panelu kod, wpisanie kodu (klawiatura numeryczna). Panele gasną, po restarcie strona pisze o nowej wersji i potwierdzeniu.
3. Zły kod trzy razy: blokada na minutę.
4. W trakcie pobierania wyłącz router albo naciśnij **Przerwij**: komunikat, a po restarcie tablicy wersja bez zmian.
5. Próba w ciągu 5 minut po aktualizacji: odmowa z licznikiem do potwierdzenia.
6. Zgaś ekran telefonu w trakcie: instalacja trwa dalej, po powrocie strona pokazuje stan.

**Niekompilowane lokalnie:** `aktualizacja_sprzet.cpp`, zmiany w `main.cpp`, `pilot_serwer.cpp` i `portal.cpp` (pełną kompilację robi tylko workflow `firmware`; nowy plik sprzętowy sprawdzony lokalnie tylko na zaślepkach nagłówków).
