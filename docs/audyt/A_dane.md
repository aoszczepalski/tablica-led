# Audyt A: poprawność danych (5.12.2026)

Zakres: wartości z gałęzi `dane` (325 commitów, 29.11 18:59 do 5.12 11:03 UTC, `dane.json`, `stan.json`, `historia/2026.csv`) porównane z niezależnymi źródłami, plus czytanie kodu `pipeline/` i reguły świeżości. Stan kodu: gałąź robocza od `8ae3e11`. Uwaga: wdrożony na Pages `dane.json` pochodzi ze starszego kodu niż ten gałąź (np. `szara_od_utc` rentowności bez marginesu 5 min: `10:30:00` zamiast `10:35:00`; heat mapy i commit `9dba26c` nie są wypchnięte na `main`). Wnioski o kodzie dotyczą gałęzi, o danych: tego, co automat faktycznie opublikował.

Czego nie zrobiłem: nie obchodziłem żadnej blokady. Zapytanie do GPW Benchmark `chart-json.php` zwróciło mi pustą odpowiedź (bez nagłówków automatu), więc źródła GPW nie sprawdzałem na żywo, tylko z historii automatu. Wiele serwisów wyszukiwarki nie miało notowań z 4.12, więc część pozycji ma tylko odniesienie pośrednie (opisane w tabeli).

## Najważniejsze ustalenia (kolejność wagi)

| # | Waga | Obszar | Krótko |
|---|---|---|---|
| A1 | krytyczne | kontrakty ZLOTO, SREBRO, ROPA | Zmiany W i M mieszają kontrakty (rolowanie Yahoo): ROPA W pokazuje -3,99%, a rzeczywiście jest +0,87% (zły znak) |
| A2 | ważne | wszystkie dzienne i miesięczne źródła | Brak ochrony przed cofnięciem daty: US 1.12, NZ i CR 4.12 cofnęły się o miesiąc, a cofnięcie włącza "nowość" w rotacji |
| A3 | ważne | PL 10Y | Automat bierze wynik pierwszego fixingu BondSpot (rano), potem poprawia go drugim (do 8 pb), doc mówi "drugi fixing" |
| A4 | ważne | WIG, WIG20, MWIG40, SWIG80 | GPW Benchmark dostarcza wartość dopiero 2-3 h po zamknięciu (18:01-18:46 UTC), nigdy w sesji; założone 20 min |
| A5 | ważne | US 10Y | US Treasury w 2 z 5 sesji wartość weszła przez FRED 25 h po zamknięciu; 4.12 nadal jej nie ma po 15 h; zapisane opóźnienie 3,5 h (2 próbki) |
| A6 | ważne | `opoznienia_publikacji.json` | Wartości w większości zgodne z pomiarem, kilka do poprawy (tabela w sekcji Opóźnienia) |
| A7 | drobne | GB, historia, ATH, heat | Zebrane niżej |

## A1. Rolowanie kontraktów psuje zmiany W i M (krytyczne)

**Dowód.** `pipeline/zrodla/rynki.py:30-50`: dla `GC=F`, `SI=F`, `BZ=F` pobierane są świece dzienne `range=3mo` z Yahoo (ciągły kontrakt, bez korekty rolowania), a do tego do ostatniego punktu wpisywana jest cena bieżąca `regularMarketPrice`. `skladanie.py:183-186` liczy M i W jako stosunek ostatniej wartości do zamknięcia sprzed miesiąca i 7 dni. D idzie z `regularMarketChangePercent` Yahoo (ten sam kontrakt, poprawne).

Sprawdziłem na żywo (5.12, Yahoo v8 chart, ten sam endpoint co automat) konkretne kontrakty. Przykład ZLOTO 4.12: `GC=F` zamknięcie 27.11 = 3639,6 to kontrakt grudniowy `GCZ26` (tam też 3639,6), a 12-04 = 3783,3 to kontrakt lutowy `GCG27` (tam też 3783,3). Skok rolowania na 27.11: `GCG27` 3668,5 minus `GCZ26` 3639,6 = +28,9 (+0,8%).

