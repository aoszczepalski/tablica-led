# Heat mapy (nowy ekran, po Pilocie 2.0)

**Stan 5.12.2026: ekran heat map jest w rdzeniu (`Screen::kHeat`, `core/screens/heat_screen`) i w symulatorze, na prawdziwych danych zebranych jednorazowo (`mock/heatmapy.json`). Podgląd w /proby/ do akceptacji właściciela. Automat heatmapy.json i pobieranie przez tablicę są napisane (6.12.2026, sekcje niżej), na GitHubie i sprzęcie nieuruchomione.**

## Format heatmapy.json (wersja 1)

Osobny plik, żeby `dane.json` został poniżej 20 KB. Układ kafelków (prostokąty w diodach ekranu) liczy automat
(`pipeline/heat.py: plansza_do_pliku`), tablica rysuje prostokąty, kolory zmian i podpisy.
`{"wersja":1,"wygenerowano_utc":"...","plansze":[{"nazwa":"S&P500","dom":"M7 32%","kursy_utc":"...","szara_od_utc":"...","k":[[x,y,w,h,zmiana_w_dziesiatych_procenta,"ALIAS"],...]}]}`
`kursy_utc`: czas najstarszego kursu narysowanych kafelków (napis "KURSY Z PT 04.12 22:00", czas warszawski). `szara_od_utc`: od tej chwili
napis kursów jest ciepły szary zamiast białego (reguła świeżości, `pipeline/swiezosc.py`); brak pola: zawsze biały. Rotacja plansz co
`kHeatBoardMs` = 15 s (moja propozycja, do zmiany); w symulatorze plansza do wyboru. Ekran jest na liście pilota tylko przy `Settings::heatEnabled`
(domyślnie wyłączone) i poza planem doby. Rozmiar `mock/heatmapy.json`: 9,4 KB (4 plansze, 410 kafelków). Wzorzec klatek: `docs/img/heat_rdzen_N.png`
(`tests/test_heat.cpp` zapisuje `build/heat_N.ppm`, `tools/podglad/ppm_na_png.py` robi obraz z diodami, `tools/podglad/heat_plik.py` buduje plik z `build/heat_dane.json`).

Specyfikacja właściciela (5.12.2026, makieta `heatmapy4.png`): cztery plansze w rotacji (S&P 500 z "M7 xx%", WIG z "WIG20 xx%", STOXX 600 bez dominującej grupy, KRYPTO z "BTC xx%"), układ: nazwa F5 #5ab4ff, dominacja F3 #ffb000, zegar HH:MM F5 #5ab4ff z :SS F3 #3a7fc0 (y 0), linia "KURSY Z PT 04.12 22:00" i data "SO 05.12" w beżu #b09a7a (y 8), treemap x 0-110, y 14-63 z czarną linią 1 diody między kafelkami, skala x 124-127 z opisami +10, 0, -10 (F3). Skala kolorów symetryczna do +-10%: dokładnie 0,0 ciemny fiolet #3c3048, do +-0,3% przygaszony granat #34465e albo bordo #763e3e, ok. +-1,5% pastelowy błękit albo róż, ok. +-4% nasycony niebieski albo czerwony, +-10% i więcej ciemny granat albo ciemna czerwień. Etykiety: czarne na pastelach, białe na ciemnych; dwie linie (nazwa F5 i zmiana F3) gdy kafelek mieści tekst z 1 diodą marginesu i ma co najmniej 13 wierszy, jedna linia od 7 wierszy, krótszy alias, mniejsze bez napisu.

## Automat heatmapy.json (6.12.2026, druga fala po decyzjach właściciela; na GitHubie i sprzęcie nieuruchomiony)

`pipeline/heatmapy.py` (`python -m pipeline.heatmapy --stan KATALOG`, też `python -m pipeline --heatmapy`), testy na zmyślonym świecie
`pipeline/testy/test_heatmapy.py` (bez sieci). Plik, pamięć (`heatmapy_stan.json`) i skład (`heat_sklad.json`) leżą TYLKO w prywatnym repo, gałąź
`heatmapy` (`tools/prywatne_heat.py`); workflow `.github/workflows/heatmapy.yml` ma na razie tylko ręczny start. Publicznie jest wyłącznie zmyślony
przykład: `pipeline/testy/heatmapy/przyklad_zmyslony.json` (`"mock":true`), `pelny_zmyslony.json` (pełna wielkość, do testu pamięci),
`sklad_zmyslony.json` (przykład składu) i `docs/img/heat_przyklad_*.png` (generuje je `python -m pipeline.testy.swiat_heat`).

