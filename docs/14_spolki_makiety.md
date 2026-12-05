# Makiety ekranów SPOLKI (WIG20 i MAG 7)

**Stan 5.12.2026: makiety zaakceptowane przez właściciela. Rdzeń C++, golden i pipeline nie ruszone.** **Obrazki w `docs/img/spolki_*.png` są na danych PRZYKŁADOWYCH (zmyślonych): tickery są prawdziwe, ale kursy, zmiany, wagi i kapitalizacje wymyślone i nie odpowiadają żadnym notowaniom.** Wersje na prawdziwych danych (zebrane jednorazowo 5.12.2026) są prywatne, poza publicznym repo.

## Pliki

- Makiety (diody 128x64, 6 pikseli na diodę): `spolki_wig20.png`, `spolki_m7.png` (po zamknięciu sesji, dane świeże), `spolki_wig20_2.png`, `spolki_m7_2.png` (inny moment: zegar, kreska i pasek przesunięty o 330 diod).
- Świeżość (te same dane, inny zegar): `spolki_wig20_szary.png`, `spolki_m7_szary.png` (poniedziałek po zamknięciu, dzisiejsze zamknięcie niepobrane), `spolki_wig20_zolty.png`, `spolki_m7_zolty.png` (wtorek, dwie sesje wstecz).
- Dywidenda: `spolki_m7_dyw.png` (migawka z dnia odcięcia dywidendy, pasek pokazuje `DYW`).
- Kontrola dla osoby słabo rozróżniającej czerwień i zieleń: `spolki_deutan.png` (symulacja deuteranopii jak `kolory_po_deutan.png`).
- Dane przykładowe: `tools/podglad/dane_spolki_przyklad.json` i `dane_spolki_przyklad_dyw.json` (pole `"przyklad": true`), generuje je deterministycznie `tools/podglad/generuj_przyklad_spolki.py`. Pokazane celowo: spółka bez danych (`B/D`), rekord (`TERAZ`), dzień odcięcia dywidendy (`DYW`), zmiana spoza skali paska MAG 7.
- Skrypty: `makieta_spolki.js` (rysunek czcionkami F5 i F3 z rdzenia makiet), `spolki_makieta.py --przyklad` (PNG do `docs/img` z danych przykładowych), `zbierz_spolki.py` (jednorazowy zbiór prawdziwych danych; wtedy `spolki_makieta.py` zapisuje PNG tylko do `build/spolki_prywatne`, nigdy do `docs/img`). Pliki `dane_spolki_makieta*.json` z prawdziwymi danymi są w `.gitignore`: licencje GPW Benchmark, archiwum GPW i Yahoo niejasne.

## Układ

Ekran WIG20 (dane po sesji GPW, przeliczenie po 17:05):
- y0: `WIG20` F5 niebieski, `1M` F5 beż, czas kursów F3 (np. `PT 17:00`, niebieski), zegar HH:MM F5 niebieski i :SS F3 `#3a7fc0`.
- y8: tracker indeksu WIG20 `Y M W D` na całą szerokość (cztery komórki po 32 diody: litera F3, strzałka 3x2, zmiana ze znakiem i %). Od 10% bez części dziesiętnej.
- y14: kreska sekundnika, taka jak pasek minuty na Notowaniach (tło `#262626`, wypełnienie 28% niebieskiego, główka `#9fdcff`).
- y17-49: siatka 4 kolumny x 5 wierszy, 20 spółek od największej wagi (waga GPW Benchmark), wiersze co 7 diod (F3 ma 5 wierszy), 2 diody marginesu nad i pod. Komórka: ticker F3 przy lewej krawędzi, zmiana 1M ze znakiem F3 przy prawej (bez strzałek, decyzja właściciela). Słabe pionowe linie w odstępach kolumn. Brak wiarygodnych danych to `B/D`.
- y52: linia `#262626` jak na Notowaniach. y55: pasek przewijany F5: `TICKER kurs Y M W D ATH` (ta sama kolejność co w trackerze). ATH to `ATH -x%` (od 10% bez dziesiętnych), przy rekordzie `TERAZ` bursztyn. Strzałki 3x2 przy Y M W D. Zmiany i ATH z kursów korygowanych o dywidendy i splity, kurs nominalny. W dniu odcięcia dywidendy po ATH stoi `DYW` (biały).