| Pozycja | Wartość pokazana W / M | Ten sam kontrakt (liczone przeze mnie) W / M | Różnica W / M | Co się stało |
|---|---|---|---|---|
| ZLOTO | +3,95% / -7,11% | +3,13% / -7,88% (GCG27: 3783,3 względem 3668,5 i 4106,8) | +0,82 / +0,77 pp | Dec -> Feb, kontango |
| SREBRO | +6,85% / -11,51% | +5,54% / -12,87% (SIH27: 46,123 względem 43,702 i 52,936) | +1,31 / +1,36 pp | Cena bieżąca to marzec `SIH27` (46,123), a świeca 4.12 w `SI=F` jest jeszcze grudniowa `SIZ26` (45,683): jedna odpowiedź Yahoo miesza dwa kontrakty |
| ROPA | -3,99% / -3,16% | +0,87% / -0,59% (BZG27: 91,63 względem 90,84 i 92,17) | -4,86 / -2,57 pp | Jan (wygasł 30.11) -> Luty, silna backwardacja (luty o ok. 5 USD niżej); znak W się odwraca |

Dodatkowe potwierdzenie ropy: spot Brent z FRED `DCOILBRENTEU` wynosił 1.12 98,28 USD, kontrakt `BZ=F` 94,79; różnica spot minus kontrakt skoczyła z ok. -0,2..-1,8 USD (do 25.11) do -3,5..-4,5 USD (od 27.11), czyli w dniach rolowania.

**Skutek dla tablicy.** Na pasku złoto, srebro i ropa pokazują M i W przesunięte o 0,8 do 5 pp (ropa: znak). D, wartość i data są poprawne. ATH kontraktów liczone z tego samego sklejanego szeregu ma ten sam rodzaj błędu (rząd 1% dla złota i srebra, więcej dla ropy w backwardacji), ale to mniej widoczne.

**Poprawka.** Do decyzji właściciela (zmienia liczby na tablicy). Wariant zalecany: W i M liczyć z jednego, jawnego kontraktu, tego, na który wskazuje cena bieżąca (kalendarz: złoto luty/kwiecień/czerwiec/sierpień/październik/grudzień, srebro mar/maj/lip/wrz/gru, Brent miesięczny; symbole Yahoo działają, np. `GCG27.CMX`, `SIH27.CMX`, `BZG27.NYM`), z bieżącym sklejaniem jako zapasem i z ostrzeżeniem w raporcie, gdy kontrakty się różnią. Wariant najtańszy: pokazywać `--` w M i W przez kilka sesji po rolowaniu (wykrycie: skok `GC=F` vs `regularMarketChangePercent` większy niż próg). Koszt: średni (wariant 1) albo mały (wariant 2). Ryzyko: nazwy symboli Yahoo (nieoficjalne); test na nagranych odpowiedziach w `pipeline/testy`.

**Rozstrzygnięcie na sprzęcie:** nie dotyczy (to dane). Wystarczy po poprawce porównać M i W trzech pozycji z tabelą wyżej.

## A2. Cofanie daty wartości, fałszywa "nowość" w rotacji (ważne)

**Dowód.** `skladanie.py:44-98` (`_wartosc`) bierze pierwsze źródło łańcucha, które nie rzuca błędu i akceptuje jego ostatnią datę, nawet gdy jest starsza niż zapamiętana `ostatnia["data"]` (tylko wyjątek dla miesięcznego zapasu przy dziennym głównym). Zdarzenia z historii `dane`:

- `2026-12-01T21:11Z` US: `ustreasury` 4,93 z 30.11 -> `fred_dgs10` 4,94 z 27.11 (cofnięcie o sesję i o 1 pb wartości, `zrodlo` zmienia się; potem 23:32 wraca 4,93).
- `2026-12-04T19:46Z` NZ: `oecd_10y` 4,78 (30.11, listopad) -> 5,01 (31.10, październik). CR: 6,194 -> 6,226. W momencie audytu OECD zwraca listopad dla NZ (4,78), CR (6,194), MX (9,28), KR (3,902): to znaczy, że zwykła odpowiedź OECD bywa niekompletna (raz bez najnowszego miesiąca), a automat bierze ją bez porównania z tym, co już pokazał.
- Stopy: CH 3.12 (`bis` 1.12 -> `snb_stopa` 27.11), CA 3.12 (`boc_stopa` 2.12 -> `bis` 30.11): ta sama wartość, ale zmienia się data.

**Skutek.** Wartość 10Y cofa się na tablicy o miesiąc (NZ pokazał 4,78, potem znów 5,01: zmiana 1M -0,23 -> +0,07). Gorzej: po cofnięciu `ostatnia["data"] != d`, więc `nowe_od` jest ustawiane na teraz (w `dane.json` NZ i CR mają `nowe_od_utc` 2026-12-04T19:46 przy wartości z października). Rotacja (`day_screen.cpp:480`) daje takim krajom wagę 3x jako "świeżym", czyli tablica częściej pokazuje wartość starą i niby nową.

