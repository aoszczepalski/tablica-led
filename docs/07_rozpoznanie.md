# 07. Etap 0: rozpoznanie (stan z 29.11.2026)

Wszystko poniżej sprawdzone na żywo z komputera właściciela w niedzielę 29.11.2026. Żadne źródło nie było jeszcze sprawdzone z serwerów GitHub Actions, a część stron może je traktować inaczej.

## Najważniejsze

1. **Stooq nie nadaje się do automatu.** Sprawdzone pobrania CSV (`.com` i `.pl`) i zwykła strona notowania zwracają kontrolę przeglądarki w JavaScript (zabezpieczenie antybotowe). Nie obchodzimy jej. Odpada główne źródło dla 10Y i całego paska.
2. **Dzienne 10Y z oficjalnych źródeł mamy dla 7 krajów** (PL, US, DE, JP, CA, SE, NO). Dla większości pozostałych są dane miesięczne.
3. **DAX, STOXX600, złoto i srebro** mają znalezione tylko źródło nieoficjalne (Yahoo Finance).
4. **Makiety działają i zgadzają się z kodem** w `zrodla_js/`. Wygenerowane PNG dla dnia 15:42, dnia 08:45 z awarią i Układu są identyczne z tymi w `design/finalna/podglad/`.
5. W makietach znalazłem dwa błędy widoczne na ekranie (mapa wokół równonocy, brak nawiasów w F5).

Podglądy: [arkusz ekranów](etap0/arkusz.png), [błąd mapy w marcu](etap0/mapa_marzec_blad.png).

## Rozbieżności w makietach i narzędziach

| # | Co | Szczegóły | Propozycja |
|---|---|---|---|
| M1 | **Noc na mapie znika wokół równonocy** | Makieta i `render_png.py` kodują kolumnę jako: noc u góry, zmierzch, dzień, zmierzch, noc u dołu. Gdy noc jest w środku kolumny (mniej więcej 7.03-6.04 i 6.09-6.10), rysuje się jako dzień. Dla 15.03 i 15.09 do ok. 3580 z 8192 diod źle. Pozostałe 10 miesięcy (15. dzień, pełne godziny): 0 błędów | Rdzeń liczy każdą diodę osobno, zgodnie z `01_ekrany.md`. Wzorce golden mapy składać też per dioda |
| M2 | **F5 nie ma nawiasów** | Komunikat `BRAK: 10Y PL (STOOQ)` wyświetla się jako `BRAK: 10Y PL  STOOQ ,` | Dodać glify `(` i `)` do F5 (świadoma zmiana wzorca). Do decyzji |
| M3 | **Wzorce golden zależą od strefy komputera** | Przy tym samym czasie UTC strefa `UTC` i `Europe/Warsaw` dają inne obrazy (F1, F3). W CI domyślna jest UTC | Generator wzorców zawsze z `TZ=Europe/Warsaw` |
| M4 | Czas letni w makietach przybliżony | Liczony z numeru miesiąca. Dla 15. dnia miesiąca wynik jest poprawny, w dni przejść nie | Rdzeń: pełne reguły. Momenty testowe zostawić na 15. dniu |
| M5 | Noc po północy (F3, F4) | Makieta bierze bieżącą datę jako wieczór, więc po 00:00 liczyłaby następną noc | Rdzeń: do rana obowiązuje data wieczoru |
| M6 | Godziny sesji w F1 | Wpisane na sztywno. Różnice względem `exchange_calendars` (czas lokalny, 1.12): CL do 17:00 (makieta 16:00), IE do 16:28 (16:30), LU do 17:40 (17:30), SI do 15:15 (14:00), GR od 10:00 (10:15), IL 09:59-17:15 (10:00-17:25) | Brać z `dane.json`. W mocku zostają godziny z makiety |
| M7 | Opis okna `CIEMNE NIEBO` | Napis `CHMURY` pojawia się dopiero od 70% chmur, a okno blokują już chmury od 30%. Przy cirrusach 40% i Księżycu 65% widać tylko `KSIEZYC` | Zostawić jak w makiecie, wrócić po kilku nocach |
| M8 | Dokładność wschodów | Księżyc szukany co 6 min, Słońce co 2 min | W v1 jak w makiecie (zgodność golden), potem ewentualnie interpolacja |
| M9 | Voyager, model awaryjny | 29.11 21:00 UTC makieta: 25 925 046 617 km, Horizons: 25 923 436 584 km (różnica ok. 1,6 mln km, 0,006%) | Bez zmian, to tylko zapas |

Stan po Etapie 3: M1, M4 i M5 załatwione w rdzeniu, ekran dzienny bierze sesje z danych (M6 po stronie tablicy). M7, M8 i M9 bez zmian. D4 (oznaczenie danych miesięcznych) nadal otwarte.

## Źródła danych

### Działają