Decyzje właściciela (6.12.2026):
- **Skład i kapitalizacje (`heat_sklad.json`) tylko prywatnie.** Pipeline czyta plik z katalogu stanu (brak pliku: kod wyjścia 2 i uwaga, nic nie liczy);
  w publicznym repo plik jest w `.gitignore`, a historia go nie zawiera (`git log --all -- pipeline/dane_ref/heat_sklad.json` puste). Odświeżanie ręczne:
  `tools/podglad/zbuduj_sklad_heat.py` (zapis do katalogu prywatnego).
- **Bez stablecoinów i bez Figure Heloc** (lista wykluczeń w składzie krypto).
- **Krypto co godzinę** (CoinGecko, `KRYPTO_CO_MIN` = 55 min, po błędzie za 10 min); akcje raz na dobę po sesji USA (cykl od 22:30 czasu warszawskiego,
  ponowienia co 30 min, najwyżej 8 prób na cykl). Napis "KURSY Z" jest ciepły szary po 2 h bez nowych danych krypto (`szara_od_utc`) i żółty po 24 h
  (nowe pole `zolta_od_utc`, rdzeń: `HeatBoard::yellowFromMs`). Akcje: szara od otwarcia następnej sesji, żółta od otwarcia drugiej (kalendarze giełd).
- **Układ kafli zamrożony.** Prostokąty leżą w stanie (`stan["uklad"]`) i są przeliczane tylko w poniedziałek przed sesją (tydzień zaczyna się
  w niedzielę po 22:30, gdy rusza nowy cykl) i po zmianie składu (hash aliasów i liczba kafli) albo gdy nowa pozycja nie ma miejsca. W pliku są tylko
  prostokąty. W ciągu tygodnia kafel nie zmienia miejsca, rośnie i maleje tylko kolor. Test: `UkladZamrozony` (ten sam układ od poniedziałku do soboty,
  zmiana po niedzielnym przebiegu, zmiana po zmianie składu).
- **Yahoo spark, odstęp co najmniej 1 s między paczkami** (`ODSTEP_YAHOO_S`): `GET query1.finance.yahoo.com/v8/finance/spark?symbols=A,B,...&range=5d&interval=1d`,
  paczki do 20 symboli (`PACZKA_SPARK`), bez crumb i cookie (właściciel sprawdził 6.12.2026: 200 bez nich). Cache kursów w stanie, po 403/429 (a także 401)
  wstrzymanie źródła na 6 h bez ponawiania (zasada N6), po timeoucie na 1 h; plansza bez świeżych danych zostaje z ostatnim plikiem i jego datą (rośnie szarość
  i żółć napisu). Niczego nie obchodzimy (żadnego crumb, żadnych nagłówków udających przeglądarkę).
- **STOXX 600 bez żadnych napisów** (w pliku puste skróty, `cfg["napisy"]=False`; rdzeń ich nie rysuje: test `heat_plansza_z_pustymi_skrotami_nie_rysuje_zadnych_napisow`).
  S&P 500 ma 170 kafli, STOXX 131, bez łączenia małych w "resztę", liczby % jak na makietach.

Źródła: S&P 500 i STOXX 600: Yahoo spark (paczki po 20, `range=5d`); WIG w całości z archiwum notowań GPW (jedno zapytanie, po ISIN; Yahoo `.WA` tylko jako
zapas, gdy archiwum nie odpowiada albo pozycja nie ma ISIN); krypto: CoinGecko `/coins/markets` i `/global` (publiczne, bez klucza). Pozycja z kursem starszym o ponad 4 dni od najnowszego
na planszy, ze zmianą ponad 60% (split) albo bez ceny nie jest rysowana; plansza z mniej niż 80% wycenionych pozycji nie jest zapisywana.

Kapitalizacja żywa = `kap_ref * kurs / kurs_ref`, MAG 7 z liczby akcji w `m7_akcje.yaml`. Bez kursów walut: dla spółek STOXX spoza strefy euro to przybliżenie.

Format: wersja 1 z jednym nowym, opcjonalnym polem planszy `zolta_od_utc` (brak pola: nigdy żółty). Puste skróty `""` dla kafli bez napisu (rdzeń
i tak ich nie rysuje: widoczne mniej niż 7 wierszy albo 4 kolumny); obraz identyczny co do diody. Makiety z rdzenia: `python tools/podglad/heat_makieta_rdzen.py PLIK
KATALOG [--przyklad]`.