**Poprawka.** W `_wartosc`: odrzucić kandydata, którego `szereg[-1][0]` jest starszy niż `ostatnia["data"]`, przejść do następnego ogniwa, a gdy żadne nie jest nowsze, zostawić `ostatnia` (bez ustawiania `nowe_od`). Nowe testy: cofnięcie US (FRED starszy), OECD bez ostatniego miesiąca. Koszt: mały. Ryzyko: legalna korekta źródła wstecz (data nie rośnie, wartość się zmienia): warunek `<` zostawia ten przypadek (ta sama data przechodzi).

## A3. PL 10Y: pierwszy fixing zamiast drugiego (ważne)

**Dowód.** `rentownosci.py:16-37` (`bondspot_dzien`) szuka `"BondSpot SA - FIXING"` i bierze kolumnę "Rent fix", nie sprawdza, który to fixing (strona ma przełącznik `FIXING PIERWSZY / FIXING DRUGI`; nagłówek tabeli brzmi `BondSpot SA - FIXING DRUGI SPW, Data: 2026-12-04`). Docstring i `docs/03_dane.md` mówią "drugi fixing". Historia automatu: wartość dnia pojawia się o 09:00-10:40 UTC i jest poprawiana po 16:00 UTC:

| Dzień | Pierwsza wartość (czas UTC) | Wartość końcowa (czas UTC) | Różnica |
|---|---|---|---|
| 30.11 | 6,04 (10:41) | 6,03 (17:31) | -1 pb |
| 1.12 | 6,03 (10:11) | 6,09 (17:02) | +6 pb |
| 2.12 | 6,15 (09:02) | 6,07 (18:01) | -8 pb |
| 3.12 | 6,06 (09:21) | 6,07 (16:02) | +1 pb |
| 4.12 | 6,06 (10:21) | 6,07 (16:46) | +1 pb |

Wartość końcowa 6,07 (4.12) zgadza się z drugim fixingiem (DS0436, `Rent fix` 6,07; sprawdzone na żywo).

**Skutek.** Przez ok. 7 godzin dziennie biała (czyli "świeża") rentowność Polski może się różnić o kilka pb od ostatecznej, bez żadnego oznaczenia. Do tego `opoznienia_publikacji.json` ma `bondspot lag_h = -5,5` (czas pierwszego, wstępnego fixingu), więc `szara_od_utc` PL wychodzi 10:30 UTC rano w poniedziałek, mimo że wartość ostateczną daje dopiero drugi fixing po 16:00.

**Poprawka.** Do decyzji: (a) przyjmować wyłącznie tabelę z napisem `FIXING DRUGI` (w ciągu dnia pokazujemy poprzednią sesję, a lag w pliku opóźnień zmienia się na ok. +1 h od zamknięcia); (b) zostawić wstępny, ale oznaczyć (to nowa funkcja). Zalecam (a). Koszt: mały (jeden warunek w parserze, test na nagraniu strony). Ryzyko: między 10:30 a ok. 16:30 PL pokazuje wartość z poprzedniego dnia (i zrobi się szara od 10:30 poniedziałku do czasu wyliczenia).

Uwaga drobna: benchmark to `DS0436` (zapadalność 15.04.2036, czyli ok. 9,4 roku), bo `DS1036` jeszcze nie istnieje (`benchmark()` wybiera najbliższy 10 lat). Etykieta "10Y" jest więc nieco za niska względem dokładnych 10 lat (DS1035: 6,03, DS0436: 6,07). Zmiana 1M liczona dla tej samej serii (`polska()`), więc skoku przy zmianie benchmarku nie będzie, ale dodaj komentarz.

## A4. Indeksy GPW: wartość tylko po sesji (ważne)

**Dowód.** Pierwsze pojawienie się wartości dla daty w `dane.json`: WIG 1.12 19:01, 2.12 18:01, 3.12 18:01, 4.12 18:46 UTC; WIG20 3.12 18:08, 4.12 18:46 UTC; MWIG40/SWIG80 podobnie (pole `pierwsze_ceny` w `stan.json`: MWIG40 4.12 godz. 19:46 czasu warszawskiego). Zamknięcie GPW to 16:00 UTC, czyli 2-3 h po sesji. Kod w `rynki.py:63-80` próbuje trybu `DAY`, żeby dostać cenę w sesji, ale w danych nie ma ani jednej wartości z sesji.