Ekran MAG 7 (po sesji USA): ten sam nagłówek (`MAG7 1M PT 22:00`), tracker koszyka ważonego kapitalizacją, kreska y14. Dwie kolumny 4+3 (wiersze co 9 diod, y16-49): ticker F5, pasek 1M (skala +-15%, 12 diod na stronę, oś zera `#3a3a3a`, poza skalą pełny pasek z białą kreską na końcu), zmiana 1M F3. W wolnym miejscu prawej kolumny `M7 xx.x BLN $` w F3, wyśrodkowane (kapitalizacja M7 liczona z kursu i liczby akcji; F3 nie ma znaku `$`, makieta dopisuje go lokalnie, do dodania w czcionce rdzenia jak `&`). Prawa kolumna kończy się na x126: każda liczba ma co najmniej 1 diodę marginesu od krawędzi ekranu. Pasek na dole jak WIG20. GOOGL pokazany jako GOOG (mieści się w 4 literach, jak w heat mapach).

## Kolory (wszystko z `core/colors.h`, bez nowych odcieni; ujednolicone z ekranem KALENDARZ)

- Wzrost `kGreen #39ff6a`, spadek `kRed #ff3b2f`, zawsze ze znakiem; w trackerze i na pasku także strzałka 3x2, w MAG 7 pasek w stronę zera. W siatce WIG20 strzałek nie ma (znak i kolor). Na `spolki_deutan.png` zieleń i czerwień zlewają się w żółto-brązowe, znak i kierunek paska zostają czytelne.
- Biały `kWhite #e6e6e6`: tickery (siatka, MAG 7, pasek), etykiety zdarzeń (w KALENDARZU), `DYW`, `B/D`. Uwaga: nazwy w pasku Notowań są niebieskie, tu zgodnie z poleceniem są białe.
- Ciepły beż `#b09a7a` (`kBeige`): etykiety drugorzędne: `Y M W D` w trackerze, `1M` w nagłówku, `Y M W D` i `ATH` na pasku (w KALENDARZU `POP`, `WYN`). Czystego szarego `#7a7a7a` nie ma nigdzie.
- Niebieski: zegar, :SS, czas kursów w nagłówku (godziny). Bursztyn `#ffb000`: tylko `TERAZ` (rekord).
- Świeżość jak na Notowaniach, liczona na pozycję, **tylko na danych**: czas kursów w nagłówku, kurs na pasku i kapitalizacja M7. Dane z zamknięcia ostatniej sesji: biało (czas niebieski); jedna zamknięta sesja później: ciepły szary `kWarmGray #b0a690`; dwie i więcej: żółty `kYellow #ffc400` z datą (nagłówek `04.12 17:00`, w pasku `Z 04.12`). Sesja liczy się po zamknięciu (GPW 17:05, USA 22:00 czasu warszawskiego), dni bez sesji nie postarzają. Tickery, etykiety i litery trackera się nie zmieniają, zmiany zostają zielone i czerwone.
- Czy `#b0a690` (dane o sesję starsze) i `#b09a7a` (etykiety) się zlewają: różnica w CIE Lab dE76 = 8,7 (`#b0a690` jaśniejszy o ok. 4 jednostki L i bardziej szary, `#b09a7a` bardziej brązowy). Zauważalne tylko obok siebie, na panelu P5 praktycznie nie do odróżnienia. Problemu w praktyce nie ma, bo kolory nie występują w tym samym miejscu (dane F5 i etykiety F3 różnią się rozmiarem i położeniem), a stan "starsze dane" widać też po czasie kursów w nagłówku, a przy dwóch sesjach po żółtej dacie.
- Żółty `#ffc400` wobec bursztynu `#ffb000`: dE76 = 11,9, czyli umiarkowanie różne. Bursztyn został tylko w `TERAZ` (inna funkcja, bez daty), więc kolizji na jednym elemencie nie ma. Gdyby żółty miał być wyraźniejszy, trzeba by go zmienić w palecie (np. ku cytrynowemu), ale to zmiana poza tą makietą.

## Dywidendy

Zmiany Y M W D i ATH liczone z kursów korygowanych o dywidendy i splity (Yahoo `adjclose`), kurs na pasku nominalny (`close`). Dzień odcięcia z danych zdarzeń Yahoo (`events.dividends`): na pasku `DYW` po ATH przy spółce, której odcięcie wypada w dniu pokazanych kursów.

## Weryfikacja nietypowych wartości drugim źródłem (5.12.2026)

