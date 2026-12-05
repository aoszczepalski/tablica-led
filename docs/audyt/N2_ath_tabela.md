# N2: tabela obecnego ATH 20 pozycji paska (5.12.2026)

Cel: sprawdzić, czy szczyty (`ath`, `ath_data`) wyliczone przez automat zgadzają się z niezależnym publicznym źródłem, zanim wejdzie odrzucanie świec odstających (N2, B1). Nic nie zmieniono w danych.

**Skąd liczby.** Kolumna "nasz automat": opublikowany `dane.json` ze strony projektu, wygenerowany 2026-12-05T12:31:40Z (pole `ath`, `ath_data`). Kolumna "referencja": FRED (przez konektor, nie przez Yahoo) albo publiczne artykuły i strony z wyszukiwarki. Yahoo odpowiada 429 na zapytania z tego komputera: nie obchodzone, nie pytane. Stooq nie używany.

**Ograniczenie, które trzeba znać.** Dla pozycji z FRED sprawdziłem wartość i datę w dniu szczytu oraz kilka sesji wokół niego, nie pobierałem całej historii. Czyli: potwierdzone jest, że to zamknięcie naprawdę istnieje i że sąsiednie sesje są niższe. Że nie ma wyższego zamknięcia gdzie indziej w historii, wynika z zakresu danych: SP500 w FRED ma tylko 10 lat (od 2016-12-05), a szczyt jest bliski dzisiejszej ceny, więc starszych wyższych wartości nie ma; NASDAQ100, Nikkei 225, bitcoin i ether mają w FRED pełniejszą historię, a ich dawne szczyty są wyraźnie niższe (ETH: 8.11.2021 4805,95 przy 4831,24 z 21.08.2025). Dla pozycji spoza FRED referencją są artykuły prasowe, często tylko z wartością w trakcie sesji, więc "zgodne" znaczy zgodne z tym, co udało się znaleźć.

| # | Pozycja | ATH wg automatu (data) | Referencja niezależna (data) | Różnica | Wniosek |
|---|---|---|---|---|---|
| 1 | SPX | 7818,93 (2026-10-06) | FRED SP500: 7818,93 (2026-10-06); 5.10 7773,95, 7.10 7801,77 | 0 | zgodne |
| 2 | NASDAQ (NDX) | 31224,69 (2026-10-06) | FRED NASDAQ100: 31224,69 (2026-10-06) | 0 | zgodne (dawniej audyt podawał 31224,47, FRED pokazuje dziś 31224,69) |
| 3 | STOXX600 | 664,14 (2026-11-13) | Reuters (12.11.2026): rekord, kurs ok. 665,38 rano 13.11 tuż po rekordowym zamknięciu 12.11; zamknięcia nie znalazłem | niepewna, możliwa różnica dnia (12 albo 13.11) | NIEPOTWIERDZONE: sprawdzić zamknięcie 12 i 13.11 w pliku dziennym |
| 4 | NIKKEI | 72366,34 (2026-06-25) | FRED NIKKEI225: 72366,34 (2026-06-25); 22.06 72353,96, 26.06 69360,88 | 0 | zgodne |
| 5 | KOSPI | 9114,55 (2026-06-22) | Herald Business, Korea Times, sedaily: rekordowe zamknięcie 9114,55 (22.06.2026); 18.06 9063,84 | 0 | zgodne |
| 6 | WIG | 161968,32 (2026-11-16) | XYZ/PAP: zamknięcie 16.11.2026 161796,39 (po południu, 17:00) | +171,93 pkt (0,11%) | CZĘŚCIOWO: dzień ten sam, wartość o 0,1% wyższa niż w prasie; prawdopodobnie inna chwila odczytu (GPW Benchmark po sesji), do sprawdzenia w danych GPW |
| 7 | WIG20 | 4302,04 (2026-11-16) | XYZ/PAP: zamknięcie 16.11.2026 4302,04 | 0 | zgodne |
| 8 | MWIG40 | 10951,85 (2026-11-12) | XYZ/PAP: zamknięcie 16.11.2026 10923,18; poprzedni szczyt z października 10827 | nie do porównania (inny dzień) | NIEPOTWIERDZONE: nie znalazłem zamknięcia 12.11; wartość wyższa niż 16.11 jest możliwa |
| 9 | SWIG80 | 32380,61 (2026-06-01) | prasa: szczyt wszech czasów 32635,25 (2026-06-02); 16.11 29352,36 | -254,64 pkt (0,8%) i dzień wcześniej | ROZBIEŻNE: o jeden dzień i 0,8%; możliwe, że 2.06 w naszej historii brakuje albo ma inną wartość. Do sprawdzenia w danych GPW |
| 10 | DAX | 26771,88 (2026-11-12) | audyt A (dpa-AFX): zamknięcie 26771,88 jako szczyt (nie sprawdzałem ponownie) | 0 | zgodne według audytu |
| 11 | MDAX | 36275,62 (2021-09-02) | dpa-AFX, rocznik 2021: rekord 36428,86 (późne lato 2021, bez daty, prawdopodobnie w trakcie sesji); Börsen-Zeitung: zamknięcie 36011 (sierpień 2021) | ours niższe niż najwyższy odczyt w trakcie sesji, wyższe niż zamknięcie z sierpnia | NIEPOTWIERDZONE: zgodne z kolejnością (zamknięcie poniżej rekordu w trakcie sesji), ale bez zamknięcia z 2.09.2021. Uwaga: we wrześniu 2021 reforma MDAX (50 spółek) |
| 12 | BTC | 124720,09 (2025-10-05) | FRED CBBTCUSD: 124720,09 (2025-10-05); 4.10 123520,79, 6.10 121393,95 | 0 | zgodne (automat bierze ATH z tego samego FRED, więc to test odczytu) |
| 13 | ETH | 4831,24 (2025-08-21) | FRED CBETHUSD: 4831,24 (2025-08-21); 8.11.2021 4805,95 | 0 | zgodne (jw.) |
| 14 | EURUSD | brak ATH (waluta, z założenia) | | | n/d |
| 15 | EURPLN | brak ATH (waluta) | | | n/d |
| 16 | USDPLN | brak ATH (waluta) | | | n/d |
| 17 | GBPPLN | brak ATH (waluta) | | | n/d |
| 18 | ZLOTO | 5318,40 (2026-01-29) | prasa: kontrakt lutowy zamknął 29.01.2026 na 5318,40 (spadek 0,3%); w trakcie sesji rekord 5626,80; 28.01 kontrakt kwietniowy rozliczony na 5447 | 0 wobec zamknięcia 29.01, ale to nie jest najwyższe rozliczenie żadnego kontraktu | CZĘŚCIOWO: ATH to najwyższe zamknięcie ciągłego `GC=F` (sklejka kontraktów, A1), nie historyczny rekord ceny; dzień zgodny |
| 19 | SREBRO | 115,08 (2026-01-26) | prasa: 26.01.2026 rekord 115,08 (źródło o niskiej wiarygodności, to raczej poziom w trakcie sesji); wg innych 29.01.2026 rekord w trakcie sesji ok. 121,62 | nie do rozstrzygnięcia | NIEPOTWIERDZONE: zamknięcie ciągłego `SI=F` nie ma niezależnego odpowiednika; sklejka kontraktów (A1) |
| 20 | ROPA (Brent) | 146,08 (2008-07-03) | FRED DCOILBRENTEU (spot): 143,95 (2008-07-03); 2.07 141,24, 7.07 139,62 | +2,13 USD (1,5%) | CZĘŚCIOWO: ten sam dzień; różnica to kontrakt `BZ=F` a cena spot (zgodne z uwagą audytu) |