**Skutek.** `notowania_min.gpw = 20` w `opoznienia_publikacji.json` (i okna +2/+7/+15/+30 po otwarciu GPW w `okna_otwarcia.py`) zakładają cenę 20 min po otwarciu. W rzeczywistości WIG, WIG20, MWIG40 i SWIG80 są szare od 08:25 UTC do ok. 18:00-18:46 UTC każdego dnia (to zgodne z regułą "o sesję w tyle", ale okna odświeżania po otwarciu GPW są zbędne, a komunikat w `01_ekrany.md` o 20 minutach nieprawdziwy). Faza `NOTOWANIA` GPW na ekranie sugeruje żywe kursy, których tablica nie ma.

**Poprawka.** Opisać w docs, że kursy GPW są po sesji; wyrzucić `GPW` z listy okien po otwarciu (oszczędza zapytania); zmierzyć w Diagnostyce, czy tryb DAY wraca z `p` w sesji (jeśli GPW Benchmark go nie udostępnia, nie obchodzić). Koszt: mały. Ryzyko: brak.

## A5. US 10Y: Treasury opóźniony i nieregularny (ważne)

**Dowód.** Pierwsze pojawienie się wartości US (UTC, `data` -> kiedy w pliku): 30.11 -> 22:11 (1,2 h po zamknięciu 21:00), 1.12 -> 2.12 22:18 (25,3 h, źródło `fred_dgs10`), 2.12 -> 3.12 22:41 (25,7 h), 3.12 -> 4.12 01:53 (4,9 h, `ustreasury`). Wartość z 4.12 w momencie audytu (5.12 12:10 UTC, 15 h po zamknięciu) nie jest w publicznym CSV Treasury (ostatni wiersz 12/03/2026), ani w FRED. W `opoznienia_publikacji.json`: `ustreasury 3,5 h` (2 próbki), `fred_dgs10 26,0 h` (3 próbki, zgodne z pomiarem 25,3-26,5 h).

**Skutek.** `szara_od_utc` US wypada 00:35 UTC po sesji, a w 2 z 4 sesji nowa wartość pojawiła się dopiero ok. 25 h później (z zapasu). Przy tym tempie wartość US bywa szara przez prawie dobę, a mniej więcej raz na kilka dni żółta (po 2 sesjach).

**Poprawka.** Pomiar dłuższy (kilkanaście sesji) rozstrzygnie, czy to chwilowa nieregularność Treasury, czy błąd pobrania (ostrzeżenia w raporcie przebiegów 1-3.12). Do raportu automatu dodać zapis powodu, dla którego główne źródło odpadło (obecnie `uwagi` nie trafiają do `dane`). Koszt: mały. Do czasu pomiaru nie zmieniać liczby 3,5 h na podstawie 2 próbek.

## A6. Opóźnienia publikacji: ocena i propozycje

Metoda: dla każdej pary (kraj, źródło, data) wzięty czas pierwszego commitu `dane`, w którym wartość z tą datą jest w `dane.json`, minus zamknięcie sesji kraju (`exchange_calendars`). Odrzucone daty do 27.11 włącznie (pierwszy commit: sztuczne 50-100 h). Granulacja ok. 30 min (odstęp budzeń), a przed 4.12 dodatkowo odstęp pobrania źródeł dziennych 2 h, więc wcześniejsze próbki zawyżają opóźnienie do 2 h.

| Źródło | W pliku (h, próbki) | Pomiar po wykluczeniach (próbki h) | Mediana | Propozycja |
|---|---|---|---|---|
| bcch | 28,5 (4) | 27,5 29,4 29,9 24,8 | 28,5 | zostaje |
| bde | 45,5 (3) | 44,0 45,0 45,9 | 45,0 | 45,0 |
| boc | 19,0 (4) | 17,7 21,0 19,0 18,8 | 18,9 | zostaje |
| bondspot | -5,5 (5) | -5,3 -5,8 -7,0 -6,6 -5,6 (to wstępny fixing, A3) | -5,8 | po A3: +1,0 (drugi fixing po 16:00, wartości 0,0 do 2,0 h) |
| bundesbank | -3,5 (5) | -3,5 -3,8 -3,3 -5,0 -4,0 | -3,8 | zostaje (próbki sprzed i po oknach 10Y zgodne) |
| mof | 21,5 (4) | 19,7 21,0 21,9 22,9 | 21,5 | zostaje |
| nbb | 1,5 (6) | 15,7 2,5 -1,0 -0,5 -1,9 | -0,5 | 0,0 (poniedziałkowa 15,7 to wyjątek) |
| norges | 18,0 (4) | 16,9 17,7 18,0 19,0 | 17,9 | zostaje |
| rba_f2 | 50,0 (1) | 49,9 | 49,9 | zostaje, jedna próbka |
| riksbank (SE, DK, FI, FR, GB, NL) | 19,0 do 20,0 (5-6) | 18,7 20,0 21,0 15,9 16,6 (po oknach 3-4.12: 15,9 i 16,6) | 18,7 | bez zmiany do dłuższego pomiaru: ostatnie 2 próbki (3-4.12) są o ok. 3-5 h krótsze niż 3 starsze, przyczyna do ustalenia (możliwe okna odświeżania 10Y) |
| sedlabanki | 22,0 (4) | 19,7 21,0 22,0 22,9 | 21,5 | zostaje |
| ustreasury | 3,5 (2) | 1,2 4,9 | 3,1 | nie ruszać (A5) |
| fred_dgs10 | 26,0 (3) | 26,5 25,3 25,7 | 25,7 | zostaje |