Cztery skrajne wartości z prawdziwych danych sprawdziłem drugim źródłem (biznesradar, bankier, stockanalysis.com, archiwum GPW): trzy potwierdzone (duży skok dzienny, duży skok miesięczny, duży spadek dzienny dużej spółki USA), jedna była **błędem źródła Yahoo**: seria spółki GPW zamrożona (kilkadziesiąt kolejnych świec z tym samym kursem i wolumenem 0 od października), a bieżący kurs dopisany do niej dał fałszywą zmianę. To nie była dywidenda (odcięcie miało miejsce wcześniej, wg Yahoo we wrześniu). Konkretnych liczb tu nie podaję (dane prywatne).

Skutek w skrypcie zbierającym: świece z zerowym wolumenem z ostatnich 400 dni są pomijane, a zmiana, której baza jest starsza od granicy o więcej niż 5 dni (dziura w danych), jest brakująca. Brakujące D, W, M uzupełnia z oficjalnego archiwum GPW (zamknięcia nominalne, bez korekty o dywidendy, więc tylko gdy w oknie nie było odcięcia). ATH takiej spółki zostaje `B/D` (archiwum GPW daje jeden dzień na zapytanie), a Y z bazy sprzed dziury jest nieweryfikowane.

## Przypadki do testu walidacji

Zaakceptowane przez właściciela; wartości testowe do ułożenia syntetycznie przy kodzie walidacji:
1. **Zamrożona seria źródła:** wiele kolejnych dni z tym samym kursem i wolumenem 0, a kurs bieżący inny. Oczekiwanie: świece z wolumenem 0 odrzucone albo zmiana `B/D`, nie fałszywa zmiana.
2. **Dzień odcięcia dywidendy:** zmiana liczona z kursu korygowanego, nie z `close` nominalnego (kurs spada o kwotę dywidendy, a zmiana nie).
3. **Duży skok dzienny prawdziwy (rzędu kilkunastu procent):** nie może zostać odrzucony przez filtr odstających (próg ATH w `bez_odstajacych` to 3 razy mediana sąsiednich sesji). Test ma przejść.
4. **Dziura w historii:** baza zmiany starsza o więcej niż 5 dni od granicy daje `B/D`, a ATH przy więcej niż 5 odrzuconych świecach w 400 dniach `B/D`.

## Dane i definicje

- Skład i wagi WIG20: GPW Benchmark ajaxPortfolio (`https://gpwbenchmark.pl/ajaxindex.php?action=GPWIndexes&start=ajaxPortfolio&format=html&lang=PL&isin=PL9999999987&cmng=off`), 20 pozycji, suma wag 100. Kolejność w siatce wynika z wag, więc może różnić się od ręcznej listy. EBP to ERSTEPL (Erste Bank Polska), Yahoo `EBP.WA`. Skróty ekranowe: PKO PKN ALE PEO KGH PZU LPP EBP MBK CDR DNP ZAB PGE KTY ALR TPE BDX PCO KRU MDV; w danych GPW pełne nazwy (PKOBP, ALLEGRO, MODIVO itd.).
- Indeks WIG20 (tracker): GPW Benchmark chart-json (jak pipeline), indeks cenowy bez korekt.
- Kursy i historia spółek: Yahoo chart v8 (kurs `close`, zmiany i ATH z `adjclose`, dziennie od początku notowań, `events=div,split`). ATH to najwyższe zamknięcie z filtrem odstających z `pipeline/zrodla/rynki.py`. Definicje: D od poprzedniej sesji, W 7 dni kalendarzowych, M miesiąc, Y 12 miesięcy kroczące (ostatnie zamknięcie z dnia nie późniejszego niż granica).
- Czas kursów w nagłówku: najstarszy kurs narysowanych pozycji (czas warszawski), jak w heat mapach.
- Liczba akcji M7 (do kapitalizacji): SEC EDGAR companyfacts, bez klucza (pole `EntityCommonStockSharesOutstanding`; dla spółki z kilkoma klasami akcji suma klas z bilansu; gdy nie ma sumy klas, średnia ważona liczby akcji z rachunku zysków, błąd poniżej 1%). Kapitalizacja koszyka = kurs razy liczba akcji, tracker koszyka = suma kurs razy stała liczba akcji, po wspólnych dniach sesji. W produkcji liczba akcji ma być wpisana ręcznie w YAML.
- Udział M7 w S&P 500 wypadł z ekranu po decyzji właściciela.

## Co się nie mieści i kompromisy

