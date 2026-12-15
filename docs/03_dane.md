# 03. Dane

## Architektura

```
GitHub Actions (budzik z zewnątrz, Python)
  ├─ pobiera: rynki, stopy, rentowności 38 krajów, kalendarze giełd, pogodę, TLE ISS, Voyager 1
  ├─ liczy: zmiany 1D i 1M, ATH i odległość od szczytu, fazy sesji w UTC, oceny nieba na noc
  ├─ waliduje (JSON Schema + zakresy), zapisuje ostrzeżenia
  └─ publikuje: dane.json (+ schema, + mock) na GitHub Pages
                          │
ESP32-S3 (co 30 min) ─────┘  1 plik HTTPS, zapis do pamięci, WiFi off
Symulator (przeglądarka) ─┘  ten sam plik
```

- Repo publiczne, klucze API tylko w GitHub Secrets. Żadnych danych prywatnych w `dane.json`.
- Na urządzeniu HTTPS z pakietem certyfikatów (esp_crt_bundle), ETag/If-Modified-Since.
- Tablica sama liczy tylko to, co musi się zmieniać płynnie: zegar (NTP), pozycje Słońca, Księżyca i planet, linię nocy, ISS z TLE (SGP4), odliczanie odległości Voyagera, fazy sesji z przedziałów UTC.

Od 29.11.2026 automat zapisuje też kopię w prywatnym repo `tablica-led-dane`, a symulator (i docelowo tablica) może czytać ją tokenem tylko do odczytu. Publiczna publikacja zostaje do osobnej zgody na etap 3: `10_prywatne_repo.md`.

**Po N1 etap 2** (`10_prywatne_repo.md`) to, co niżej mówi o gałęzi `dane` jako pamięci automatu, dotyczy gałęzi `stan` prywatnego repo, a publiczne `dane.json` i `kalendarz.json` na stronie to przykłady (mock). Tablica czyta prawdziwe pliki z prywatnego repo. W publicznych dziennikach i podsumowaniach przebiegów liczby z danych są zastępowane znakiem `#` (`pipeline/bez_wartosci.py`).

## Harmonogram automatu

- Wdrożone w Etapie 4: kod w `pipeline/`, przebieg `.github/workflows/strona.yml`. Uruchamia go zewnętrzny budzik (cron-job.org, co 5 min, zmierzona mediana odstępu 5,0 min, `workflow_dispatch`), każdy push na `main` i przycisk ręczny. Przebieg z budzika kończy się od razu, gdy opublikowane dane są młodsze niż 25 min, więc dane odświeżają się mniej więcej co pół godziny. Ustawienie i naprawa: `09_odswiezanie.md`. Harmonogram GitHuba usunięty (29.11.2026). Tablica musi znosić spóźnienia.
- Pamięć odmów (audyt 12.2026, B8): po odpowiedzi 403 lub 429 automat nie pyta źródła przez 6 godzin, po przekroczeniu czasu przez 1 godzinę. Znacznik jest w `stan.json` (pole `wstrzymane`: nazwa źródła i chwila UTC końca; stare pliki bez pola działają). W tym czasie źródło zachowuje się jak przy błędzie (ostatnia dobra odpowiedź w granicach wyrozumiałości, zapasowe ogniwo łańcucha). Inne błędy (5xx, brak połączenia) nie wstrzymują.
- Uszkodzony `stan.json` (audyt 12.2026, B3): przebieg nie pada. Automat wczytuje poprzedni commit gałęzi `dane` (przebieg pobiera dwa commity), a gdy to się nie uda, zaczyna od pustego stanu i dodaje ostrzeżenie `BRAK: PAMIEC AUTOMATU (AUTOMAT)`. Skutek pustego stanu: zapamiętane szczyty (ATH) znikają i pierwszy przebieg liczy je od nowa z pełnej historii źródeł (pozycja, której źródło historii nie odpowie, jest wtedy bez ATH); znikają też ostatnie dobre wartości (źródło, które padnie, da BRAK zamiast starej liczby), 45-dniowa historia i znaczniki nowości rotacji.
- Walidacja z kwarantanną pojedynczej pozycji (audyt 12.2026, B1, B2, B4; `pipeline/skladanie.py`, `LIMITY_SKOKU`): każda wartość stopy, 10Y i paska jest porównywana z ostatnią dobrą. Skok większy niż limit typu (stopa 10 pp, 10Y 1,5 pp, indeks 25%, krypto 40%, waluta 10%, kontrakt 30%) nie trafia do pliku: pokazywana zostaje ostatnia dobra wartość i powstaje ostrzeżenie `BRAK: ... POKAZUJE dd.mm`, a przy pasku pozycja bierze następne źródło łańcucha, jeśli jest. Gdy ta sama (w granicach limitu) wartość utrzymuje się ponad 24 godziny, uznajemy ją za prawdziwą zmianę (np. krach, decyzja banku centralnego). Stopa 10 pp (decyzja właściciela 5.12.2026; było 2,5): prawdziwe skoki to Turcja +6,5 i +7,5 pp w 2023 (przechodzą od razu) i Rosja +10,5 pp w 2022 (kwarantanna). Dla stóp kwarantanna kończy się wcześniej, gdy ta sama wartość (różnica do 0,05 pp) przyjdzie w 3 kolejnych świeżych odczytach w odstępie co najmniej 30 minut (stopy nie skaczą tam i z powrotem); odczyt z pamięci automatu (źródło niepobrane w tym przebiegu) się nie liczy, a 24 godziny zostają górną granicą. Źródła stóp odświeżają się co 1 do 6 godzin (`plan_zrodel.py`), więc w praktyce kwarantanna stopy trwa 2 do 12 godzin. **Limity i 24 godziny to propozycja do poprawy po obserwacji ostrzeżeń, nie pomiar.** Każda pozycja jest też sprawdzana schematem pojedynczo: wadliwa pozycja odpada, plik się zapisuje (dawniej cały plik odpadał z kodem 2; kod 2 zostaje tylko dla błędów poza pozycjami). Wartość bez poprzedniej wartości (pierwszy przebieg, pusty stan) nie ma punktu odniesienia: łapie ją tylko schemat i zakresy.
- Rentowności miesięczne (8.12.2026): próg skoku z historii samej serii, czyli 2 x największa zmiana między kolejnymi obserwacjami bez najnowszej, nie mniej niż 1,5 pp i nie więcej niż 5 pp (`limit_miesieczny`). Powód: 10Y LT, EBC i Eurostat poprawiły wstecz czerwiec-październik 2026 (2,88 na 3,79, 3,69 i 4,57, oznaczone jako szacunek), a limit 1,5 pp wstrzymał prawdziwą wartość. Mnożnik 2 i sufit 5 pp to propozycja, nie pomiar.
- Reset szczytu (decyzja właściciela 5.12.2026): zapamiętany szczyt tylko rośnie, więc błędny nie znika sam. `python -m pipeline --reset-szczytu POZYCJA --stan KATALOG` (np. `SPX`, `ZLOTO`) kasuje szczyt tej jednej pozycji i liczy go od nowa z pełnej historii źródła tą samą funkcją co automat (`rynki.najwyzsza`, bez świec odstających), po czym podnosi go o ostatnią dobrą wartość, jeśli jest wyższa; w dzienniku: stary i nowy szczyt z datą. Błąd (brak stanu, nieznana pozycja albo waluta, źródło historii nie odpowiada) to kod 1 i stan bez zmian. W Actions: workflow `reset-szczytu` (Run workflow, pole `pozycja`; `.github/workflows/reset-szczytu.yml`), w tej samej grupie `concurrency` co `strona`, zapis tylko z `main`. Pamięć bierze z gałęzi `dane` albo, po wdrożeniu N1, z prywatnego repo (`tools/prywatne_repo.py pobierz` i `zapisz`; układ wybiera krok sam). Dziennik przebiegu nie pokazuje wartości szczytów (stary i nowy są w pamięci automatu, pole `resety_szczytow`). Niesprawdzone: sam workflow w Actions nigdy nie był uruchomiony, a część po N1 nie była próbowana z prawdziwym prywatnym repo (testy: `pipeline/testy/test_automat.py`, `ResetSzczytu`). Po resecie nowy szczyt trafia do `dane.json` przy najbliższym przebiegu `strona`.
- ATH bez świec odstających (B1): przy liczeniu szczytu z pełnej historii (`pipeline/zrodla/rynki.py`, `bez_odstajacych`) pomijamy świecę wyższą niż 3 razy mediana 10 sesji przed i 10 po niej. Jedna świeca x50 nie ustawia już szczytu. Szczyt zapamiętany wcześniej błędnie nie jest naprawiany automatem: usuwa się go ręcznie z `stan.json` (klucz `szczyty`).
- Rolowanie kontraktów złota, srebra i ropy (audyt 12.2026, A1, wariant tani; `GC=F`, `SI=F`, `BZ=F` to ciągłe kontrakty Yahoo bez korekty rolowania, więc M i W mieszają dwa kontrakty, o ok. 0,8 do 5 pp według audytu, skala nieodtworzona z powodu 429 Yahoo). Automat wykrywa rolowanie dwojako: zmiana nazwy kontraktu w odpowiedzi Yahoo (`shortName`, np. "Gold Feb 27"; ropa jej nie ma) albo rozjazd zmiany dziennej policzonej z naszego szeregu ze zmianą z Yahoo o więcej niż 0,3 pp (próg to propozycja; sprawdzany tylko, gdy poprzednia świeca jest z poprzedniego dnia roboczego, bo przy dziurze po święcie rozjazd jest zwykły). Po wykryciu przez 7 dni kalendarzowych (ok. 5 sesji, okno W) zmiany M i W tej pozycji nie są publikowane, tablica pokazuje `B/D`; D, wartość i data zostają. Data wykrycia leży w `stan.json` (pole `rolowanie`). **To wariant tani:** M po 7 dniach znów obejmuje świece sprzed rolowania, więc przez resztę miesiąca bywa przesunięte. Pełne rozwiązanie (M i W z jednego jawnego kontraktu) jest odłożone. Dla ropy (rolowanie miesięczne) M i W mogą być ukrywane często.
- Każde źródło ma swój odstęp między pobraniami: bieżące notowania i pogoda przy każdym przebiegu, dzienne rentowności i kursy co 2 h, BIS i Fed co 6 h, miesięczne co 24 h, szczyty (pełna historia), TLE i Voyager raz na dobę.
- Pamięć automatu (ostatnie dobre wartości, odpowiedzi źródeł, szczyty, `historia/RRRR.csv`) leży na gałęzi `dane`, nie na `main`.
- Chwilowy błąd źródła: przez trzy odstępy (co najmniej 3 h) używana jest poprzednia odpowiedź bez ostrzeżenia. Potem źródło zapasowe, a gdy i ono zawiedzie, ostatnia dobra wartość z datą i ostrzeżenie `awaria` (najdłużej 125 dni).

- Cofnięcie daty i zamrożona seria paska i 10Y (decyzja właściciela 6.12.2026, wydanie po 5.12): sekcja "Zamrożona seria i cofnięta data" niżej.

## Różnice między komputerem a GitHub Actions (29.11.2026)

| Źródło | Na GitHubie | Skutek i wyjście |
|---|---|---|
| FRED (strona z CSV) | nie odpowiada | automat używa oficjalnego API z darmowym kluczem z sekretu `FRED_API_KEY` (dodany i sprawdzony 29.11.2026: 13/13 notowań). Bez klucza brak SPX, NASDAQ, NIKKEI, ROPA i ATH bitcoina. Warunki API wymagają notki na stronie; serie dostawców (S&P, Nikkei) wolno bez ich zgody używać tylko na własny użytek, a `dane.json` jest publiczny: do rozstrzygnięcia przy porządkach na końcu |
| CelesTrak | nie odpowiada | zapas `wheretheiss.at` |
| Open-Meteo | w pierwszym przebiegu limit zapytań (HTTP 429, adres wspólny dla wielu klientów) | prognoza z pamięci do doby; obserwować |
| Bank of England | działa (z komputera właściciela nie) | zapas 10Y dla GB |