## Wnioski

- **Zgodne co do wartości i daty (8 z 16 pozycji z ATH):** SPX, NASDAQ, NIKKEI, KOSPI, WIG20, DAX (wg audytu), BTC, ETH. Dla BTC i ETH referencja to ta sama seria FRED, z której liczy automat, więc to test poprawnego odczytu, nie niezależny dowód.
- **Brak świec odstających w zgodnych pozycjach:** w żadnej z nich ATH nie wygląda na świecę x50 ani x100, więc zanim weszła ochrona z N2, szczyty nie były zepsute.
- **Rozbieżne albo do sprawdzenia:** SWIG80 (o dzień i 0,8% względem prasy), WIG (0,1% wyżej niż w prasie), STOXX600 (dzień 12 albo 13.11), MWIG40, MDAX i srebro (brak niezależnego zamknięcia). Żadna z tych różnic nie wskazuje na błąd rzędu wielkości.
- **Kontrakty (złoto, srebro, ropa):** ATH liczony z ciągłego `GC=F`, `SI=F`, `BZ=F` jest sklejony z kilku kontraktów, więc nie musi się zgadzać z żadnym rekordem ceny (złoto, ropa) i nie ma niezależnego odpowiednika (srebro). To ten sam kłopot co A1 (rolowanie); pełne rozwiązanie jest odłożone.
- **Waluty:** cztery pozycje bez ATH z założenia.
- **Czego nie zrobiłem:** nie pobierałem pełnych historii (patrz ograniczenie wyżej); nie sprawdzałem oficjalnych tabel GPW, Deutsche Börse, STOXX ani CME (część stron blokuje automaty, nie obchodziłem blokad). Do zrobienia ręcznie przez właściciela albo po zgodzie: oficjalne zamknięcia SWIG80 z 1 i 2.06.2026, WIG z 16.11.2026, STOXX600 z 12 i 13.11.2026, MDAX z 2.09.2021.