- Siatka 4x5 w F5 się nie mieści: wiersz z F5 ma 7 diod, a między kreską (y14) i paskiem (y52) jest 37, na 5 wierszy zostaje po 7,4. Dlatego siatka jest w F3 (ticker i zmiana), co daje 2 diody odstępu między wierszami. Wariant z F5: tylko 3 kolumny po 4 wiersze (12 spółek) albo dwuwierszowe komórki (12 spółek). Zaakceptowane: F3 i 20 spółek.
- Komórka siatki (bez strzałek) ma 29 diod: ticker do 13 (MBK, MDV), zmiana do 13, między nimi co najmniej 3 diody, a od następnej kolumny 2 diody i słaba linia.
- Pasek 1M w MAG 7 ma tylko 12 diod na stronę: 1 dioda to 1,25%, więc zmiany poniżej 0,6% dają pasek 1 diody (minimum). Tickery F5 prawie dotykają paska (2 diody odstępu).
- Napis kapitalizacji w F3 jest wyśrodkowany w wolnym miejscu prawej kolumny.
- Pasek WIG20 ma ok. 4 tys. diod (przy 22 diodach/s obieg ok. 3 min), MAG 7 ok. 1,5 tys. (70 s).

## Co niepewne

- Licencja: GPW Benchmark (adres ajax nieudokumentowany, brak regulaminu), archiwum GPW (warunki użycia nieustalone) i Yahoo (nieoficjalne). Dlatego dane poza repo, w repo tylko skrypty, PNG na danych przykładowych i ten opis.
- ATH spółki z dziurą w danych Yahoo (`B/D`) i Y z bazy sprzed dziury nie były weryfikowane.
- Kalendarz sesji w makiecie to dni robocze (święta GPW i NYSE nie uwzględnione), w produkcji z kalendarza giełd.
- Wygląd na panelu P5 (kontrast F3, strzałki 3x2) wymaga oceny na sprzęcie.

## Źródło EOD GPW (oficjalne archiwum notowań)

Badanie 5.12.2026, tylko odczyt, bez kluczy i bez obchodzenia czegokolwiek.

- Adres: formularz na `https://www.gpw.pl/archiwum-notowan`, metoda GET, parametry `type` (10 = akcje; 1 indeksy, 241 ETF itd.), `instrument` (pusty = wszystkie), `date` (`dd-mm-rrrr`), `show_x` (widok HTML) albo `fetch=1` (plik XLS, przycisk "Pobierz (XLS)"). Jedno zapytanie to **jeden dzień sesji dla wszystkich spółek** (ok. 400 pozycji akcji, ok. 290 KB HTML, ok. 127 KB XLS). Nie ma zakresu dat: jedna sesja na zapytanie.
- Kolumny widoku HTML: Nazwa (nazwa GPW, takie same jak w GPW Benchmark), Waluta, Kurs otwarcia, maksymalny, minimalny, zamknięcia, Zmiana kursu %, Wartość obrotu (w tys.). Liczby z przecinkiem dziesiętnym i twardą spacją jako separatorem tysięcy, kodowanie UTF-8. Wolumenu w sztukach w widoku HTML nie ma.
- Plik XLS (`type=10`, `fetch=1`, odczyt koordynatora 5.12.2026): `application/vnd.ms-excel`, format BIFF/OLE (stary XLS, do pełnego odczytu potrzebny `xlrd` albo odpowiednik), `Content-Disposition: attachment`. Z napisów UTF-16 w pliku: kolumny Nazwa, Waluta, kursy (otwarcia, max, min), Kurs zamknięcia, **Wolumen**, Obrót, Wartość otwartych pozycji; wiersz z datą sesji, ISIN-y i nazwy. **XLS ma wolumen. Czy w sztukach, nie ustalono** bez odczytu komórek: do potwierdzenia parserem (`xlrd`, tylko odczyt, `python -I`), porównując wolumen jednej spółki z innym źródłem.
- Dostępność: od pierwszej sesji 16.4.1991 (5 spółek), liczba pozycji rośnie do ok. 400 w 2026. Sprawdziłem próbki dat, nie każdy dzień.
- Korekty: kursy nominalne (jak notowane), bez korekty o dywidendy i splity. Ale **"Zmiana kursu %" liczona od kursu odniesienia skorygowanego przy odcięciu dywidendy** (sprawdzone na dniu odcięcia dużej spółki: zmiana bliska zera, nie spadek o kwotę dywidendy). Dla serii korygowanej o dywidendy trzeba więc liczyć łańcuchowo ze zmian %, albo nakładać zdarzenia (Yahoo `events`, komunikaty spółek).
- Dostęp: strona i formularz odpowiadają bez logowania i kluczy. `robots.txt` nie zakazuje (jedyny zakaz to `/pub/NEWCONNECT/DI/EUROSNACK`). Z generyczną nazwą klienta `tablica-led-dane/1.0` (bez danych właściciela), 1 zapytanie na sekundę. **Potwierdzone z GitHub Actions 5.12.2026** (gałąź tymczasowa, usunięta): archiwum HTML 200, 290 088 B, 3,3 s; XLS 200, 127 488 B, 2,3 s; GPW Benchmark ajaxPortfolio WIG20 200, 9 677 B, 1,0 s.
- Zgodność z Yahoo: dla 20 spółek WIG20 zamknięcie i zmiana dzienna z archiwum zgadzają się z Yahoo (zamknięcie co do grosza, zmiana do 0,06 pkt proc.), poza spółką z zamrożoną serią Yahoo.
- Warunki użycia: **nie ustalone**. "Zastrzeżenia prawne" mówią tylko o braku gwarancji dokładności i braku rekomendacji; nic o kopiowaniu, redystrybucji, automatach ani licencji na dane. Polityki prywatności i cookies nie czytałem. Do zapytania do GPW razem z pytaniem o GPW Benchmark (raport F, pytanie 1).
- Seed ATH: z archiwum wymagałby jednego zapytania na sesję (ok. 250 na rok, kilka tysięcy dla pełnej historii). **Zostaje: ATH jednorazowo z Yahoo (korygowane) plus kontrola 20 dat szczytów w archiwum GPW (20 zapytań).**
- Rekomendacja (bez zmian): archiwum GPW jako **główne** źródło EOD spółek GPW (jedno zapytanie dziennie po publikacji), Yahoo zapasowe i do historii korygowanej. Warunek: zgoda GPW na użycie.
- **Godzina publikacji po sesji: nadal do pomiaru.** Strona jej nie podaje. Pomiar w poniedziałek 7.12.2026 w Actions: zapytanie o `date=07-12-2026` (type=10, widok HTML, tylko odczyt) co 5 minut od 17:05 do 19:00 czasu warszawskiego, zapis czasu pierwszej odpowiedzi z niezerowym obrotem i godziny z nagłówka `Date` (przed publikacją tabela jest pusta albo ma wczorajsze dane: sprawdzać po dacie i zamknięciu), najlepiej też dla pliku XLS. Wynik wpisać tutaj i dopiero wtedy ustalić godzinę pobrania automatu. **Automat zmierzy to sam (zdecydował właściciel 5.12.2026):** `pipeline/pomiar_gpw.py`, okno 17:05-18:30 tylko 7.12.2026, próbka co 5 minut z widoku XLS (`spolki.pomiar_okno`); wynik w dzienniku przebiegu i w prywatnej pamięci. Nagłówka `Date` nie zapisuje.