Serwer, który nie odpowiada w czasie, jest w danym przebiegu pytany tylko raz. Riksbank bez klucza przyjmuje 5 zapytań na minutę, więc automat odstępuje je o 13 s (przebieg z pobraniem trwa ok. minuty dłużej, co 6 h).

## Instrumenty i źródła

Lista i kolejność: `pipeline/plan_zrodel.py`. Stooq odpadł (zabezpieczenie antybotowe, `07_rozpoznanie.md`). Klucze są opcjonalne: `FRED_API_KEY` (FRED z GitHuba) i `ECOS_API_KEY` (Korea).

### Rentowności 10Y

| Kraje | Główne (dzienne) | Zapasowe |
|---|---|---|
| PL | BondSpot, **tylko drugi fixing** (strona z napisem `FIXING DRUGI`; pierwszy, wstępny fixing bywa poprawiany nawet o 8 pb, audyt 12.2026, A3; rano PL zostaje z poprzedniego dnia): obligacja stałokuponowa z wykupem najbliżej 10 lat | EBC, FRED (miesięczne) |
| US | US Treasury | FRED `DGS10` |
| DE, JP, CA, SE, NO | Bundesbank, MoF, Bank of Canada, Riksbank, Norges Bank | EBC albo OECD, FRED (miesięczne) |
| GB | Riksbank `GBGVB10Y` (świeższy) | Bank of England, potem OECD, FRED |
| FR, NL, DK, FI | Riksbank `..GVB10Y` (dostawcą liczb jest Refinitiv) | EBC, FRED (miesięczne) |
| ES | Banco de España, tabela 1.3 (1-2 sesje opóźnienia) | EBC, FRED (miesięczne) |
| BE | Narodowy Bank Belgii (SDMX) | EBC, FRED (miesięczne) |
| CL | Bank Centralny Chile, tabela na stronie | OECD, FRED (miesięczne) |
| KR | ECOS Banku Korei, tylko z kluczem `ECOS_API_KEY` | OECD, FRED (miesięczne) |
| IS | Sedlabanki, szacowana krzywa nieindeksowana 10 lat | brak |
| pozostałe kraje UE | EBC, stopy konwergencji (miesięczne, także EE, LV, LT) | FRED (bez EE, LV, LT) |
| AU | RBA, tabela F2 (dzienne, kolumna 10-letnich obligacji rządowych; licencja pozwala publikować ze źródłem; serwer bywa niedostępny dla automatów, wtedy OECD) | OECD (miesięczne), FRED |
| CH, MX, CO, CR, NZ, IL | OECD (miesięczne) | FRED (bez CO, CR) |
| TR | brak (`B/D`, decyzja D5) | |

EE, LV, LT, LU, CR mają w pliku `bez_benchmarku: true` (tablica pokazuje `MIES.`). Węgier z Agencji Długu ÁKK celowo nie ma: strona zastrzega wyłączne prawo do wykorzystania, a `dane.json` jest publiczny. Warunki i braki: `08_dzienne_10y.md`.

Dane miesięczne mają datę końca miesiąca. Zmiana 1M: dzienne względem sesji sprzed co najmniej 30 dni, miesięczne względem poprzedniego miesiąca. Średnia miesięczna z zapasu nie zastępuje nowszej wartości dziennej.

**Przegląd dziennych 10Y dla krajów z danymi miesięcznymi (3.12.2026).** Wdrożone: tylko AU (RBA F2, ostatni punkt 25.11, publikacja 27.11, czyli ok. 8 dni opóźnienia kalendarzowego, a RBA oznacza dane jako dzienne). Reszta, wszystko sprawdzone na żywo tego dnia:

| Kraj | Co znalazłem | Decyzja |
|---|---|---|
| CH | SNB: kostki dzienne `rendoblid`, `rendopar` i miesięczna `rendoblim` stoją od 31.07.2025. Żyje tylko `rendoeid` (rentowności pojedynczych emisji, ostatnia obserwacja 30.11, opublikowana 1.12), brak benchmarku 10Y, trzeba by interpolować do 10 lat (przykład: ok. 0,56 z obligacji o 9,27 i 10,6 roku, moje wyliczenie) | nie wdrożone: interpolacja to moja metoda, nie dana SNB, a licencja SNB to cele niekomercyjne. Do decyzji |
| NZ | RBNZ B2 i strona OCR: 403 dla automatów (nie obchodzę); NZ Debt Management 403 | zostaje OECD miesięczne |
| MX | Banxico SIE: tylko z tokenem (rejestracja, darmowa, robi właściciel); identyfikatora serii 10Y nie znam | zostaje OECD; do decyzji, czy zakładasz token |
| CO | Banco de la República: ochrona antybotowa; SUAMECA 403; ministerstwo w przeglądzie technicznym | zostaje OECD |
| CR | BCCR: 503, rejestracja | zostaje OECD (`MIES.`) |
| IL | Bank Izraela ma tylko miesięczne zerokuponowe 10Y; warunki zabraniają publikacji bez zgody | zostaje OECD |
| EE LV LT LU | nie znalazłem dziennych odpowiedników w ich bankach centralnych (EBC API dawało 503 w teście) | zostaje EBC miesięczne z `MIES.` |

### Stopy banków centralnych

Przegląd z 3.12.2026 (odczyty na żywo wykonane tego dnia; warunki użycia czytane głównie ze streszczeń wyszukiwarki, pełną stronę z warunkami potwierdzono tylko dla EBC i Banku Kanady). Kolejność w łańcuchu: źródło główne, potem zapas. BIS (`WS_CBPOL`) jest zapasem wszędzie, bo bywa spóźniony o tygodnie. Źródła bezpośrednie sprawdzamy co godzinę (BIS co 6 godzin): to kilka małych zapytań, więc koszt jest pomijalny. Osobnego kalendarza posiedzeń nie dodawałem: nie umiem sprawdzić dat posiedzeń bez wymyślania, a godzinne sprawdzanie źródeł bezpośrednich obejmuje każdy dzień decyzji.

| Źródło główne | Kraje | Adres i format | Klucz | Warunki |
|---|---|---|---|---|
| EBC (stopa depozytowa, seria dzienna do bieżącego dnia) | strefa euro (17 krajów) | `data-api.ecb.europa.eu` FM/D.U2.EUR.4F.KR.DFR.LEV, SDMX CSV | nie | wolne użycie z podaniem źródła i bez zniekształceń (strona warunków EBC, potwierdzone) |
| Bank of Canada | CA | `bankofcanada.ca/valet/observations/V39079/json` | nie | treści wolno kopiować i rozpowszechniać (`bankofcanada.ca/terms`, potwierdzone) |
| Riksbank (stopa polityki `SECBREPOEFF`, ostatnia zmiana 11.11.2026 widoczna 3.12) | SE | `api.riksbank.se/swea/v1/Observations/...` JSON | nie | FAQ API: swobodne przetwarzanie (jak dla 10Y; z wyszukiwarki) |
| Norges Bank (`KPRA`) | NO | `data.norges-bank.no`, CSV | nie | ze źródłem, bez zmian treści |
| RBA (tabela F1) | AU | `rba.gov.au/statistics/tables/csv/f1-data.csv` | nie | CC BY 4.0; serwer czasem odmawia automatom, wtedy BIS |
| MNB (arkusz zmian stopy) | HU | `mnb.hu/root/BaseRate/...xlsx` | nie | ze źródłem |
| ECOS Banku Korei | KR | API | tak, darmowy (`ECOS_API_KEY`) | niekomercyjnie, ze źródłem |
| NY Fed (górna granica przedziału Fed) | US | `markets.newyorkfed.org`, JSON | nie | dane publiczne USA |
| NBP (stopa referencyjna; decyzja właściciela 3.12.2026, główne źródło PL) | PL | `static.nbp.pl/dane/stopy/stopy_procentowe.xml`, plik podaje tylko stan bieżący z `obowiazuje_od`, więc zmianę 1M liczy tablica z własnej historii | nie | warunków ponownej publikacji nie odczytałem (strona regulaminu blokowana); wdrożone na decyzję właściciela |
| ČNB (repo 2T, decyzja 3.12.2026) | CZ | `cnb.cz/cs/casto-kladene-dotazy/.galleries/vyvoj_repo_historie.txt`, pełna historia `data|stopa` | nie | wg streszczenia ze źródłem i bez zmian treści; wdrożone na decyzję właściciela |
| Danmarks Nationalbank (certyfikaty depozytowe, decyzja 3.12.2026) | DK | `api.statbank.dk/v1/data/DNRENTD/CSV`, INSTRUMENT=OIBNAA, dziennie | nie | ze źródłem i bez zmian; wdrożone na decyzję właściciela |
| SNB (stopa polityki, wiersz `LZ`, decyzja 3.12.2026) | CH | `data.snb.ch/api/cube/snbgwdzid/data/csv/en?fromDate=` | nie | tylko użytek niekomercyjny: projekt domowy, zgoda właściciela |
| Bank of England (Bank Rate `IUDBEDR`, decyzja 3.12.2026) | GB | IADB CSV `_iadb-fromshowcolumns.asp` | nie | OGL v3.0 ze streszczenia. **Z komputera Claude nadal nie rozwiązuje się DNS, więc parsera nie sprawdziłem na prawdziwych danych**: zweryfikuje go dopiero przebieg w CI; w razie błędu stopa idzie z BIS |
| BIS | pozostałe kraje oraz zapas wszędzie | `stats.bis.org` | nie | ze źródłem |

Kostaryki BIS nie ma: `B/D`, można wpisać ręcznie w `pipeline/stopy_override.json`. Opóźnienia bezpośrednich źródeł względem decyzji nie mierzyłem (stan na 3.12 był zgodny z ostatnimi zmianami: Riksbank 11.11, ČNB 6.11, EBC 16.09, Dania 11.09, Japonia 24.09).

**Decyzje właściciela 3.12.2026, których NIE wdrożono:** BoJ wyliczana (Basic Loan Rate minus 0,25): NIE, JP zostaje przy BIS. CH 10Y z interpolacji emisji SNB: NIE, zostaje OECD miesięczne. Banxico z tokenem: na później.

**Sprawdzone 3.12.2026, nie wdrożone:**

| Bank | Źródło (odczyt na żywo) | Dlaczego czeka |
|---|---|---|
| BoJ (JP) | API `stat-search.boj.or.jp`; plik `cdab0101.csv` to Basic Loan Rate (1,5), a docelowa stopa 1,25 wynika z odjęcia 0,25 | brak bezpośredniej serii stopy docelowej; kopiowanie niekomercyjne |

**Zablokowane, bez klucza albo bez warunków:** Banxico (MX, tylko z tokenem, rejestracja), Bank Centralny Chile (API z loginem, strona ładowana skryptem), BCCR (CR, 503 i token), Banco de la República (CO, ochrona antybotowa, nie obchodzę), RBNZ (NZ, 403, nie obchodzę), Bank Izraela (IL: API działa, ale warunki zabraniają publikacji bez zgody), TCMB (TR: tabela HTML bez warunków; EVDS wymaga klucza), Seðlabanki (IS: baner na stronie `cb.is`, warunki nieodczytane). BIS zostaje tam zapasem.

### Kalendarz giełd (kropki otwarte/zamknięte + faza GPW)