Wniosek: liczby w pliku są zgodne z pomiarem, z wyjątkiem dwóch (bondspot po A3 i nbb), a pomiar jest za krótki (4-6 próbek, jedna sesja tygodniowo ma wyjątek: poniedziałek po weekendzie i po święcie USA). Reguła "mediana zaokrąglona w górę do 0,5 h" przy tak małych próbkach nie jest najgorsza, bo jest bliska górnej połowy rozkładu (grey później niż rzeczywista publikacja jest bezpieczniejsze niż wcześniej).

Dla kontrolowania na bieżąco: `stan.json` powinien zachowywać pierwszą datę widzenia każdej wartości (`nowe_od`) w historii dłuższej niż jeden wpis, żeby pomiar nie wymagał rekonstrukcji z 325 commitów. Koszt: mały.

## Kalendarze, strefy czasowe, święta (sprawdzone, bez usterek)

`exchange_calendars` dla 24.12.2026 do 4.01.2027 (sesje UTC): XWAR 24.12 i 31.12 zamknięte; XETR 24.12 i 31.12 zamknięte, 30.12 zamknięcie 13:00 UTC; XNYS 24.12 zamknięcie 18:00 UTC (13:00 ET), 25.12 zamknięte, Black Friday 27.11 zamknięcie 18:00 UTC; XLON 24.12 i 31.12 do 12:30, 28.12 zamknięte (zastępstwo Boxing Day); XTKS 31.12 i 1-3.01 zamknięte, przerwa południowa 02:30-03:30; XKRX 25.12 i 31.12 zamknięte, 4.01 otwarcie 01:00 UTC; XTSE 28.12 zamknięte. Czas letni: sesje liczy biblioteka z `tzinfo`, fixingi NBP i EBC przez `ZoneInfo` (`swiezosc.py:34-37`), kontrakty przez `America/New_York` (`okna_otwarcia.py`). Opóźnienia publikacji są mierzone od zamknięcia sesji, więc przesuwają się razem z nim; rozjazd czasu letniego USA i Europy (ok. 3 tygodnie w marcu i 1 w listopadzie) nie dotyczy źródeł, które publikują w czasie tego samego kraju co giełda. Jedyny przypadek poza regułą: ropa i kontrakty mają giełdę odniesienia XLON/XNYS, a handlują prawie całą dobę.

Drobne (A7a): fixing NBP i EBC jest liczony według kalendarza XWAR i XETR. NBP publikuje tabelę A także 31.12, EBC 24.12 i 31.12 (dni TARGET), a XWAR i XETR w te dni zamknięte. Skutek: w te dni `szara_od_utc` kursu liczy się od następnego dnia sesji, a okno odświeżania po fixingu nie startuje; nowa wartość i tak pojawia się najpóźniej po zwykłym odświeżeniu (30 min) i zastępuje starą, więc nie ma błędnego koloru. Poprawka (jeśli chcemy): osobny kalendarz fixingów (dni robocze NBP, dni TARGET). Koszt: mały, wartość niska.

## Reguła świeżości: przypadki brzegowe

Sprawdzone na kodzie (`swiezosc.py`, `day_screen.cpp:296-310,420-440`) i na wyliczeniach lokalnych (np. PL `bondspot` data 4.12 przy "teraz" 5.12 12:00 UTC -> szara 7.12 10:35, żółta 8.12 10:35; US data 3.12 -> szara 5.12 00:35, żółta 8.12 00:35):