### Reguła walidacji do testów (zamrożona seria)

Seria z wolumenem 0 (z XLS; zapas: obrót 0 z widoku HTML, albo brak wolumenu przy niezmienionym kursie) przez 2 sesje lub więcej jest **zamrożona**: jej świece nie wchodzą do żadnej zmiany ani ATH. Ekran pokazuje `B/D` przy brakującej zmianie (albo wartość z zapasowego źródła z oznaczeniem w Diagnostyce), a do Diagnostyki trafia wpis (spółka, źródło, od kiedy, ile sesji). Test: 2 sesje z wolumenem 0 dają `B/D`; pojedyncza sesja z wolumenem 0 (zawieszenie) nie wyzwala reguły.

## Stan wdrożenia rdzenia (5.12.2026)

Rdzeń C++ ekranów WIG20 i MAG 7 jest zrobiony: `core/spolki_data.*` (czytanie), `core/screens/spolki_screen.*` (rysowanie), `core/screen_choice.cpp` (przyciski OMOWIENIA), symulator (`mock/spolki.json`, ekrany 9 i 10 na liście) i testy. Opis ekranów: `docs/01_ekrany.md`, format pliku, rozmiar i pamięć: `docs/03_dane.md` ("Format spolki.json"). Obrazki w tym katalogu pokazują makiety; rdzeń rysuje identycznie co do diody (test porównuje 10 klatek).

Zostaje (osobne zadania): automat pobierający dane i liczący `spolki.json` (Yahoo, archiwum GPW XLS, GPW Benchmark, SEC EDGAR, walidacja zamrożonej serii i pozostałe przypadki z sekcji "Przypadki do testu walidacji", kalendarze sesji do `szara_od_utc` i `zolta_od_utc`), pobieranie pliku w firmware, wpisy Diagnostyki na stronie pilota, licencje źródeł.