- `exchange_calendars` (`pipeline/zrodla/kalendarze.py`), 37 giełd, sesje UTC na 48 h z przerwami. Kostaryka bez kalendarza (szara kropka).
- Fazy GPW wyliczane z godzin sesji: 30 min przed otwarciem, 10 min przed zamknięciem, 5 min dogrywki.

### Pasek notowań + ATH

| Nazwa | Źródło | Zapas | Uwagi |
|---|---|---|---|
| SPX | Yahoo Finance `^GSPC` (decyzja właściciela, 29.11.2026) | FRED `SP500` | |
| NASDAQ, NIKKEI | FRED | | zamknięcia, opóźnione o ok. 1 sesję |
| BTC | CoinGecko | FRED `CBBTCUSD` | ATH z FRED |
| WIG, WIG20, mWIG40, sWIG80 | GPW Benchmark | | nieudokumentowany adres strony GPW Benchmark. **Wartości dnia są publikowane dopiero po sesji** (pierwsze pojawienie się w `dane.json` 1-4.12.2026: 18:01-19:46 UTC, audyt 12.2026, A4), nigdy w trakcie sesji. Do tej pory pokazywane jest poprzednie zamknięcie (szare). Tryb `DAY` nie dał ani jednej ceny z sesji, więc okien odświeżania po otwarciu GPW nie ma |
| DAX, STOXX600, ZLOTO, SREBRO | Yahoo Finance (nieoficjalne, decyzja D2) | | złoto i srebro to kontrakty terminowe |
| EURUSD | EBC | NBP | kurs dzienny |
| EURPLN, USDPLN | NBP tabela A | EBC | kurs dzienny |
| ROPA (Brent) | Yahoo Finance `BZ=F` (decyzja właściciela, 29.11.2026) | FRED `DCOILBRENTEU` | kontrakt terminowy; zapas FRED to cena spot opóźniona o kilka dni |

- **ATH**: najwyższe zamknięcie w historii dostępnej w źródle, przeliczane raz na dobę i podnoszone przez bieżące wartości. W `dane.json`: `ath`, `ath_data`, `od_szczytu_proc`.
- Waluty bez ATH. Indeks ze skokiem dziennym ponad 15% jest odrzucany.
- **Rozbieżności ATH (N2, 5.12.2026; tabela i ograniczenia: `docs/audyt/N2_ath_tabela.md`).** Definicja ATH zostaje jak wyżej: najwyższe zamknięcie w historii źródła. ZLOTO i ROPA liczą je z zamknięć kontraktu ciągłego (Yahoo `GC=F`, `BZ=F`; tak samo SREBRO `SI=F`), czyli ze sklejki kilku kontraktów, a nie z rekordu ceny spot ani rozliczenia jednego kontraktu: złoto 5318,40 z 29.01.2026 to zamknięcie ciągłego kontraktu (w trakcie sesji padł wyższy rekord, 5626,80), ropa 146,08 z 3.07.2008 jest o 1,5% wyżej niż spot FRED (143,95), a srebro nie ma niezależnego odpowiednika. Sprawdzone 5.12.2026 w źródłach publicznych (tylko do weryfikacji, automat ich nie używa): STOXX600 i MWIG40 zgodne, SWIG80 to różnica definicji (prasa podaje szczyt śróddzienny, my zamknięcie). WIG (0,1% wyżej niż prasa), MDAX i SREBRO zostają nieustalone (decyzja właściciela: bez pilności, nic nie zmieniamy); żadna z tych różnic nie wygląda na błąd rzędu wielkości.

### Pogoda i niebo (Warszawa, potem adres nowego mieszkania)

- **Open-Meteo** (bez klucza) godzinowo: `temperature_2m`, `dew_point_2m`, `relative_humidity_2m`, `cloud_cover_low/mid/high`, `precipitation`, `wind_speed_10m`, `wind_gusts_10m`, `wind_speed_250hPa`, `precipitation` (pole `opad`, mm), `weather_code` (pole `kod`; ikona), `visibility`.
- **Open-Meteo Air Quality**: `aerosol_optical_depth` (przejrzystość).
- Automat zapisuje dla każdej godziny od 18:00 do 07:00 surowe wartości. Tablica interpoluje je do bieżącej minuty i sama liczy ocenę według tabeli w `01_ekrany.md` (`core/sky_rating`) oraz okno `CIEMNE NIEBO`, które zależy od Księżyca. Reguły są dzięki temu w jednym miejscu.
- Temperatura na ekranie dziennym: bieżąca godzina z tej samej prognozy (albo `current` z Open-Meteo).
- `pogoda.teraz.ikona`: `sun`, `moon`, `part`, `cloud`, `rain`, `snow` albo `fog` (kody 45 i 48; osobną ikonę mgły rysuje tylko ekran świąteczny, dzienny pokazuje chmurę).
- `pogoda.teraz.chm_n`, `chm_s`, `chm_w` (zachmurzenie niskie, średnie, wysokie, %) i `opad` (mm): bieżąca godzina prognozy, dla ekranu świątecznego.

### ISS

- TLE z CelesTrak (`https://celestrak.org/NORAD/elements/gp.php?CATNR=25544&FORMAT=TLE`), raz na dobę; zapas `api.wheretheiss.at` (CelesTrak nie odpowiada serwerom GitHuba). Rdzeń propaguje SGP4 (biblioteka C++ bez zależności, ta sama w symulatorze). TLE starsze niż 3 dni = ISS ukryta albo szara.

### Voyager 1

- JPL Horizons API (`ssd.jpl.nasa.gov/api/horizons.api`, `COMMAND='-31'`, obserwator geocentryczny, zasięg `delta` i prędkość radialna `deldot`), raz na dobę. W `dane.json`: czas UTC, odległość km, prędkość radialna km/s. Tablica: `odległość + deldot · (teraz - czas)`.
- Gdy brak danych: model z makiety (`uklad.js`).

## Zamrożona seria i cofnięta data (6.12.2026)

Kod: `pipeline/zamrozenie.py` i `pipeline/skladanie.py` (`_wartosc`, `pasek`). Testy: `pipeline/testy/test_fixtury_zmyslone.py`.

**Cofnięta data (N5 także dla paska).** Starsza data ze źródła nie nadpisuje nowszej wartości, tak jak dla 10Y i stóp (`_wartosc`, audyt A2): dotyczy też zapasu (FRED po odrzuconej świecy Yahoo, FRED po kwarantannie BTC). Ta sama data przechodzi (korekta). Gdy GŁÓWNE źródło odpowiedziało starszą datą, to nie awaria (źródło działa, tylko jeszcze nie ma nowszej): zostaje ostatnia wartość, w uwagach przebiegu jest wiersz, a w pliku wpis `kontrola_serii` z powodem `COFNIETA` i odrzuconą datą. Gdy główne źródło po prostu zawiodło (świeca odrzucona, kwarantanna), a zapas jest starszy, wartość zostaje z zwykłą awarią (`BRAK: SPX (YAHOO), POKAZUJE dd.mm`) i bez wpisu `COFNIETA`. Skutek uboczny: pozycja nie dostaje fałszywego "nowe_od" i nie cofa się na tablicy o dzień.

**Zamrożona seria (tylko pasek i 10Y).** Ta sama wartość (po zaokrągleniu do 4 miejsc) przez co najmniej `ZAMROZENIE_SESJI` = 3 kolejne sesje rynku dla paska, a dla rentowności 10Y `ZAMROZENIE_SESJI_10Y` = 4 (decyzja właściciela 6.12.2026: mniej fałszywych alarmów przy prawdziwym bezruchu rentowności; na prawdziwych nagraniach z 29.11 źródło z Chile miało 3 równe wartości z rzędu). Sesje liczy kalendarz giełdy pozycji (`exchange_calendars`, ten sam co w `swiezosc.py`); dni bez sesji (weekend, święto) się nie liczą. 10Y PL liczy kolejne fixingi BondSpot, czyli kolejne daty w historii pamięci (`stan.json`, pole `historia`, 45 dni; źródło PL oddaje tylko dwa punkty). Pozostałe pozycje biorą punkty z historii pamięci uzupełnione szeregiem ze źródła (szereg wygrywa), więc wykrycie działa od razu po wdrożeniu, bez nowych pól stanu. Stopy banków centralnych są z tego sprawdzenia WYŁĄCZONE (stoją miesiącami z natury); test `test_stopy_bankow_centralnych_sa_wylaczone_z_kontroli_zamrozenia`.

Sprawdzamy tylko wartość pobraną w tym przebiegu (nie ostatnią dobrą z pamięci po awarii: awaria ma już własne ostrzeżenie) i tylko źródła dzienne (10Y miesięczne, kraje `MIES.`, pomijamy).

*Waluty i krypto: próg w godzinach*, od chwili, gdy automat pierwszy raz zobaczył tę wartość (nowe pole stanu `bez_zmiany`: `{pozycja: {"w": wartość, "od": czas UTC}}`, tylko `stan.json`, nie `dane.json`; dopisane przez `zamrozenie.bez_zmiany_od`, stare pliki stanu go nie mają i to nic nie psuje):

| Rodzaj | Próg | Uzasadnienie |
|---|---|---|
| Waluty (NBP, EBC) | 144 h (6 dni) | jeden fixing na dzień roboczy; najdłuższa zwykła przerwa to czwartek przed Wielkanocą do wtorku po niej w kalendarzu TARGET, 5 dni (120 h), więc 144 h daje zapas i żaden zwykły weekend ani święto nie wywoła ostrzeżenia |
| Krypto, żywe źródło (CoinGecko) | 6 h | cena handlowana całą dobę nie stoi w miejscu 6 godzin; automat pobiera ją co ok. 25 minut, więc to ok. 14 kolejnych pobrań z tą samą liczbą |
| Krypto, zapas FRED (seria dzienna) | 72 h (3 doby) | jedna liczba na dobę kalendarzową, krypto nie ma dni bez sesji |

**Progi godzinowe to konserwatywna propozycja do potwierdzenia przez właściciela, nie pomiar** (nie ma nagranej historii pobrań co kilkanaście minut, z której dałoby się je wyliczyć). Próg sesyjny 3 to decyzja właściciela. Sprawdzenie na prawdziwych nagraniach z 29.11.2026 (`pipeline/testy/nagrania`, 40-60 punktów na źródło): żaden instrument z paska nie ma dwóch równych kolejnych wartości, a wśród 14 dziennych źródeł 10Y najdłuższy odcinek to 2 równe wartości w większości źródeł (US Treasury, FRED DGS10, Bundesbank, MOF, BdE, Riksbank, NBB, BoC, Sedlabanki) i **3 w Chile (BCCh)**. Ten jeden przypadek to prawdopodobny fałszywy alarm przy progu 3 (rentowności o dwóch miejscach po przecinku mogą się powtórzyć), więc po wdrożeniu warto obserwować pole `kontrola_serii` dla 10Y i ewentualnie podnieść próg 10Y do 4.

**Co widać.** Pole `kontrola_serii` w `dane.json` (powody `ZAMROZONA` i `COFNIETA`, do 8 pozycji) czyta rdzeń (`BoardData::seriesNotes`) i pokazuje sekcja Diagnostyka na stronie pilota (wiersz "Kontrola serii automatu danych"). To NIE jest komunikat w polu `ostrzezenia`: zwykły komunikat dopisałby na ekranie Notowania nowy napis, a zamrożona wartość ma wyglądać jak stara, nie jak awaria. Na tablicy wartość zamrożona jest traktowana regułą świeżości: pasek dostaje `opozniony: true` i `data` = dzień ostatniej prawdziwej zmiany (napis "Z dd.mm", jak przy każdej opóźnionej wartości), a dla pozycji z giełdą `szara_od_utc` = chwila przebiegu (szara od zaraz); krypto szarzeje od `opozniony`. 10Y dostaje `szara_od_utc` i `zolta_od_utc` = chwila przebiegu i `data` = dzień ostatniej prawdziwej zmiany (żółta z datą, jak rentowność o dwie sesje w tyle). Rdzeń C++ nie zmienił się w rysowaniu, tylko w czytaniu pola Diagnostyki.