- Weekend i święto: terminy przeskakują na następny dzień sesji giełdy kraju (`termin_publikacji`, `POLE_RANO_H = 12`); dla źródeł publikujących w sesji (bondspot, bundesbank, nbb: opóźnienie ujemne lub małe) termin jest zamknięciem plus lag, bez przeskoku, co jest poprawne.
- Kilka dni bez danych: `szara_od_utc` i `zolta_od_utc` są chwilami bezwzględnymi, więc po przerwie tablica sama przechodzi na szary i żółty bez nowego pliku.
- Przestawienie zegara: zamknięcia sesji pochodzą z biblioteki w UTC, więc terminy dla sesji po przestawieniu przesuwają się o godzinę razem z giełdą.
- Okno kalendarza: `dni_sesji` bierze +-40 dni od "teraz", a `rentownosc` zwraca `None` (tablica używa dawnej reguły 2 dni roboczych), gdy data wartości jest bliżej niż 2 sesje do końca okna (np. wartość starsza niż 40 dni). Dla krajów miesięcznych (nie dotyczy) i dla zapasu bardzo starego pliku to właściwy zapas.
- Poprawka wsteczna źródła (A3): wartość się zmienia przy tej samej dacie; reguła nie ma pojęcia "wstępna", więc tablica pokazuje ją jako świeżą (A3).
- Wartość z daty późniejszej niż rzeczywisty stan (FRED zapas 1.12): `szara_od_utc` liczone dla nowej (starszej) daty może być w przeszłości, więc wartość od razu szara; zgodne z oczekiwaniem, ale razem z A2 pokazuje starą liczbę.
- Pasek bez giełdy (BTC, ETH): reguła godziny w rdzeniu (`kCryptoFreshMs = 60 min` względem `generatedMs`). Na tablicy z plikiem starszym niż godzina (np. po 30 min WiFi OFF + błąd) BTC i ETH są szare nawet przy ważnej wartości, co jest zamierzone.

## Pozostałe ustalenia

**A7b (drobne). GB 10Y z Riksbanku jest o 2-3 pb wyższe niż z Banku Anglii.** BoE `IUDMNPY` (par yield nominalny 10Y): 27.11 5,156, 30.11 5,149, 1.12 5,235, 2.12 5,225; nasza (Riksbank/Refinitiv): 5,178, 5,179, 5,258, 5,245, czyli +2,2 do +3,0 pb (inna metoda wyceny). 25.11 identyczne (5,0986 i 5,099). BoE publikuje z 2-dniowym opóźnieniem (3.12 jeszcze pusta), więc jako zapas jest stary. Wniosek: poprawnie dla tablicy, ale nie mieszać źródeł przy zmianie 1M (bieżąco jest to jedno źródło dla serii).

**A7c (drobne). Historia `pasek_*` dla kontraktów jest zanieczyszczona.** `stan.json`: `pasek_ZLOTO` 3.12 = 3707,8, a rzeczywiste zamknięcie Yahoo 3770,9; dla złota, srebra i ropy są wpisy z niedzieli 29.11 (sesja wieczorna po 18:00 ET dostaje datę kalendarzową tego dnia). Wartość zapisana to ostatnia cena z 23:59 ET (początek następnej doby handlu), nie rozliczenie. Nie wpływa na wyświetlane dane (używają świeżej odpowiedzi Yahoo), ale historia `stan.json` i `historia/2026.csv` dla pasków kontraktów nie nadaje się do niczego (np. do przyszłego własnego ATH).

**A7d (drobne). ATH.** Reguła w `skladanie.py:141-160` (maksimum zamknięć z pełnej historii źródła, podnoszone wartościami bieżącymi) jest poprawna dla indeksów. Sprawdzone: SPX 7818,93 z 6.10 (FRED SP500: 7818,93); NASDAQ-100 31224,69 z 6.10 (docs/03_dane.md podaje FRED 31224,47, różnica 0,22 pkt: Yahoo vs FRED, nie sprawdzałem ponownie), DAX 26771,88 z 12.11 (dpa-AFX podaje zamknięcie 26771,88 jako szczyt). Uwagi: (1) ATH ropy `146,08` z 3.07.2008 pochodzi z kontraktu `BZ=F`, a spot EIA z tego dnia to 143,95; różnica to zmieniający się kontrakt, nie błąd, ale ATH kontraktów jest sklejany jak w A1; (2) ATH krypto z FRED `CBBTCUSD` i `CBETHUSD` to dzienne zamknięcia Coinbase, data ATH może być o dobę wcześniejsza od innych serwisów (nie sprawdzone); (3) próg odrzucenia dziennego skoku indeksu 15% (`skladanie.py`, `instrument.indeks`): w 2026 KOSPI miał dni -12% (5.03) i ponad -10% (28.07), więc 15% jest blisko; przy prawdziwym krachu tablica pokaże "BRAK" zamiast liczby. Pomysł: wymagać zgody drugiego źródła zamiast odrzucać.