| Co | Źródło | Wynik próby |
|---|---|---|
| Stopy | BIS `WS_CBPOL` (`stats.bis.org/api/v2/...`, CSV) | Działa. Braki: CR. Opóźnienie: PL, US, XM do 24.11, KR do 2.11, IL do 31.10 |
| Stopa PL (zapas) | `static.nbp.pl/dane/stopy/stopy_procentowe.xml` | 3,75 od 5.03.2026 |
| Stopa EBC (zapas) | ECB `FM/D.U2.EUR.4F.KR.DFR.LEV` | 2,50 |
| Stopa US | FRED `DFEDTARU` | 4,00 (górna granica) |
| Pogoda | Open-Meteo | Komplet pól, 72 h, bez braków. **Domyślnie wiatr w km/h**, trzeba `wind_speed_unit=ms` |
| Aerozole | Open-Meteo Air Quality | Działa |
| Voyager 1 | JPL Horizons | 25 923 436 584 km, 20,71 km/s (29.11 21:00 UTC) |
| ISS | CelesTrak TLE | Działa, epoka z 28.11. Pobierać raz na dobę |
| Kursy walut | NBP tabela A, EBC XML, Frankfurter | Działa, jeden kurs dziennie |

**Uwaga do stopy US:** BIS podaje środek przedziału Fed (3,875), a FRED górną granicę (4,00). Propozycja: pokazywać górną granicę.

### Rentowności 10Y: dzienne, oficjalne

| Kraj | Źródło | Ostatnia wartość |
|---|---|---|
| PL | BondSpot, drugi fixing SPW (`bondspot.pl/fixing_obligacji?date=RRRRMMDD&month=M&year=RRRR`). Strona HTML, historia działa (sprawdzone 3.01.2025). Bierzemy serię stałokuponową z wykupem najbliżej 10 lat | DS0436 6,05 (27.11) |
| US | US Treasury CSV; zapas FRED `DGS10` (dzień-dwa opóźnienia) | 4,94 (27.11) |
| DE | Bundesbank `BBSIS` (krzywa zerokuponowa 10 lat) | 3,36 (27.11) |
| JP | Ministerstwo Finansów, `jgbcme.csv` (bieżący miesiąc) + `historical/jgbcme_all.csv` | 2,704 (26.11) |
| CA | Bank of Canada Valet `BD.CDN.10YR.DQ.YLD` | 3,64 (26.11) |
| SE | Riksbank `SEGVB10YC` | 3,002 (27.11) |
| NO | Norges Bank `GOVT_GENERIC_RATES` | 4,165 (26.11) |

Kontrola PL: fixing z 30.10 daje 6,31, a miesięczna wartość OECD za październik 6,32.

Niesprawdzone albo niedostępne: GB (Bank of England: z tego komputera nie rozwiązuje się adres, sprawdzić z GitHub Actions), CH (kostka SNB `rendoblid` kończy się na 31.07.2025), AU i NZ (banki centralne odpowiadają 403), MX (Banxico bez tokenu odmawia), CZ, CL, KR, TR (prawdopodobnie API z darmowym kluczem, nie testowane), HU, IL, IS (strony odpowiadają, konkretna seria jeszcze nieznaleziona).

### Rentowności 10Y: miesięczne (ostatnia: październik 2026)

- FRED `IRLTLT01{KOD}M156N`: działa dla większości krajów. **404: EE, LV, LT, CO, CR, TR. IS stoi na 2022.**
- ECB `IRS` (dane konwergencji): wszystkie kraje UE z listy, w tym LV 4,28, LT 2,88 (bez zmian od lipca) i **EE 4,27**. Założenie "Estonia nie ma benchmarku" jest nieaktualne.
- OECD SDMX: CO 13,25, CR 6,23.
- **TR i IS: brak darmowego źródła bez klucza** w sprawdzonych miejscach.

Jest też nieoficjalny kanał notowań CNBC z dziennymi wartościami dla 26 z 38 krajów (bez m.in. PL, NO, DK, CZ). Nie polecam: brak umowy i gwarancji, a LT (4,25) mocno odbiega od ECB (2,88).

### Pasek notowań i ATH

| Nazwa | Źródło | Ostatnie / ATH | Uwagi |
|---|---|---|---|
| SPX | FRED `SP500` (10 lat historii), Yahoo `^GSPC` | 7297 / 7819 (6.10.2026) | FRED miał ostatnią wartość z 25.11 |
| NASDAQ | FRED `NASDAQ100` (od 1986) | 26726 | |
| NIKKEI | FRED `NIKKEI225` (od 1949) | 58711 | |
| WIG | GPW Benchmark `chart-json.php`, ISIN `PL9999999995` (od 1991) | 154630 / 161968 (16.11.2026) | oficjalna strona, nieudokumentowany adres |
| BTC | CoinGecko (bieżąca), historia: FRED `CBBTCUSD` lub Coinbase | 59857 | CoinGecko za darmo daje tylko 365 dni historii |
| EURUSD, EURPLN, USDPLN | NBP, EBC | EURPLN 4,4678 | bez ATH |
| ROPA | FRED `DCOILBRENTEU` (zapas Yahoo `BZ=F`) | FRED do 24.11 | |
| DAX | **tylko Yahoo** `^GDAXI` | 25441 | |
| STOXX600 | **tylko Yahoo** `^STOXX` (od 2004) | 644 / 664 (13.11.2026) | plik historyczny stoxx.com kończy się w 2016 |
| ZLOTO | **Yahoo** `GC=F` | 3669 / 5318 (29.01.2026) | kontrakt terminowy, nie spot. NBP: złoto w PLN/g od 2013 |
| SREBRO | **Yahoo** `SI=F` | 43,70 / 115,08 (26.01.2026) | kontrakt terminowy |