**Wzorzec porównawczy: SPOLKI (PZU).** W ekranach spółek zamrożenie wykrywa zerowy wolumen (albo obrót) przez 2 sesje (`spolki.ZAMROZENIE_SESJI`, `czysc_zamrozone`): sygnał mocny, bo bez obrotu nie powstaje kurs. Pasek i 10Y nie mają wolumenu, więc patrzą na tę samą wartość przez 3 sesje (sygnał słabszy, stąd wyższy próg). Test `test_wzorzec_pzu_zerowy_wolumen_to_zamrozenie_w_spolkach` (liczby zmyślone) zestawia obie reguły.

## Format `dane.json` (wersja 2)

Czyta go `core/data_model.cpp`, ten sam kod na tablicy i w symulatorze. Schemat: `pipeline/schemat.json`, publikowany obok pliku jako `schemat.json`.

```json
{
  "wersja": 2,
  "mock": false,
  "wygenerowano_utc": "2026-12-01T06:31:12Z",
  "stopy": [{"kod": "PL", "wartosc": 4.00, "zmiana_1m": 0.00, "data": "2026-11-05", "zrodlo": "bis"}],
  "rentownosci_10y": [{"kod": "PL", "wartosc": 5.21, "zmiana_1m": -0.18, "data": "2026-11-30", "zrodlo": "stooq"},
                      {"kod": "EE", "wartosc": null}],
  "pasek": [{"nazwa": "SPX", "wartosc": 6812.4, "zmiana_proc_1d": 0.31, "ath": 6812.4, "ath_data": "2026-11-30", "od_szczytu_proc": 0.0, "czas_utc": "2026-11-30T21:00:00Z"}],
  "gieldy": [{"kod": "JP", "sesje_utc": [["2026-12-01T00:00:00Z", "2026-12-01T02:30:00Z"], ["2026-12-01T03:30:00Z", "2026-12-01T06:30:00Z"]]}],
  "gpw_fazy_utc": [{"od": "2026-12-01T07:30:00Z", "do": "2026-12-01T08:00:00Z", "faza": "PRZED OTW."}],
  "pogoda": {"teraz": {"temp": -3.2, "ikona": "part"},
             "noc": [{"czas_utc": "2026-12-01T17:00:00Z", "T": -1.0, "Td": -6.0, "rh": 70, "chm_n": 0, "chm_s": 10, "chm_w": 40,
                      "wiatr": 2.1, "porywy": 4.5, "wiatr_250": 22.0, "aod": 0.07, "opad": 0.0, "kod": 0}]},
  "iss_tle": ["1 25544U ...", "2 25544 ..."],
  "voyager1": {"czas_utc": "2026-12-01T00:00:00Z", "km": 25961234567, "kms": 21.4},
  "ostrzezenia": [{"poziom": "awaria", "tekst": "BRAK: 10Y PL (BONDSPOT), POKAZUJE 27.11", "kody": ["10Y_PL"]}],
  "kwarantanna": [{"poz": "STOPA TR", "wartosc": 47.5, "od_utc": "2026-12-05T10:30:00Z"}],
  "kontrola_serii": [{"poz": "SPX", "powod": "ZAMROZONA", "data": "2026-11-17"}]
}
```

Zasady:
- Obowiązkowe są `wersja` równa 2 i lista `stopy`. Czego brakuje, tego tablica nie zmyśla (pokazuje `B/D`, `--` albo pomija). Pola nieznane są pomijane.
- Godzina w `pogoda.noc` bez `czas_utc`, `T`, `Td`, `chm_n`, `chm_s` albo `chm_w` jest pomijana. `rh` jest opcjonalne (liczone z `T` i `Td`), tak samo `opad` (brak = 0) i `kod` (brak = bez burzy). Wiatr w m/s, chmury w procentach.
- `pasek`: kolejność z pliku to kolejność na tablicy. Gwiazdka ATH, gdy `wartosc >= ath` albo `od_szczytu_proc >= 0`; waluty bez obu pól. Liczbę miejsc po przecinku zna rdzeń, można ją nadpisać polem `miejsca`.
- `ostrzezenia`: `poziom` `awaria` (czerwone) albo `stare` (żółte). `kody` (albo pojedynczy `kod`) wskazują wartości do pokazania na żółto: `10Y_PL`, `STOPA_US`, `PASEK_SPX`. Automat daje jeden komunikat na źródło, np. `BRAK: STOPY X36 (BIS), POKAZUJE OSTATNIE`; przy ponad 20 takich parach jeden na rodzaj (`ROZNE ZRODLA`). Przy awarii 10Y pole `data` rentowności to data ostatniej dobrej wartości.
- `kwarantanna` (opcjonalne, tylko gdy jakaś pozycja jest wstrzymana; do 8 pozycji, najstarsze pierwsze): `poz` (`STOPA TR`, `10Y PL` albo nazwa z paska, np. `SPX`), `wartosc` odrzucona wartość, `od_utc` kiedy pierwszy raz ją odrzucono (zostaje do końca kwarantanny, także przy kolejnych przebiegach). Czyta to rdzeń (`BoardData::quarantine`), pokazuje wyłącznie sekcja Diagnostyka na stronie pilota (wiersz "Kwarantanna automatu danych"); żaden ekran tablicy tego nie rysuje, więc wzorce golden się nie zmieniają. Koszt w pliku: ok. 70 B na pozycję, najwyżej ok. 0,6 KB przy budżecie 28 KB (test `test_plik_w_dzien_roboczy_miesci_sie_w_budzecie` liczy najgorszy przypadek 8 pozycji).
- `kontrola_serii` (opcjonalne, tylko gdy coś jest zamrożone albo źródło cofnęło datę; do 8 pozycji, zamrożone pierwsze): `poz` (`10Y PL` albo nazwa z paska), `powod` (`ZAMROZONA`: `data` to dzień ostatniej prawdziwej zmiany; `COFNIETA`: `data` to odrzucona starsza data ze źródła), `data`. Czyta to rdzeń (`BoardData::seriesNotes`), pokazuje sekcja Diagnostyka (wiersz "Kontrola serii automatu danych"); ekrany tego nie rysują (sama stara wartość jest rysowana regułą świeżości). Koszt: ok. 70 B na pozycję, 0 gdy pole nieobecne; test budżetu liczy 8 pozycji: 23 170 B przy 22 613 B bez pola (budżet 28 672 B). Opis: sekcja "Zamrożona seria i cofnięta data".
- Napisy wielkimi literami bez polskich znaków (znak spoza czcionki to spacja).
- Liczby jako liczby. Formatowanie (miejsca po przecinku, separator tysięcy) robi rdzeń.
- `rentownosci_10y`: `data` decyduje o wyglądzie (starsza niż ostatnia zakończona sesja giełdy kraju wg `gieldy[].zamkniecia` = żółta z datą; bez tych pól i dla bardzo starego pliku: więcej niż 2 dni robocze), `bez_benchmarku: true` = wartość miesięczna. `gieldy[].zamkniecia`: dwa zamknięcia UTC (ostatniej zakończonej i najbliższej sesji; dzień sesji = dzień UTC zamknięcia), tylko dla krajów z dziennym źródłem 10Y, liczy `pipeline/zrodla/kalendarze.py`.
- Każda wartość ma datę i źródło. Tablica pokazuje stan danych: kropka w rogu + komunikat w pasku (patrz `01_ekrany.md`).
- Rozmiar: budżet 28 KB (decyzja z audytu 12.2026, B12; limit wczytywania na tablicy 200 KB). Zmierzone w audycie: 19 875 B w sobotę 5.12.2026; w dzień roboczy więcej (więcej sesji w 48 h), szacunek audytu ok. 23,8 KB, nie odtworzony. Budżet pilnuje test `test_plik_w_dzien_roboczy_miesci_sie_w_budzecie` (pełny zestaw, wszystkie kraje, sesje z dnia roboczego). Czyta to własny parser rdzenia.
- W `pasek` automat podaje `data` i `zrodlo` zamiast `czas_utc`. `opozniony: true` oznacza, że giełda odniesienia zakończyła (co najmniej 2 h temu) sesję nowszą niż `data`; dla bitcoina: data starsza niż wczoraj.
- `voyager1.kms` to tempo zmiany odległości od Ziemi (Horizons `deldot`), potrzebne licznikowi. Zmienia się w ciągu roku wraz z ruchem Ziemi (29.11: 20,76 km/s). Prędkość sondy względem Słońca (ok. 16,92 km/s) to inna wielkość: licznik liczony nią myliłby się o ok. 314 tys. km po dobie.
- `mock/dane.json` z przykładowymi danymi do symulatora (wartości z makiet), `"mock": true`, symulator wyraźnie to pokazuje.

## Walidacja

- Odrzucać wartości spoza zakresów (rentowność < -2% albo > 40% dla TR, skok dzienny indeksu > 15%, temperatura poza -40..45) i dopisywać ostrzeżenie zamiast publikować bzdury.
- Źródło padło: zapasowe, a gdy i to padło, ostatnia dobra wartość z datą i ostrzeżeniem `awaria`.
- Test w CI: walidacja JSON Schema przed publikacją.

## Zmiany formatu z 3.12.2026

- Rentowności i stopy: `zmiana_1m` liczona od daty wartości (kalendarzowy miesiąc wstecz). Nowe pole `nowe_od_utc` (chwila, w której nowa data wartości pierwszy raz dotarła do pliku; brak przy pierwszym uruchomieniu i gdy wartość się nie zmieniła) służy rotacji krajów.
- Pasek (`pasek`): 20 pozycji w stałej kolejności, nowe pola `zmiana_proc_1m` i `zmiana_proc_1w` (M i W). Nowe pozycje: KOSPI (Yahoo `^KS11`), MDAX (Yahoo `^MDAXI`), WIG20, MWIG40, SWIG80 (GPW Benchmark, ISIN w `ISIN_GPW`), ETH (CoinGecko, zapas FRED `CBETHUSD`), GBPPLN (NBP, zapas EBC). ATH liczony dla wszystkich poza walutami (`od_szczytu_proc`, `ath`, `ath_data`).
- Nagrania testowe nowych źródeł: `python -m pipeline --nagraj KATALOG --teraz <chwila>`; przy chwili z przeszłości nagranie jest obcinane do tej chwili (`obetnij_do` w `pipeline/przycinanie.py`), bo żywe źródła zwracają nowsze dane, a automat odrzuca daty z przyszłości.


## Turcja, rentowność 10Y (decyzja D5, stan 4.12.2026)

Dziś TR pokazuje `B/D`. Sprawdzone bez klucza i bez obchodzenia zabezpieczeń:

- Źródło: EVDS, system danych Banku Centralnego Turcji (TCMB). Strona jest aplikacją JavaScript, a odczyt katalogu serii
  przez adres bez klucza zwraca 403, więc **nie potwierdziłem**, że istnieje dzienna seria 10-letniego benchmarku
  obligacji skarbowych ani jej kod. Niczego nie zgaduję.
- Warunki: TCMB pozwala na użycie danych z podaniem źródła, bez opłat. Licencji, która zabraniałaby publikacji w
  prywatnym projekcie, nie znaleziono. Podpis źródła na tablicy już jest (`TCMB`).