**A7e (drobne). BTC D, W i M mają różne definicje.** D to zmiana 24 h z CoinGecko, a W i M z punktów dziennych 00:00 UTC względem bieżącej ceny, więc przy zmienności 10-15% dziennie (4.12: -15%) D, W i M nie dają się spiąć. Nie błąd, ale warto napisać w docs.

**A7f (drobne). Dominacje w heat mapach (`mock/heatmapy.json`).** Plik jest jednorazowym zrzutem, nie ma jeszcze automatu. `BTC 53%`: zgodne z CoinGecko `global` (53,1% na 5.12, w tym stablecoiny w mianowniku), ale kafelki planszy KRYPTO nie mają stablecoinów (14 monet), więc BTC zajmuje na obrazku więcej niż 53% pola. `WIG20 76%`: liczone względem 80 największych spółek, a nie całego WIG; dla pełnego WIG udział będzie mniejszy (GPW Benchmark publikuje udział WIG20 w kapitalizacji WIG, to rzetelniejsze źródło). `M7 32%`: względem kapitalizacji pełnych 500 spółek z Nasdaq screener (nie wag indeksu); rząd wielkości zgodny z publicznymi szacunkami, ale metody nie sprawdziłem na liczbach (brak kapitalizacji w repo). Kursy w planszach to Yahoo, więc te same ograniczenia nieoficjalnego źródła. Poprawka: przed uruchomieniem produkcji nazwać metodę na planszy ("M7 32% KAP.") albo brać udział z oficjalnego źródła. Koszt: mały do średniego.

## Tabela porównania z referencją

Referencje: FRED API (St. Louis Fed), API NBP, SDMX EBC, API BIS, CSV Treasury, BoE IADB, OECD SDMX, ceny z Yahoo v8 chart jawnych kontraktów, BondSpot (strona fixingu), wiadomości agencyjne. Tam, gdzie referencja to to samo źródło co automat, jest to test poprawnego odczytu, nie niezależny dowód (kolumna "Rodzaj").