Sprawdzone oficjalne źródła dają zamknięcia dzienne. Bieżące notowania ma wśród sprawdzonych Yahoo, a dla BTC także CoinGecko i Binance. Yahoo może w każdej chwili przestać działać lub zablokować automat. LBMA odpowiada 403.

## Kalendarze giełd (`exchange_calendars` 4.13.3)

- Jest 37 z 38 giełd. **Brakuje tylko Kostaryki.** Bratysława (`XBRA`) i Lublana (`XLJU`) są, wbrew `03_dane.md`.
- Ateny to `ASEX`, nie `XATH`.
- **Przypiąć `pandas<3`.** Z pandas 3.1.1 kalendarz grecki się wywala, z 2.3.3 działa.
- `XTAE` (Izrael) trzeba tworzyć z `start="2026-01-05"` albo później (zmiana tygodnia handlu na pon-pt), wcześniejsza data daje błąd.
- Tokio ma przerwę 11:30-12:30 czasu lokalnego, jak w specyfikacji.
- Dni wolne GPW 2026-2027 w bibliotece (w jej zakresie) zgadzają się z listą na gpw.pl. Zakres sięga ok. rok naprzód, więc bibliotekę trzeba aktualizować.
- Biblioteka nie zna faz GPW. Automat dokłada je sam do dni sesyjnych.

## Fazy sesji GPW

| Faza | Godziny (Warszawa) | Potwierdzenie |
|---|---|---|
| PRZED OTW. | 08:30-09:00 | kod strony gpw.pl "Szczegóły sesji" |
| NOTOWANIA | 09:00-16:50 | jw. |
| PRZED ZAMK. | 16:50-17:00 | jw. |
| DOGRYWKA | 17:00-17:05 | źródła wtórne |

Zgodne z makietą. Od 5.10.2026 działa system WATS; według serwisów branżowych godziny się nie zmieniły ([bossa.pl](https://bossa.pl/o-nas/aktualnosci/2026/5-pazdziernika-gpw-uruchomi-nowy-system-transakcyjny), [SII](https://www.sii.org.pl/19401/analizy/newsroom/start-gpw-wats-nowy-system-transakcyjny-gieldy-ruszyl-zgodnie-z-planem.html)). Dogrywkę podaje też [maklerskie.net](https://maklerskie.net/fazy-sesji-gieldowej/). Dynamiczny harmonogram na gpw.pl był w niedzielę pusty.

## Decyzje dla właściciela

| # | Pytanie | Rekomendacja | Potrzebne przed |
|---|---|---|---|
| D1 | Nazwa konta GitHub | Podana, repo `aoszczepalski/tablica-led` | załatwione |
| D2 | DAX, STOXX600, złoto, srebro z Yahoo? | Przyjęte, wdrożone w Etapie 4 | załatwione |
| D3 | 10Y: tylko oficjalne (7 dziennych, reszta miesięczne), czy dołożyć nieoficjalne? | Przyjęte, wdrożone w Etapie 4 | załatwione |
| D4 | Jak oznaczyć na ekranie dane miesięczne? | Żółta wartość z datą, `MIES.` dla krajów bez benchmarku (29.11.2026) | załatwione |
| D5 | TR i IS: założyć darmowy klucz TCMB, czy `B/D`? Islandia: `B/D` albo ręczny plik | Przyjęte: `B/D`; od 29.11.2026 IS ma oficjalne dzienne 10Y z Sedlabanki | załatwione |
| D6 | Stopa US: górna granica 4,00 czy środek 3,875? | Przyjęta górna granica | załatwione |
| D7 | Nawiasy w F5 (M2) | Dodane w Etapie 1 (rekomendacja przyjęta przy starcie etapu; cofnięcie: `tools/podglad/odstepstwa.js`) | załatwione |

## Narzędzia na tym komputerze

Są: Node 24.16, Python 3.12, Pillow, git. Brakuje: kompilatora C++, CMake, Emscripten, PlatformIO, GitHub CLI. `git config user.name` nie jest ustawione. Do Etapu 1 potrzebny kompilator C++, do Etapu 2 Emscripten (może działać tylko w GitHub Actions), do Etapu 5 PlatformIO.