- Kluczem trzeba się zarejestrować (darmowe konto w EVDS). Rejestruje właściciel; klucz idzie do sekretu GitHuba, nie do czatu.

Kroki dla właściciela:

1. Wejdź na `evds2.tcmb.gov.tr` (strona może przekierować na nowszą wersję), znajdź rejestrację (po turecku **Kayıt Ol**) i załóż darmowe konto na swój adres e-mail.
2. Po zalogowaniu otwórz profil użytkownika i znajdź klucz API (po turecku **API Anahtarı**). Skopiuj go. Nazwy menu mogą się różnić od moich, bo nie mogłem wejść na zalogowane strony.
3. W GitHubie: repozytorium, Settings, Secrets and variables, Actions, **New repository secret**, nazwa `EVDS_API_KEY`, wartość: klucz.
4. W EVDS w katalogu serii (kategorie danych, po turecku **Veri Kategorileri**), w częściach o obligacjach skarbowych i stopach, sprawdź, czy jest dzienna rentowność 10-letniej obligacji (benchmark 10Y). Jeśli jest, podaj mi kod serii
   (zaczyna się od `TP.`). Jeśli nie ma dziennej serii, napisz, a usunę TR z rotacji krajów (zostaje w danych).

Do czasu odpowiedzi TR zostaje w rotacji z `B/D`. Po dostaniu kodu serii dopisuję źródło `evds_10y` (klucz z sekretu,
`EVDS_API_KEY`) i test na nagraniu odpowiedzi.

## NASDAQ i NIKKEI z Yahoo (4.12.2026)

Źródłem głównym NASDAQ i NIKKEI jest Yahoo (`^NDX`, `^N225`), tak jak SPX; FRED (`NASDAQ100`, `NIKKEI225`) zostaje zapasem.
Sprawdzone na żywo: zamknięcia z obu źródeł są te same do zaokrąglenia (np. NDX 27610,99 FRED i 27610,992 Yahoo), szczyty
też (NDX 31224,47 i 31224,69; N225 72366,34 w obu), więc zmiany M, W, D i ATH nie skaczą na styku. Szczyt bierze się z historii
Yahoo (`szczyt_^NDX`, `szczyt_^N225`), a zapamiętany wyższy szczyt z FRED zostaje (maksimum). Test: `test_nasdaq_i_nikkei_z_yahoo_a_fred_zapasem_bez_skoku_na_styku`.
Okna po otwarciu i kolor ceny liczą się według sesji Nasdaq (Nowy Jork) i Tokio jak dla pozostałych.

## Format `spolki.json` (wersja 1, 5.12.2026)

Osobny plik dla ekranów WIG20 i MAG 7 (`docs/14_spolki_makiety.md`), poza budżetem 28 KB `dane.json`. Czyta go `core/spolki_data.cpp` (`parseSpolki`), jak `parseHeatBoards`; `BoardData::spolki` to wskaźnik ustawiany przez tablicę albo symulator (nie znika po wczytaniu nowego `dane.json`). Wzór pliku: `mock/spolki.json` (generuje go `node tools/mock/spolki.js` z `tools/podglad/dane_spolki_przyklad.json`, `"mock": true`, liczby zmyślone).

```json
{
"wersja":1, "mock":false, "zrodlo":"opis źródeł i wersji automatu", "wygenerowano_utc":"2026-12-04T21:05:00Z",
"wig20":{"zm":{"Y":24,"M":2.6,"W":1.9,"D":0.7},"spolki":[
  {"t":"PKO","waga":14.2,"kurs":63.4,"kurs_utc":"2026-12-04T16:00:00Z","szara_od_utc":"2026-12-07T16:05:00Z",
   "zolta_od_utc":"2026-12-08T16:05:00Z","zm":{"Y":28,"M":4.2,"W":1.9,"D":0.4},"ath":-6.1,"dyw":true,"zam":true}]},
"m7":{"kap_bln":20.0,"zm":{"Y":-2,"M":-7.4,"W":-3.1,"D":-1.9},"akcje":[
  {"t":"NVDA","kap_bln":4.2,"kurs":118.4,"kurs_utc":"2026-12-04T21:00:00Z","szara_od_utc":"...","zolta_od_utc":"...",
   "zm":{"Y":-16,"M":-22,"W":-5.6,"D":-4.1},"ath":-35}]}
}
```

- `wersja` musi być 1, inaczej plik jest odrzucony (`kNotData`). `zrodlo`, `wygenerowano_utc`, `mock`: opis i czas, ekran ich nie rysuje.
- `wig20.zm` i `m7.zm`: tracker indeksu WIG20 i koszyka M7 ważonego kapitalizacją, Y M W D w procentach (`null` albo brak pola: `B/D`). `m7.kap_bln`: kapitalizacja koszyka w BLN $ (bilionach, czyli 10^12 dolarów), liczona przez nas z kursu i liczby akcji.
- Pozycja: `t` skrót na ekranie (WIG20 do 7 znaków, w praktyce 3; MAG 7 do 4 liter F5, `GOOG`, nie `GOOGL`), `waga` (WIG20, waga GPW Benchmark w %) albo `kap_bln` (MAG 7, kapitalizacja spółki w BLN $); rdzeń sortuje malejąco po tym polu (stabilnie, brak pola na końcu) i bierze najwyżej 20 pozycji WIG20 i 7 MAG 7. `kurs` nominalny (close), `kurs_utc` zamknięcie sesji, z której jest kurs. `zm` Y M W D z kursów korygowanych o dywidendy i splity (Yahoo `adjclose`), `ath` odległość od najwyższego zamknięcia w % (<= 0, od -0,05 i wyżej ekran pokazuje `TERAZ`). `dyw`: dzień odcięcia dywidendy w dniu pokazanych kursów (na pasku `DYW`). `zam`: seria źródła zamrożona (wolumen 0 przez 2 sesje i więcej).
- **Świeżość liczy automat, nie tablica:** `szara_od_utc` to chwila zamknięcia pierwszej sesji po sesji kursu (kurs o sesję w tyle, ciepły szary), `zolta_od_utc` zamknięcia drugiej (dwie sesje i więcej, żółty z datą). Reguła jak na Notowaniach: biały do zamknięcia następnej sesji, dni bez sesji (weekendy, święta) nie postarzają; zamknięcie GPW 17:05 i USA 22:00 czasu warszawskiego, kalendarz giełd z `exchange_calendars`. Brak znaczników: zawsze biało. Czas kursów w nagłówku i kapitalizacja M7 biorą świeżość najstarszej pozycji.
- **`B/D` i Diagnostyka:** automat wpisuje `null` w pola, których nie da się wiarygodnie policzyć (brak danych, baza zmiany starsza niż 5 dni od granicy, ATH przy więcej niż 5 odrzuconych świecach). Rdzeń pokazuje `B/D` i nie zgaduje. Flaga `zam` nie zmienia rysowania (wartość z zapasowego źródła zostaje widoczna), tylko generuje wpis dla Diagnostyki: `spolkiDiagnostics` zwraca teksty `WIG20 PKN: seria zamrozona (wolumen 0), B/D` oraz `... brak danych, B/D` dla pozycji bez żadnej liczby.
- Brakujące pozycje: ekran rysuje tyle komórek, ile jest w pliku; brak planszy (WIG20 albo MAG 7) pokazuje `BRAK DANYCH`.

**Rozmiar i pamięć.** `mock/spolki.json` (20 spółek WIG20 i 7 akcji MAG 7) ma 5,7 KB; plik prawdziwy będzie niewiele większy (flagi `zam` i `dyw` tylko przy wyjątkach), do ok. 7 KB. Parsowanie w całości (nie strumieniowe, na tym etapie wystarcza): tablica pobiera plik do bufora tekstu (do ok. 7 KB, zwalniany po odczycie) i `parseSpolki` buduje struktury: `SpolkaPosition` ma 96 bajtów, 27 pozycji to ok. 2,6 KB (z zapasem wektorów do ok. 4 KB) trwale w pamięci. Razem szczyt ok. 11 KB podczas odczytu, potem 4 KB. Czytnik JSON (`json_reader`) nie buduje drzewa, więc strumieniowanie da się dodać później bez zmiany formatu. Pomiar na płytce: Etap 6.

**Co zostaje do zrobienia (osobne zadania, nie ten commit):** automat pobierający i liczący plik (GPW Benchmark ajaxPortfolio dla składu i wag, archiwum GPW XLS i Yahoo chart v8 dla kursów, SEC EDGAR dla liczby akcji M7, kalendarze sesji, reguła zamrożonej serii z `docs/14_spolki_makiety.md`, publikacja `spolki.json` do prywatnego repo), zgoda GPW i decyzja o licencji. Pobieranie pliku w firmware i wpisy `spolkiDiagnostics` w Diagnostyce pilota są podpięte (5.12.2026, `docs/09_odswiezanie.md`, sekcja "Pliki dodatkowe"; na sprzęcie nieuruchomione): dwa razy na dobę po zamknięciu GPW i USA, osobnym połączeniem, zgoda wg pamięci jak dla F8.

**Automat spolek (6.12.2026, `pipeline/spolki.py`, `pipeline/spolki_zrodla.py`).** Liczy ten plik; nie zmienia formatu (jedyny dodatek to opcjonalne `ostrz`, patrz niżej, rdzeń go pomija).