### Pamięć (rdzeń i firmware)

`parseHeatBoards` czyta plik dwuprzebiegowo: pierwszy przebieg liczy kafle i plansze bez alokacji, drugi rezerwuje wektory na dokładną liczbę (bez
podwajania). Na tablicy plansze (`HeatBoards`) i bufory parsowania powstają w zakresie `ModelInPsram` (`heap_caps_malloc_extmem_enable(16)`): bloki od 16 B
trafiają do PSRAM, pamięć wewnętrzna zostaje prawie nietknięta. Test `heat_wczytywanie_50_razy_netto_zero_pamiec_wewnetrzna_okolo_zera`
(`tests/test_wytrzymalosc.cpp`) dzieli alokacje według progu 2048 B na "wewnętrzne" i "PSRAM" tak jak firmware i sprawdza zero wycieku po 50 wczytaniach;
pomiar (6.12.2026, plik zmyślony 7991 B, 385 kafli w 4 planszach): trwale **0 B pamięci wewnętrznej i 7346 B w PSRAM** (19 B na kafel), szczyt przy podmianie
taki sam (stary i nowy obiekt nie są naraz większe niż ta wartość, bo wektory mają dokładną rezerwację), netto zero po 50 wczytaniach. Dla porównania wczytanie
bez `ModelInPsram` (próg 2048 B): 2090 B wewnętrznej i 5256 B PSRAM, a przed rezerwacją dokładną wektory podwajały się (ok. 12 KB trwale).
Do tego tekst pliku (do 8 KB) w buforze odpowiedzi pobierania, jak dla spółek. Sprzętu i fragmentacji sterty ESP-IDF test nie sprawdza.

### Pobieranie przez tablicę

`firmware/logika/pliki_dodatkowe`: `ExtraFile::kHeat`, adres `.../contents/heatmapy.json?ref=heatmapy` (prywatne repo, ten sam token), czwarte źródło w
`FetchQueue` (po dane.json, spolki.json, kalendarz.json, zawsze jedno połączenie naraz). Zgoda pamięci jak dla spółek (26 KB wolnej i blok 16 KB od 6.12.2026), brak pamięci to
odłożenie 2/5/10 minut, nie restart. ETag i 304; plik uszkodzony albo starszy od posiadanego nie zastępuje dobrego; ostatni dobry plik leży w LittleFS
(`/heatmapy.json`) i wraca przy starcie. Tablica pyta co godzinę (`kHeatRegularMin`), co z godzinnym krypto i raz-na-dobę akcjami daje świeżość do ok. 1 h; po błędzie
sieci za 20 minut, po 404 co godzinę. Pobieranie tylko przy `Settings::heatEnabled` (portal: sekcja "Heat mapy", domyślnie wyłączone); wyłączony plik nie ma terminu.
Diagnostyka pilota ma wiersz "Pobieranie heatmapy.json" jak dla spółek.

### Wyzwalacz godzinowy (propozycja)

Budzik cron-job.org co godzinę (`workflow_dispatch` na `heatmapy.yml`, jak `strona.yml`); `--czy-potrzebne` kończy przebieg bez pracy, gdy nic nie jest do zrobienia.
Nie włączone, workflow nieuruchamiany na GitHubie.

### Zapytania do Yahoo i definicja zmiany

Zmiana % w spark liczona ze świec jak dawniej w chart v8: ostatnia świeca dzienna wobec świecy poprzedniej sesji (close korygowany o splity). NIE używamy
`chartPreviousClose` (zamknięcie sprzed okna 5 dni) ani `fulldayChangePercent` (inna baza niż świece: 4.12.2026 AAPL -0,55% wobec -0,28% ze świec i z chart).
Sprawdzone jednym zapytaniem chart dla AAPL i SAP.DE: te same serie, ta sama zmiana. Różnica: spark nie ma `regularMarketTime`, a znacznik świecy dziennej to
początek sesji (USA 14:30 UTC, Europa 00:00 UTC), więc czas "KURSY Z" to zamknięcie sesji wg kalendarza giełdy symbolu (gdy sesja się skończyła), a gdy trwa, znacznik
świecy. Data sesji to data UTC znacznika (dla giełd europejskich i amerykańskich zgodna z datą sesji).