| Pozycja | Nasza wartość i data | Referencja i data | Różnica | Rodzaj | Wniosek |
|---|---|---|---|---|---|
| 10Y US | 5,08 (3.12); historia 4,94 4,93 5,06 5,07 5,08 | FRED DGS10: 5,08 (3.12), 5,07, 5,06, 4,93, 4,94 | 0 | FRED (ta sama seria H.15) | zgodne; 4.12 brak u obu |
| 10Y US M | +0,13 | 5,08 minus 4,95 (3.11) = +0,13 | 0 | FRED | zgodne |
| 10Y PL | 6,07 (4.12, DS0436) | BondSpot drugi fixing 4.12: 6,07 | 0 | to samo źródło, odczyt na żywo | zgodne po 16:46 UTC; rano wstępne (A3) |
| 10Y GB | 5,177 (4.12) | BoE par yield 2.12: 5,2248 (nasza 2.12: 5,245) | +2,0 pb (2.12) | BoE | zgodne z inną metodą (A7b) |
| 10Y IT, FR, GR, PT, IE, AT, SK, SI (31.10) | 4,68 4,89 4,41 3,917 3,5525 3,69 4,31 3,99 | EBC IRS M 2026-10: 4,68 4,89 4,41 3,917 3,5525 3,6898 4,310 3,99 | 0 | to samo źródło, odczyt | zgodne; daty miesiąca 31.10 pokazane w grudniu jako żółte |
| 10Y NZ, CR, MX, KR, CH | 5,01 6,226 9,25 4,21 0,51 (31.10) | OECD 5.12: NZ 4,78, CR 6,194, MX 9,28, KR 3,902 (listopad), CH 0,51 (paź.) | nowsze miesiące istnieją | OECD | po 24 h odświeży się, ale cofnięcie 4.12 (A2) |
| 10Y spready FR BE ES NL FI do DE (grudzień) vs EBC (październik) | FR +122, BE +100, ES +56, NL +3, FI +31 pb | paź.: FR +147, BE +96, ES +65, NL +12, FI +41 pb | rząd zgodny | EBC IRS | wiarygodne |
| Stopa EBC (strefa euro) | 2,5 (5.12) | EBC FM DFR 4.12: 2,5 | 0 | to samo źródło | zgodne |
| Stopy PL, GB, CZ, HU, CA, MX, CL, CO, AU, NZ, KR, IL, TR, IS, JP, CH, SE, NO, DK | patrz `dane.json` | BIS WS_CBPOL (5.12) | 0 po zaokrągleniu | BIS (zapas automatu) | zgodne; US: BIS 3,875 (środek przedziału) vs 4,0 (górna granica przedziału Fed, decyzja D6): świadomie |
| GB stopa | 4,0 (3.12) | BoE IUDBEDR 2.12: 4 | 0 | BoE | zgodne |
| SPX | 7297,07 (4.12) D -1,47 W -0,01 M -5,09 | FRED SP500: 7405,98 (3.12), 7297,49 (27.11), 7688,62 (4.11) | D, W, M zgodne do 0,01 pp | FRED | zgodne; ATH 7818,93 (6.10) zgodne |
| NASDAQ | 26895,387 D -2,59 W +0,63 | FRED NASDAQ100: 26895,39 (4.12), 27610,99, 26726,39 | 0 | FRED | zgodne; ATH 31224,69 vs FRED 31224,47 |
| NIKKEI | 59944,73 D -2,70 W +2,10 M -3,61 | FRED NIKKEI225: 59944,73, 61609,90, 58711,11, 62188,63 | 0 | FRED | zgodne |
| EURUSD | 1,0801 D -0,24 W -1,42 | EBC ref. 4.12: 1,0801; 3.12 1,0827; 27.11 1,0957 | 0 | to samo źródło | zgodne |
| EURPLN, USDPLN, GBPPLN | 4,449 4,1175 5,3218 (4.12) | NBP tabela A: 4,449 4,1175 5,3218; D +0,16 +0,42 +0,04 zgodne | 0 | to samo źródło | zgodne; USDPLN i EURPLN spójne z EURUSD 1,0801 (4,449 / 4,1175 = 1,0805) |
| KOSPI | 5241,55 (4.12) W +6,63 | agencyjny zamknięcie 27.11: 4915,68 | W policzone: +6,63 | wiadomości | W zgodne; wartość z 4.12 bez niezależnego źródła |
| WIG20 | 4184,22 (4.12) | zegar na stronie `strefainwestorow.pl/GPW komunikat`: 4184,22 | 0 | pośrednie | zgodne (widżet, nie raport) |
| DAX ATH | 26771,88 (12.11) | dpa-AFX zamknięcie ze szczytem 26771,88 | 0 | wiadomości | zgodne |
| ZLOTO, SREBRO, ROPA W i M | patrz A1 | jawne kontrakty Yahoo | do 4,9 pp | Yahoo v8 | BŁĄD (A1) |
| ROPA wartość | 91,63 (BZ=F, luty) | EIA spot (FRED) 1.12: 98,28 vs nasz 94,79 | -3,5 USD | FRED | różnica to backwardacja; wartość to cena kontraktu, nie spot |
| DAX, STOXX600, MDAX, WIG, MWIG40, SWIG80, BTC, ETH | patrz `dane.json` | brak niezależnego źródła w audycie (strony odmawiają automatom lub brak publicznego API bez klucza) | | | do porównania, gdy właściciel poda dostęp lub w dzień sesji ze stroną GPW |
| BTC wartość i 1D | 44091 (5.12), -13,81% | brak niezależnego odczytu | | | CoinGecko `global`: dominacja BTC 53,1% (spójne z heat) |

## Co sprawdzić na sprzęcie lub na stronie

- Po poprawce A1: ZLOTO W/M +3,13 / -7,88, SREBRO +5,54 / -12,87, ROPA +0,87 / -0,59 (stan z 4.12; zmienią się z cenami, to liczby kontrolne).
- Po A3: między 10:30 i 16:30 UTC PL ma zostać szara albo mieć wartość z poprzedniego dnia; po 16:30 nowa 6,0x biała.
- A4: Diagnostyka pilota ma pokazać "kursy GPW z ..."; sprawdzić, o której godzinie WIG zmienia wartość (oczekiwane ok. 18:00-19:00 UTC).
- A5: w raporcie automatu notować powód odrzucenia głównego źródła 10Y; tablica pokazuje US szarą od 00:35 UTC do czasu nowej daty.

## Zmiany w repo z tego audytu

Tylko ten plik. Żadna poprawka kodu nie została wprowadzona, bo wszystkie zmieniają liczby na tablicy albo zachowanie automatu i wymagają decyzji właściciela.