- **Źródła:** archiwum notowań GPW (XLS, `xlrd`, główne dla spółek GPW: kurs, wolumen, obrót, zmiana % z kursu odniesienia skorygowanego o dywidendę), GPW Benchmark ajaxPortfolio (skład i wagi; mapa ISIN na skrót i symbol Yahoo: `pipeline/dane_ref/wig20_mapa.json`, spółka spoza mapy daje ostrzeżenie), Yahoo chart v8 (M7, zapas dla GPW, seed ATH; tylko świece dzienne i zdarzenia, bez kursu bieżącego z `meta`), tracker WIG20 z GPW Benchmark chart-json (jak pasek). Liczba akcji M7 ręcznie w `pipeline/dane_ref/m7_akcje.yaml` (miliony akcji dokładnie z okładki 10-Q lub 10-K; kapitalizacja = kurs GOOG, META itd. razy liczba, w BLN $; GOOG to suma klas A, B i C, META suma A i B). Sekcja `stan_na` niesie dla każdej spółki datę "as of" z okładki (RRRR-MM-DD); `data_aktualizacji` to tylko dzień wpisu i nie wpływa na ostrzeżenie. **Wiek liczymy od NAJSTARSZEGO `stan_na`: gdy którakolwiek spółka ma stan starszy niż 100 dni, automat dopisuje ostrzeżenie (pole `ostrz`, Diagnostyka) z tickerem najstarszej; brak `stan_na` spółki też daje ostrzeżenie.** Wpis z 5.12.2026 z okładek EDGAR (NVDA: okładka podaje tylko "24.1 billion", stan 21.08.2026, a 10-Q za kwartał do 25.10.2026 jeszcze nie złożony: 4.12.2026 poszło NT 10-Q, termin do 9.12.2026; do czasu nowego 10-Q ostrzeżenie o NVDA jest prawdziwe). Brak liczby akcji spółki: kapitalizacja i tracker M7 B/D.
- **Pamięć:** `spolki_stan.json` (świece 420 dni: kurs nominalny, skorygowany, aktywność; ATH; zdarzenia dywidend; kwarantanna; próby). Leży TYLKO w katalogu prywatnym `build/spolki` i w gałęzi `spolki` prywatnego repo `tablica-led-dane` (`tools/prywatne_spolki.py`, ten sam klucz `DANE_DEPLOY_KEY`, zwykłe commity bez `--force`, nie rusza `main`, `stan` ani `kopie`). Nie trafia na Pages ani na gałąź `dane`. Tablica czyta `https://api.github.com/repos/aoszczepalski/tablica-led-dane/contents/spolki.json?ref=spolki` tym samym tokenem odczytu (do zrobienia w firmware).
- **Seed ATH:** `--seed` (albo spółka bez historii, raz dziennie): pełna historia z Yahoo (skorygowana), ATH z `rynki.bez_odstajacych`; potem kontrola dat 20 szczytów w archiwum GPW (jedno zapytanie na datę, 1 na sekundę; kurs z archiwum ma się zgadzać z Yahoo do 1,5 procent albo różnić o ratio splitu). Niezgodność: ATH tej spółki B/D i ostrzeżenie; brak odpowiedzi archiwum: ATH zostaje, ostrzeżenie. Dalej ATH tylko rośnie z dziennych zamknięć.
- **Walidacja:** skok skorygowanej ceny ponad 60 procent w dzień to kwarantanna (jak `LIMITY_SKOKU`, N2: świeca nie wchodzi, a ta sama wartość po dobie uznawana); zerowy wolumen (albo obrót) 2 sesje i więcej to seria zamrożona: te świece nie wchodzą do zmian i ATH, pozycja dostaje `zam`, B/D i wpis w ostrzeżeniach, a przy zamrożonym archiwum automat próbuje Yahoo (wtedy wartość z zapasu, `zam` zostaje); pojedynczy zerowy dzień nic nie robi. Splity i dywidendy: łańcuch zwrotów skorygowanych (zmiana % z archiwum albo `adjclose` Yahoo), więc split 10:1 nie robi -90 procent ani zawyżonego ATH; dzień odcięcia dywidendy (zmiana % różni się od zmiany kursu) daje `dyw`. Test NVDA w `pipeline/testy/test_spolki.py`.
- **Świeżość:** `kurs_utc` to zamknięcie sesji świecy wg kalendarza (XWAR, XNYS), `szara_od_utc` i `zolta_od_utc` to publikacja dwóch kolejnych sesji (`pipeline/swiezosc.py`: `dni_sesji`). `zam` ustawiamy dla serii zamrożonej (także gdy wartość przyszła z zapasu), natomiast zwykłe użycie Yahoo jako zapasu widać w polu `zrodlo` pliku (`zapas Yahoo: ...`).
- **Harmonogram:** liczone raz po sesji i ponawiane co 15 minut do 16 prób, gdy dane nie przyszły; zaległe sesje GPW dociąga z archiwum (do 10). Parametry w `pipeline/opoznienia_publikacji.json`, klucz `spolki`. **Godzina publikacji archiwum GPW to ZAŁOŻENIE 5 minut po zamknięciu (17:05), nie pomiar: TODO w poniedziałek 7.12.2026 zmierzyć od 17:05 i wpisać wynik.** USA 15 minut po zamknięciu (22:15). **Automatyczny pomiar (7.12.2026 17:05-18:30, `pipeline/pomiar_gpw.py`, okno w `spolki.pomiar_okno`):** tylko tego dnia wyzwalacz budzi `spolki.yml` przy każdym budziku (co 5 minut zamiast co 15), a przebieg odpytuje archiwum o sesję dnia i zapisuje PIERWSZĄ próbkę z niezerowym obrotem w prywatnej pamięci (`spolki_stan.json`, pole `pomiar_gpw`: minuty po zamknięciu, godzina, liczba prób); od tej chwili `lag_gpw` używa jej (zaokrąglona w górę do 5 min, tylko gdy 0-240) zamiast założenia. Plik `opoznienia_publikacji.json` automat nie edytuje: wartość do ręcznego wpisania jest w dzienniku i podsumowaniu przebiegu (wiersz `DO RECZNEGO WPISANIA`). Poza oknem nic się nie zmienia. Nie sprawdzone na żywo. Archiwum milczy ponad `gpw_zapas_po_min` (90): zapas Yahoo; twarda awaria archiwum (403, uszkodzony plik): zapas od razu.
- **Workflow:** `.github/workflows/spolki.yml` (pamięć z prywatnego repo, `python -m pipeline.spolki`, zapis do prywatnego repo; zapis tylko z `main`) budzi zadanie `spolki_wyzwalacz` w `strona.yml` przy budziku z cron-job.org (co 15 minut od 15:00 do 01:00 UTC w dni robocze). `strona.yml` niczego ze spółek nie publikuje (pilnuje tego test).
- **`ostrz`:** opcjonalna tablica do 6 krótkich napisów (zamrożona seria, kwarantanna, M7 YAML starszy niż 100 dni, brak liczby akcji, zapas, niezgodny szczyt). Rdzeń pomija nieznane pola (sprawdzone: `parseSpolki` na prawdziwym wyniku automatu), więc do Diagnostyki pilota trafia na razie tylko to, co daje `spolkiDiagnostics` z flag; wyświetlenie `ostrz` to osobne zadanie firmware. Ostrzeżenia są też adnotacjami przebiegu (bez kursów).
- **Rozmiar:** w testach 5,8 KB przy zmyślonych danych, najgorszy przypadek (wszystkie flagi, długie liczby, 6 ostrzeżeń) poniżej budżetu 8 KB, pilnuje go test.
- **Nie sprawdzone na żywo:** układ prawdziwego arkusza XLS GPW (parser szuka nagłówka po nazwach kolumn, test na arkuszu zbudowanym wg opisu; `python -m pipeline.spolki --rozpoznaj-xls plik.xls` pokazuje, co rozpoznał), odpowiedzi Yahoo z Actions (blokada 403 lub 429 wstrzymuje źródło, bez obchodzenia), działanie zadania `spolki_wyzwalacz` (workflow musi być na `main`), pierwszy seed. Pobieranie `spolki.json` w firmware i wpisy `ostrz` w Diagnostyce: zadanie firmware.

## Format `kalendarz.json` (wersja 1, 5.12.2026)

Osobny plik (nie `dane.json`, którego budżet to 28 KB). Generuje go `python -m pipeline.kalendarz mock/kalendarz_2026-12.yaml -o mock/kalendarz.json --wartosci tools/podglad/kalendarz_przyklad_wartosci.json --teraz 2026-12-05T10:00:00Z --mock` (`pipeline/kalendarz.py`). Źródłem jest YAML z listą zdarzeń (jedna pozycja w jednej linii `- {klucz: wartość, ...}`); czytnik YAML jest własny i celowo wąski (komentarze całych linii, pola skalarne, nieznane pole to błąd z numerem linii). Wybrałem to zamiast dopisania PyYAML do `pipeline/requirements.txt`, bo plik ma stały kształt, a nowa zależność w automacie to ryzyko wersji bez zysku; jeśli YAML kiedyś urośnie (zagnieżdżenia), wtedy zależność ma sens.

Czas lokalny źródła (`godzina` + `strefa`) zamienia biblioteka zoneinfo (pakiet `tzdata` jest w `pipeline/requirements.txt`), nie stała różnica: w tygodniach, gdy USA mają już czas letni (od 8.03.2026), a Europa jeszcze zimowy (do 29.03), oraz 26-31.10 różnica wobec Warszawy to 5 h, nie 6 (testy `pipeline/testy/test_kalendarz.py` i `tests/test_kalendarz.cpp`). `dzien` to data w Warszawie.

```
{"wersja":1,"wygenerowano_utc":"...","mock":true,"uwaga":"MOCK: ...",
 "zdarzenia":[{"id","kraj","etykieta","tydzien","miesiac","waznosc"(1-3),"rodzaj"(dane|bank|gielda|spolka),"dzien":"RRRR-MM-DD",
               "utc":"...Z"(brak = brak godziny),"godzina_status"(potwierdzona|zwyczajowa|brak),
               "pop","wyn","opis","godzina_tekst","gwiazdka"}, ...],
 "sesje":[{"dzien","gielda":"GPW|NYSE","stan":"zamknieta|skrocona","zamkniecie_utc"}, ...],
 "bez_daty":[["PL","PKB"], ...]}
```

- `tydzien` i `miesiac`: skróty do widoków tygodnia i miesiąca (miesiąc tylko z listy CPI PKB FED NFP EBC BOE BOJ BOK RPP PCE PPI HCP RET W20 WYG; pusty, gdy etykieta nie ma miejsca na liście).
- `pop` i `wyn`: wartości jako tekst do pokazania (np. `+100K`, `3.50`). Banki ("tekst banków" `3.75>3.50`) składa tablica z `pop` i `wyn` (`rodzaj` bank), więc plik nie powtarza tekstu. `wyn` pojawia się w pliku dopiero po publikacji.
- `opis` (tekst w kolumnie wartości zamiast POP i WYN, np. POSIEDZENIE), `godzina_tekst` (tekst zamiast godziny, np. DZIEN), `gwiazdka` (data przykładowa): pola opcjonalne, w YAML tak samo nazwane.
- `sesje`: dni giełd (GPW, NYSE) zamknięte albo skrócone; rdzeń robi z nich wiersze z kodami giełd (GPW, NYS, `1/2`).
- `bez_daty`: pozycje YAML bez daty (do 12), do przypomnienia w Diagnostyce pilota ("do uzupełnienia na najbliższe 30 dni"). Konwerter nie ma własnej reguły okna 30 dni: przypomina o wszystkich pozycjach bez daty.
- `bez_zrodla` (opcjonalne, 1): pozycja `bank` z godziną, ale bez pola `wartosc` w YAML (np. konferencja NBP), czyli bez źródła WYN; Diagnostyka pilota nie ostrzega o niej. Pomijane w pliku mocku.
- Diagnostyka decyzji banków (6.12.2026, `calendarDiagnostics` w `core/calendar_data`): pozycja `bank` z godziną i ważnością >= 2 bez `wyn`, której termin minął o ponad 30 minut, daje w Diagnostyce pilota (`kalendarzBezWyn` w `/api/stan`) linię z bankiem, godziną decyzji i minutami po terminie; znika po pojawieniu się WYN albo po 14 dniach. Dziennik minut w automacie (`stan.json`, `kalendarz.dziennik`, linia `DECYZJA` w przebiegu, ostrzeżenie `BRAK WYN po 30 min`) i tabela żywych sprawdzianów: `docs/16_zywe_sprawdziany_decyzji.md`. Na żywo niesprawdzone.
- **Rozmiar:** `mock/kalendarz.json` 5918 B (27 zdarzeń, 5 sesji, 8 pozycji bez daty). Pamięć na tablicy: `CalEvent` ma 88 B, 32 wpisy to ok. 2,8 KB (do ok. 5,6 KB przy zapasie wektora) plus przejściowo tekst pliku. Wartości POP i WYN w mocku są PRZYKŁADOWE (wymyślone).
- **Co zostaje (osobne zadania, nie zrobione):** automat pobierający daty i wartości (BLS iCal, BEA, Eurostat, FRED dla POP i WYN), publikacja `kalendarz.json` w prywatnym repo i na stronie, odświeżanie WYN w minutach publikacji. Pobieranie pliku w firmware jest podpięte (5.12.2026: co 45 minut i okna publikacji z samego pliku, `docs/09_odswiezanie.md`; na sprzęcie nieuruchomione). Uwaga: `heatmapy.json` firmware dotąd nie pobiera.

- **Automat kalendarza (5.12.2026, kod i testy na fixturach, na żywo nie sprawdzony):** opis w sekcji "Automat kalendarza" niżej. Zostaje: pobieranie pliku w firmware (jak `heatmapy.json`, osobne zadanie) i pomiar opóźnień źródeł.

## Automat kalendarza (`pipeline/kalendarz_auto.py`, `kalendarz_zrodla.py`)