Liczba zapytań na dobę (prywatny skład, 6.12.2026): przed 391 zapytań chart (200 S&P, 131 STOXX, 60 WIG bez ISIN) plus 1 archiwum GPW, odstęp 1 s (ok. 6,5 minuty);
po 18 zapytań spark (10 + 7 + 1) plus 1 archiwum GPW (ok. 20 sekund), czyli ponad 20 razy mniej. WIG ma ISIN dla 79 z 80 pozycji (brakuje CI7.F, notowanie we Frankfurcie bez
odpowiednika w kursie GPW), uzupełnione narzędziem `tools/podglad/uzupelnij_isin_wig.py` (ISIN z archiwum GPW, tylko przy zgodnym kursie zamknięcia i podanej nazwie;
nic nie jest zgadywane).

Pomijanie symboli nienotowanych dziś: dla każdego symbolu giełda wynika z sufiksu (`.WA` GPW, `.DE` Xetra, `.L`, `.PA`, `.SW`, `.MC`, `.ST`, `.MI`, `.AS`, `.CO`, `.BR`, `.OL`, `.HE`,
bez sufiksu giełda planszy). Gdy mamy w stanie kurs z sesji nie starszej niż ostatnia oczekiwana sesja tej giełdy (`exchange_calendars`), symbol nie jest pytany, a kafel zostaje
z ostatnim kursem i datą (stan trzyma kursy 14 dni). Przykład: 24.12 NYSE handluje, GPW i Xetra nie, więc w tym dniu idą tylko paczki S&P.

## Co jest w repo

- `pipeline/heat.py`: układ treemap (squarify, kafelki szersze niż wysokie: `ROZCIAGNIECIE`) i skala kolorów. Docelowo liczy to automat i zapisuje do `dane.json` (kilka KB), tablica tylko rysuje.
- `tools/podglad/heat_makieta.py` i `makieta_heat.js`: makieta z czcionkami rdzenia (F5, F3), obraz z diodami `docs/img/heat_makieta.png`. Dane z `build/heat_dane.json` (zebrane jednorazowo, poza repo).
- Znak `&` w F5 i F3 (potrzebny w "S&P500"): w makiecie dopisany w `makieta_heat.js`, do dodania w czcionkach rdzenia przy kodzie tablicy.

## Dane użyte w makiecie (zebrane 5.12.2026, soboty: giełdy zamknięte, kursy z piątku 4.12)

| Plansza | Spółek na planszy | Kursy | Kapitalizacje | Najstarszy kurs narysowanych kafelków |
|---|---|---|---|---|
| S&P 500 | 200 największych z 500 | Yahoo (v8 chart) | Nasdaq.com screener, skład z Wikipedii | PT 04.12 22:00 |
| WIG | 65 z 80 największych | Yahoo | companiesmarketcap.com (przeliczone na PLN) | PT 04.12 16:37 |
| STOXX 600 | 131 | Yahoo | companiesmarketcap.com (przeliczone na EUR) | PT 04.12 16:25 |
| KRYPTO | 14 z top 20 | CoinGecko | CoinGecko | SO 05.12 09:11 (zmiana 24 h, nie od zamknięcia sesji) |

Ograniczenia, o których trzeba wiedzieć:
- Skład WIG i STOXX 600 to przybliżenie (80 największych spółek GPW i 131 największych europejskich); oficjalnych list bez rejestracji nie ma. "WIG20 76%" liczone względem tych 80 spółek, "M7 32%" względem pełnej kapitalizacji 500 spółek (nie wag indeksu).
- Yahoo `v7/quote` (kapitalizacje) wymaga ciasteczka i crumb: nie obchodzone. Dla produkcji trzeba wybrać legalne źródło kapitalizacji (rozstrzyga właściciel, razem z warunkami użycia danych).
- W krypto makieta pomija stablecoiny (USDT, USDC, USDS, USDE, DAI) i token Figure Heloc: zajmowałyby duże kafelki bez zmiany ceny. Do decyzji właściciela.
- Pokrycie napisów kafelków powyżej 2% pola: S&P 2 bez napisu (LLY, BRK), WIG 1, STOXX 7 (NOVN, AZN, HSBA, SHEL, LOR, NESN, SAP), KRYPTO 0. STOXX ma wiele kafelków podobnej wielkości, więc cel "każdy kafelek powyżej 2% z napisem" nie jest tam osiągalny bez dwuliterowych skrótów albo zmniejszenia liczby kafelków.
- Układ w makiecie jest liczony od zera przy każdym uruchomieniu; stabilność układu między dniami (histereza albo stała kolejność) jest do zaprojektowania przy kodzie.