- **Wejście:** lista terminów `pipeline/kalendarz_terminy.yaml` (prowadzona ręcznie, kopia listy z `mock/`, do akceptacji właściciela; `mock/kalendarz_2026-12.yaml` zostaje do makiet). Nowe pola pozycji: `wartosc` (skąd POP i WYN: `zrodlo:seria:tryb:format[:param]`, opis trybów w nagłówku `kalendarz_auto.py`), `termin` (data i godzina z iCal: `bea:fragment opisu`), `oczekiwana` (data orientacyjna pozycji bez daty).
- **Źródła wartości:** FRED przez API (sekret `FRED_API_KEY`; bez klucza pozycje z FRED mają B/D, jedną uwagę w raporcie i adnotację przebiegu, to nie awaria), Eurostat (API statystyczne `prc_hicp_minr`, `namq_10_gdp`, `une_rt_m`, odpowiedź JSON-stat z polem `updated`), ONS (JSON szeregów: CPI r/r `D7G7`, PKB kw/kw `IHYQ`), GUS BDL (parser roczny, bez użycia, patrz niżej). Terminy: iCal BEA (godziny w UTC, potwierdzają 8:30 ET); BLS iCal zaimplementowany, ale odpowiedział 403 (Akamai, "Access Denied", jedno zapytanie 5.12.2026), więc żadna pozycja go nie używa i zabezpieczeń nie obchodzimy. RPP, NBP, Census, Fed, EBC, BoE, BoJ, BoK: daty z YAML. Japonia i Korea: tylko termin.
- **POP i WYN:** WYN dopiero po terminie publikacji i gdy źródło ma wartość dla okresu (PKB US i EZ: gdy źródło zostało zaktualizowane po terminie). POP liczony przed publikacją i zamrażany w pamięci automatu (`stan.json`, pole `kalendarz.pop`), bo po publikacji źródła podają dane już skorygowane; stała `pop` z YAML (np. `B/D*` przy CPI US r/r) wygrywa. Banki (decyzja właściciela 5.12.2026, tryb `bank`, źródło `stopy`): WYN decyzji bierze się z mechanizmu stop tablicy (`stan["ostatnie"]["stopa_KOD"]`, te same dane co `stopy` w `dane.json`), nie z FRED. FRED zapisuje stopę od dnia wejścia w życie, więc nie nadaje się na WYN w dniu decyzji. POP to stopa sprzed decyzji zamrożona w `stan.json` (przy każdym przebiegu przed terminem; bez zamrożenia ostatni zapis historii sprzed dnia decyzji). WYN tylko po terminie i tylko gdy data odczytu stopy dochodzi do dnia decyzji (odczyt starszy: brak WYN, nigdy stara wartość). Zmieniona stopa pojawia się od razu; stopa równa POP czeka na odczyt z dnia wejścia w życie (`param`: Fed 1, EBC 6, PL 1, reszta 0), bo wcześniej źródło mogło jeszcze nie odnotować zmiany. FRED (DFEDTARU dla US, ECBDFR dla strefy euro) jest tylko kontrolą wsteczną: gdy ma już odczyt z dnia wejścia w życie i różni się od WYN ze stop, w raporcie jest ostrzeżenie (bez liczb), WYN się nie zmienia (kontrola potrzebuje `FRED_API_KEY`). Po 24 h od decyzji bez WYN raport daje ostrzeżenie `po decyzji brak swiezej stopy w stopach` (do 14 dni). Wejście listy terminów: `wartosc: "stopy:KOD:bank:st:param"` (KOD z `plan_zrodel.KRAJE`, strefa euro to `DE`). WYN decyzji Fed, EBC i BoE w pierwszej kolejności z komunikatu prasowego banku (od 5.12.2026, sekcja "Komunikaty prasowe banków" niżej), mechanizm stop jest zapasem. Co obejmuje mechanizm, kiedy dostaje nową wartość i jak szybko kalendarz ją pokazuje: sekcja "Decyzje banków w kalendarzu" niżej.
- **Przeliczanie:** przy każdym budowaniu `dane.json` (ok. co 25 minut, źródła z pamięci do 3 h); przez 12 h po terminie publikacji źródła pozycji są pobierane od nowa przy każdym przebiegu; do tego okna w minutach publikacji (+2, +7, +15, +30 min po terminie plus szacowane opóźnienie źródła, `kalendarz_min` w `pipeline/opoznienia_publikacji.json`, bez pomiaru) wymuszają budowanie (`okno_kalendarz` w `strona.yml`, flaga `--wymus-kalendarz`). Okna liczone z terminów w YAML, bez poprawek z iCal.
- **Plik:** `kalendarz.json` powstaje obok `dane.json` (w katalogu pamięci automatu; po N1 etap 2 trafia na gałęzie `stan` i `main` prywatnego repo, a na stronie jest tylko przykład). Zawiera tylko dane publiczne (terminy i wartości makro), nie koliduje z zasadą prywatności; co do praw do wartości z FRED ma ten sam status co `dane.json` (do rozstrzygnięcia na końcu projektu), a w etapie 3 prywatnego repo powinien zniknąć z publicznych miejsc razem z `dane.json`. ETag i 304 działają tak samo jak dla `dane.json` (GitHub Pages i Contents API nadają je same); pobieranie w firmware to osobne zadanie.
- **Okno i rozmiar:** w pliku zdarzenia od 31 dni wstecz do 62 dni naprzód. Budżet 8000 B, test go pilnuje; po przekroczeniu odpadają zdarzenia najmniej ważne i najdalsze od dziś (uwaga w raporcie). Plik z produkcyjnej listy bez wartości: ok. 5,7 KB.
- **Błędy:** brak albo uszkodzona lista terminów zostawia poprzedni plik (uwaga w raporcie); błąd źródła daje B/D tylko w tej pozycji; stara odpowiedź z pamięci jest używana do 9 h po błędzie. Uwagi z prefiksem `kalendarz:` są w raporcie i w adnotacjach przebiegu.
- **Przypomnienie "do uzupełnienia na najbliższe 30 dni":** tylko dla pozycji bez daty z polem `oczekiwana` (data orientacyjna) w ciągu 30 dni. Z samego `data: null` nie da się ustalić, kiedy pozycja będzie potrzebna, więc pozostałe zostają tylko w `bez_daty` (Diagnostyka pilota). Pole ustawiłem tylko dla protokołu FOMC (reguła z `uwaga`: ok. 3 tygodnie po posiedzeniu, 30.12.2026); resztę ustala właściciel.
- **Diagnostyka FRED (5.12.2026):** `python -m pipeline --sprawdz-fred` wypisuje dla każdej serii FRED z listy terminów jedną linię `SERIA: id, ostatnia data: RRRR-MM-DD, OK` albo `SERIA: id, BLAD: powod` (bez wartości i bez klucza; kod wyjścia 1 przy błędzie). Ręczny workflow `.github/workflows/kalendarz-fred.yml` (`workflow_dispatch`, sekret `FRED_API_KEY`) uruchamia to i jeden przebieg budowy kalendarza w katalogu tymczasowym, bez publikacji i commitów; zadziała dopiero po wejściu pliku na `main`. Strony serii FRED (publiczne, tylko metadane) przeczytane 5.12.2026: nazwy, jednostki i sezonowość zgodne z użyciem w YAML (CPIAUCNS bez korekty dla r/r, CPIAUCSL z korektą dla m/m).
- **Czego nie sprawdzono:** żadne zapytanie do FRED (brak klucza; identyfikatory serii PAYEMS, CPIAUCNS, CPIAUCSL, PPIFIS, RSAFS, PCEPI, A191RL1Q225SBEA, DFEDTARU, ECBDFR z YAML nie zweryfikowane przez API; strony DFEDTARU i ECBDFR czytane 5.12.2026, patrz niżej), format odpowiedzi `fred/series` (pole `last_updated`) z dokumentacji, nie z odczytu. Eurostat, ONS i BEA: format potwierdzony jednym zapytaniem 5.12.2026, fixtury w testach mają wymyślone liczby. GUS: w BDL nie znalazłem miesięcznego CPI ani kwartalnego PKB (zmienna 217230 jest roczna), szybki szacunek CPI w BDL nie występuje, więc PL CPI flash i PKB PL mają tylko termin; parser BDL jest roczny i nieużywany. Pole `updated` Eurostatu (11:00 CET przy HICP) potwierdzone tylko jednym odczytem.

### Decyzje banków w kalendarzu (5.12.2026)

Decyzja właściciela: WYN decyzji ma być w dniu i minucie decyzji, nie po kilku dniach, więc bierzemy go ze stop tablicy. Stan faktyczny kodu (nie opis z rozmowy): **stopy nie miały wcześniej własnych okien po decyzjach.** Źródła stop miały tylko odstęp w pamięci (`co_ile_h`: bezpośrednie źródła banków 1 h, NY Fed, FRED i BIS 6 h), a przebieg budowano co ok. 25 minut, więc nowa stopa mogła czekać do godziny (BIS, NY Fed 6 godzin). Dodane teraz: w 12 godzin po terminie decyzji z listy terminów źródła stop tego kraju (cały łańcuch) są brane od nowa przy każdym przebiegu (`zrodla_stop_w_oknie`, wywoływane w `pipeline/__main__.py` przed złożeniem `stopy`), a okna kalendarza (`pipeline/okna_otwarcia.py`, rodzaj `kalendarz`, punkty +2, +7, +15 i +30 minut po terminie, opóźnienie `stopy` = 0 w `opoznienia_publikacji.json`) wymuszają budowanie w tych samych minutach, w których `dane.json` i `kalendarz.json` powstają razem. Pozycje bez godziny (BoJ, RPP) nie mają okna: stopa czeka na zwykły odstęp źródła (1 h, BIS 6 h).

| Bank | Źródło WYN (łańcuch stop) | Kiedy źródło ma nową stopę | Uwagi |
|---|---|---|---|
| EBC | `ebc_stopa` (FM/D DFR, seria dzienna do bieżącego dnia, dane z datą `<= dziś`), zapas BIS XM | gdy seria EBC odnotuje nową stopę; zakładamy datę wejścia w życie (środa po posiedzeniu, +6 dni), czego z komputera Claude nie sprawdziłem | zmieniona stopa pojawi się w kalendarzu dopiero wtedy; WYN "bez zmiany" po 6 dniach (`param` 6). Jeśli API EBC publikuje nową stopę z datą wejścia w życie wcześniej niż ten dzień, filtr `<= dziś` w `ebc_depozytowa` ją ukrywa do tej daty; nie ruszałem go, bo nie umiem tego sprawdzić na żywo |
| Fed (FOMC) | `nyfed` (`refRates/unsecured/effr`, pole `targetRateTo` przy dacie `effectiveDate`), zapas FRED DFEDTARU | NY Fed podaje EFFR za dzień D następnego dnia roboczego rano, a nowa górna granica obowiązuje od D+1, więc odczyt z nową granicą jest najwcześniej rano w D+2 (czas USA) | najpóźniejszy z banków pod względem tego źródła; `param` 1 |
| BoE | `boe_stopa` (IADB IUDBEDR, dziennie), zapas BIS | stopa wchodzi w życie w dniu decyzji, ale kiedy IADB dopisuje ten dzień, nie zmierzono (parser nie był sprawdzony na prawdziwych danych, wyżej) | `param` 0, więc WYN pojawi się, gdy IADB ma punkt z dnia decyzji |
| BoJ | tylko BIS (JP) | BIS bywa spóźniony o tygodnie | WYN prawdopodobnie `B/D` z ostrzeżeniem w raporcie po 24 h; brak własnego źródła, nie wymyślam |
| RPP (PL) | `nbp_stopa` (plik `static.nbp.pl/dane/stopy/stopy_procentowe.xml`, tylko stan bieżący), zapas BIS | w chwili, gdy NBP zmieni plik (kiedy po posiedzeniu, nie sprawdzono); strony NBP/RPP dla automatów bywają zablokowane i tego nie obchodzimy | plik ma dla tablicy datę odczytu "dziś", więc rozstrzyga reguła `param` 1 (zmieniona stopa od razu, bez zmiany następnego dnia) |

Wniosek: w dniu i minucie decyzji kalendarz pokaże WYN tylko wtedy, gdy źródło stop ma już nową stopę w odczycie z dnia decyzji (zmiana widoczna od razu w oknie), co zależy od banku: realnie BoE (jeśli IADB dopisuje dzień od razu) i PL (jeśli NBP zmienia plik od razu). EBC i Fed w obecnym mechanizmie dostają nową stopę z opóźnieniem wynikającym z daty wejścia w życie i publikacji, bez FRED jest to szybciej niż 6 dni tylko dla Feda (ok. 1-2 dni). Dlatego od 5.12.2026 WYN bierze się w pierwszej kolejności z komunikatu prasowego banku (sekcja niżej), a mechanizm stop z tej tabeli jest zapasem.

#### Komunikaty prasowe banków jako źródło WYN (decyzja właściciela 5.12.2026)

Decyzja właściciela: WYN decyzji ma pojawiać się w minucie decyzji, z oficjalnych komunikatów prasowych (kanał RSS albo strona komunikatu na oficjalnej domenie banku, bez obchodzenia blokad). Kod: `pipeline/zrodla/komunikaty.py` (parsery), `plan_zrodel.KOMUNIKATY` (źródła w Pobieraczu: `komunikat_fed`, `komunikat_ebc`, `komunikat_boe`), `kalendarz_auto.zastosuj_komunikat` (wpięcie), `okna_otwarcia.cykl_bankow` (okna). Jeden odczyt każdego kanału i strony wykonany 5.12.2026 klientem `tablica-led-dane/1.0` (ogólna nazwa, bez danych właściciela): wszystkie odpowiedziały 200, nic nie jest zablokowane.

| Bank | Kanał (adres) | Układ kanału | Komunikat o decyzji | Zdanie z decyzją (wyrażenie dopasowuje tylko je) | Stopa w WYN |
|---|---|---|---|---|---|
| Fed | `https://www.federalreserve.gov/feeds/press_monetary.xml` | RSS 2.0, `title`, `link` i `guid` w CDATA, `pubDate` w GMT (`Wed, 28 Oct 2026 18:00:00 GMT`), kategoria `Monetary Policy`; pozycje od najnowszej | tytuł `Federal Reserve issues FOMC statement`, adres `.../newsevents/pressreleases/monetaryRRRRMMDDa.htm`; data przy tytule w tekście strony (`October 28, 2026 Federal Reserve issues FOMC statement`) | `The Committee decided to maintain the target range for the federal funds rate at 3-3/4 to 4 percent` (też `lower ... by 1/4 percentage point to X to Y percent`, `raise ... to X to Y percent`; stopy jako ułamki `3-3/4`) | górna granica (format kalendarza jak dotąd); przedział musi mieć szerokość 1/4 pp |
| EBC | `https://www.ecb.europa.eu/rss/press.xml` | RSS 2.0 bez CDATA, 15 pozycji (komunikaty, przemówienia, wywiady), `pubDate` z przesunięciem (`Fri, 04 Dec 2026 14:00:00 +0100`), w adresach podwójny ukośnik po domenie (`europa.eu//press/...`, kod go normalizuje); brak `description` | tytuł `Monetary policy decisions`, adres `.../press/pr/date/RRRR/html/ecb.mpRRMMDD~skrót.en.html` (data w adresie); w tekście strony `Monetary policy decisions 29 October 2026` | `The interest rates on the deposit facility, the main refinancing operations and the marginal lending facility will remain unchanged at 2.50%, 2.65% and 2.90% respectively.` (też `will be increased|decreased to ...`) | stopa depozytowa (pierwsza z trzech, kolejność depozytowa < odnawialna < kredytowa sprawdzana) |
| BoE | `https://www.bankofengland.co.uk/rss/news` (kanał publikacji `rss/publications` nie zawiera komunikatu) | RSS 2.0 (50 pozycji, `ttl` 60), `guid` w klamrach, `pubDate` z `Z` (`Thu, 05 Nov 2026 12:00:00 Z`) | tytuł `Bank rate increased to 4% - November 2026 Monetary Policy Summary and Minutes` (też `maintained at`), adres `.../monetary-policy-summary-and-minutes/RRRR/miesiac-RRRR`; w tekście strony `Published on 05 November 2026` | `the Monetary Policy Committee (MPC) voted by a majority of 8-1 to increase Bank Rate by 0.25 percentage points, to 4%.` (też `voted unanimously to maintain Bank Rate at 3.75%`); zdanie o głosie mniejszości jest pomijane | Bank Rate; musi zgadzać się z liczbą w tytule komunikatu w kanale |
| BoJ | `https://www.boj.or.jp/en/rss/whatsnew.xml` (RSS 2.0, `pubDate` `Fri, 04 Dec 2026 16:00:00 +0900`, tytuły bez opisu) | lista `.../mpmdeci/state_RRRR/index.htm` ma tylko tytuły i linki | **komunikat `Statement on Monetary Policy` jest tylko PDF** (`.../mpmdeci/mpr_2026/k261030a.pdf`); w pobranym PDF tekst zdania o stopie jest w czcionkach z własnym kodowaniem i prostym wydobyciem tekstu nie do odczytania (odczytałem tylko nagłówek i daty) | brak | **BoJ bez komunikatu, zostaje dotychczasowy mechanizm (BIS)**; potrzebna biblioteka PDF albo jej własny parser, czego nie dodawałem |
| RPP | plik XML NBP (strony NBP blokują automaty, nie obchodzimy) | bez zmian | bez zmian | bez zmian | zostaje mechanizm stop |

**Zasady przyjęcia komunikatu** (`kalendarz_auto.sprawdz_komunikat`, `komunikaty.py`):
- komunikat musi mieć datę dnia decyzji (`data` pozycji w YAML, w strefie banku): data musi się zgadzać w adresie albo kanale, w czasie publikacji z kanału i w tekście strony, inaczej błąd źródła; komunikat z innego dnia jest odrzucony (w pierwszej godzinie po terminie po cichu, bo komunikat mógł jeszcze nie wyjść, potem ostrzeżenie `komunikat banku odrzucony (inny dzien)`);
- stopa musi mieścić się w +-1 pp od bieżącej (POP zamrożony przed decyzją, bez niego historia stop sprzed dnia decyzji); poza zakresem albo bez stopy odniesienia: odrzucona z ostrzeżeniem bez liczb;
- adres komunikatu musi być https na oficjalnej domenie banku (`federalreserve.gov`, `ecb.europa.eu`, `bankofengland.co.uk`);
- brak dopasowania, zmiana układu strony albo źródło niedostępne (403 i 429 wstrzymują źródło na 6 godzin w Pobieraczu, timeout na 1 godzinę): dotychczasowy mechanizm (seria dzienna i NY Fed, BoE IADB, BIS; potem FRED jako kontrola wsteczna);
- komunikat "stopy bez zmian" daje WYN = POP od razu (EBC nie czeka 6 dni, Fed nie czeka na wejście w życie);
- przyjęty WYN jest zapamiętany w `stan["kalendarz"]["komunikat"]` (60 dni) i zostaje; gdy stopa ze stop różni się potem od komunikatu, w raporcie jest ostrzeżenie bez liczb (WYN z komunikatu zostaje).

**Kiedy źródło jest pytane:** od terminu decyzji z listy terminów (pozycje `rodzaj: bank` z godziną: FOMC, EBC, BoE) do 12 godzin po nim, przy każdym przebiegu od nowa (`swieze` w Pobieraczu), dopóki komunikat nie zostanie przyjęty. Koszt: kanał i jedna strona na przebieg. Budowanie wymuszają punkty +2, +7, +15, +30 minut oraz cyklicznie co 5 minut od 5 minut przed terminem do 30 minut po nim (`docs/09_odswiezanie.md`). Pozycje bez godziny (BoJ, RPP) nie mają okna.

**Testy:** `pipeline/testy/test_komunikaty.py`, fixtury ZMYŚLONE (daty i stopy wymyślone, układ jak w odczytanych odpowiedziach): bez zmian, podwyżka, obniżka, komunikat z innego dnia, stopa spoza +-1 pp, źródło niedostępne (403, wstrzymanie, fallback), EBC 17.12.2026 14:15 daje WYN w pierwszym oknie (13:17Z), BoJ i RPP bez pytań do sieci. Parsery sprawdziłem też ręcznie (poza repo) na prawdziwych odpowiedziach z 5.12.2026: Fed 28.10.2026, EBC 29.10.2026 i BoE 5.11.2026 dały poprawne daty i stopy.

**NIESPRAWDZONE (pierwszy żywy odczyt):** zachowanie na żywo w dniu decyzji. Nie wiadomo, o której minucie kanał RSS dostaje pozycję względem godziny komunikatu (kanały mogą się spóźniać o minuty; Fed i EBC są pytane w punktach co 5 minut), czy komunikaty grudniowe (FOMC z SEP 9.12, EBC z projekcjami 17.12, BoE 17.12) mają ten sam układ zdania co odczytane (październik i listopad; zdania o podwyżce i obniżce EBC i Fed są w wyrażeniach z pamięci, nie z odczytu), czy serwery nie odmówią automatom z GitHub Actions (odczyt wykonano z komputera Claude) i jak kanały zachowują się pod obciążeniem w dniu decyzji. Godziny: Fed 14:00 ET potwierdzone w kanale (`18:00 GMT` w październiku), EBC 14:15 CET (strona EBC: komunikat o 14:15 CET), BoE 12:00 (`12:00:00 Z`).

#### FRED DFEDTARU i ECBDFR (strony serii czytane 5.12.2026, bez klucza)

- DFEDTARU (Federal Funds Target Range - Upper Limit, wydawca: Board of Governors, release FOMC Press Release): seria dzienna, 7-dniowa, procent. Opis: "The data updated each day is the data effective as of that day." Wniosek: FRED zapisuje nową górną granicę **od dnia wejścia w życie (dzień po decyzji FOMC)**, nie od dnia decyzji; strona nie podaje wprost reguły, więc to wniosek z opisu ("effective") i z tego, że Fed zmienia granicę od następnego dnia po posiedzeniu. Obserwacja za dzień pojawia się rano tego dnia (odczyt strony: ostatnia obserwacja z 5.12, aktualizacja 5.12 o 7:01 CST), czyli w dniu decyzji FRED nie ma jeszcze nowej granicy. Nie nadaje się więc na WYN w dniu decyzji.
- ECBDFR (Deposit Facility Rate for Euro Area): seria dzienna, 7-dniowa; opis nie mówi, czy data to dzień decyzji czy wejścia w życie; ostatnia obserwacja 4.12, aktualizacja 4.12 o 7:17 CST, źródło ECB (Key ECB Interest Rates). Stopa depozytowa EBC wchodzi w życie po kilku dniach od decyzji, więc nie nadaje się na WYN w dniu decyzji.
- Użycie w kodzie: tylko kontrola wsteczna (`kontrola_fred`), ostrzeżenie w raporcie bez zmiany WYN. `--sprawdz-fred` nadal sprawdza obie serie.
- Niesprawdzone: dokładna data pierwszej obserwacji po zmianie stopy w historii obu serii (nie czytałem historii przez API, brak klucza).
