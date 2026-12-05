# Audyt B: automat danych (pipeline) i licencje

Stan na 5.12.2026, gałąź `audyt-automat`. Dowody: kod (plik:linia), prawdziwy `dane.json` z Pages (5.12.2026 11:09 UTC), historia 300 przebiegów `strona` z REST API GitHuba (bez klucza), stan z gałęzi `dane`, przypadki testowe na nagraniach (`docs/audyt/B_przypadki_pasek.py`, `docs/audyt/B_przypadki_reszta.py`; nie zmieniają kodu produkcyjnego). Testy `pipeline/testy` przechodzą przed zmianami (nie zmieniałem kodu).

Legenda: waga krytyczne / ważne / drobne / pomysł; koszt mały / średni / duży.

## Podsumowanie: pięć najważniejszych ustaleń

1. **B1 Zła wartość na pasku przechodzi bez kontroli** (ważne, krytyczne dla ATH): pasek ma zakres 1e-9..1e9, a kontrola skoku 15% dotyczy tylko indeksów i tylko pola zmiany z Yahoo. Złoto, srebro, ropa, BTC, ETH i waluty x100 albo /100 trafiają na tablicę. Jedna zła świeca w historii Yahoo **na stałe** psuje ATH (zapisany szczyt tylko rośnie).
2. **B4 Zła wartość kryptowaluty zatrzymuje cały plik**: BTC x100 przechodzi przez automat i dopiero schemat (`zmiana_proc_1w` > 1000) odrzuca cały `dane.json` (kod wyjścia 2). Tablica nie dostaje żadnych nowych danych, dopóki źródło się nie poprawi.
3. **B12 Rozmiar**: dziś (sobota) 19 875 B z budżetu 20 480 B (97%). W dzień roboczy `gieldy` rośnie o ok. 3,4 KB i `gpw_fazy_utc` o ok. 0,6 KB: szacunek 23,8 KB (+16% ponad budżet). Twardy limit na tablicy to 200 KB (`firmware/src/tablica/siec.cpp:20`), więc nic się nie psuje, ale cel w dokumentach (16 KB, 20 KB) jest nieprawdziwy.
4. **B14 Licencje**: Yahoo (10 z 20 pozycji paska i wszystkie ATH) zakazuje automatów i publikacji wprost w ToS; FRED zakazuje przechowywania i archiwizowania (a pełne odpowiedzi źródeł leżą publicznie na gałęzi `dane` i w `pipeline/testy/nagrania`); CoinGecko zakazuje redystrybucji. Decyzja D2 to znała, ale zakres jest większy niż sam `dane.json`.
5. **B8 Brak pamięci o błędach źródeł**: źródło, które odmawia (403, timeout), jest pytane przy każdym przebiegu budowy (ok. 52 razy na dobę, w oknach otwarcia co 5 minut), bez wydłużania odstępu. To jest dokładnie to, czego nie wolno robić wobec odmów (CelesTrak podaje blokadę IP po ponad 50 błędach na 2 godziny).

Do pozytywów: współbieżność jest poprawna (B10), minuty Actions nic nie kosztują w publicznym repo, odporność sieci na timeout, 429 i 5xx działa jak opisano.

---

## 1. Odporność i walidacja

### Co robi sieć (pipeline/siec.py), sprawdzone na atrapie `requests`

| Zdarzenie | Zapytań | Wynik | Uwaga |
|---|---|---|---|
| HTTP 429 | 1 | `BladZrodla` | `siec.py:81-82`: 4xx bez ponowienia, `Retry-After` ignorowany (dobrze: nie męczymy) |
| HTTP 503 dwa razy | 2 | `BladZrodla` | ponowienie po 2 s; serwer nie trafia do `milczace` |
| 503 potem 200 | 2 | wynik | ok |
| Timeout 30 s | 1 | `BladZrodla`, serwer do `milczace` | kolejne zapytania do tego serwera w przebiegu pomijane |
| `ConnectionError` x2 | 2 | `BladZrodla`, serwer NIE jest milczący | dla serwera, który odrzuca połączenia, każde źródło z niego robi 2 próby |
| 200 z pustym ciałem | 1 | zwraca `""` | parsery same łapią (CSV: brak kolumn, JSON: `ValueError`) |

Brak w `Siec`: limitu rozmiaru odpowiedzi, limitu czasu całkowitego (timeout 30 s dotyczy przerw między bajtami, powolny serwer może ciągnąć w nieskończoność), globalnego budżetu czasu przebiegu.

### Przypadki z absurdalnymi wartościami (nagrania, `B_przypadki_*.py`)

| Wejście | Wynik na `dane.json` | Czy dobrze |
|---|---|---|
| Złoto (Yahoo `GC=F`) x100 (cena i historia) | `wartosc` 363 960, `ath` 363 960, `od_szczytu` 0%, bez ostrzeżenia | NIE |
| Ropa `BZ=F` /100 | 0,9544, ATH 146,08, od szczytu -99,35%, bez ostrzeżenia | NIE |
| SPX cena x100, pole zmiany Yahoo normalne | 729 749, ATH 729 749, bez ostrzeżenia (skok 15% liczony z pola zmiany, nie z ceny) | NIE |
| Jedna świeca x50 w pełnej historii Yahoo `^GSPC` | ATH 379 620 i "-98,08% od szczytu"; **po kolejnym przebiegu z poprawną historią ATH nadal 379 620** | NIE, trwałe |
| BTC x100 (CoinGecko `simple/price`) | automat przepuszcza, schemat odrzuca cały plik: kod 2, pas `zmiana_proc_1w` 9914 > 1000 | częściowo (przez przypadek) |
| NBP EUR x10 | EURPLN 44,67, bez ostrzeżenia | NIE |
| BIS stopa JP ostatni punkt x0 | stopa 0,0, zmiana -1,25 (przyjęte, zakres -2..60) | wątpliwe |
| BIS stopa JP x10 | stopa 12,5, zmiana +11,25 (przyjęte) | NIE |
| BIS NZ x100 albo ujemna | odrzucone, kraj bez wartości | tak |
| US 10Y /10 w najnowszym wierszu | 0,494, `zmiana_1m` -4,496, przyjęte | NIE |
| `stan.json` uszkodzony | `BladZrodla` rzucony przez `Stan()` poza `try`, **cały przebieg pada** | NIE |

#### B1. Brak kontroli sensu wartości paska i ATH nieodwracalne (ważne)
- Dowód: `pipeline/skladanie.py:171` (`_sprawdz(..., (1e-9, 1e9), ...)`), `:176` (skok 15% tylko `instrument.indeks` i tylko `zmiana`), `:141-158` (`_szczyt`: `zapisany` tylko rośnie, zapis w `stan.dane["szczyty"]`). Przypadki wyżej.
- Skutek: błąd źródła x100 widać na tablicy przez 30 minut, ale ATH ze złą świecą zostaje na zawsze (do ręcznej edycji `stan.json` na gałęzi `dane`), a "gwiazdka ATH" i "od szczytu" są fałszywe dla wszystkich kolejnych dni.
- Poprawka: (a) dla każdej pozycji paska porównanie nowej wartości z poprzednią zapisaną w `stan.ostatnie` (odrzucić zmianę ponad np. 40% względem poprzedniej wartości z ostatnich 10 dni, bitcoin 60%), niezależnie od pola zmiany; (b) przy liczeniu szczytu odrzucać świecę, która przekracza 3x medianę zamknięć z ostatnich 250 sesji albo ma skok dzienny ponad 40%; (c) szczyt zapisywać razem z liczbą potwierdzeń (rośnie, jeśli nowy szczyt ma co najmniej 2 kolejne zamknięcia blisko siebie, albo jest ceną bieżącą); (d) narzędzie do wyzerowania szczytu (`python -m pipeline --zeruj-szczyt SPX`).
- Koszt: średni. Ryzyko: odrzucenie prawdziwego gwałtownego ruchu (kryptowaluty, ropa w kryzysie); limity ustawić szeroko, odrzucenie daje tylko ostrzeżenie i starszą wartość.

#### B2. Brak kontroli skoku stóp i rentowności (ważne)
- Dowód: `skladanie.py:19-20` zakresy -2..60 i -2..40, brak porównania z poprzednią wartością (`_wartosc`, `:44-107`). Przypadki: JP x10, US /10.
- Skutek: błąd o rząd wielkości mieszczący się w zakresie przejdzie; `zmiana_1m` pokazuje -4,5 punktu procentowego.
- Poprawka: zmiana wobec ostatniej wartości `stan.ostatnie` ponad 1,5 pkt proc. dla rentowności dziennej albo ponad 3 pkt proc. dla stopy bez decyzji (stopy zmieniają się skokowo, więc tylko ostrzeżenie i przytrzymanie na jeden przebieg: zaakceptować, jeśli ten sam odczyt wróci w kolejnym przebiegu). Koszt: mały-średni.

#### B3. Uszkodzony `stan.json` zatrzymuje automat (ważne)
- Dowód: `pipeline/stan.py:47` (rzuca `BladZrodla`), `pipeline/__main__.py:56` (`Stan(...)` poza obsługą błędów). Przypadek: obcięty plik daje wyjątek i brak publikacji.
- Skutek: samonaprawa nie istnieje. Plik jest zapisywany przez `stan.json.tmp` i `replace` (dobrze), więc uszkodzenie jest mało prawdopodobne, ale ręczna edycja albo ucięty `git checkout` zatrzyma wszystko do ręcznej naprawy. Tablica po 3 godzinach pokaże "BRAK POLACZENIA".
- Poprawka: przy `ValueError` wczytać kopię z poprzedniego commitu gałęzi `dane` (`git show HEAD~1:stan.json`) albo zacząć od pustego stanu z ostrzeżeniem do raportu. Koszt: mały. Ryzyko: pusty stan zeruje szczyty i historię (da się je odbudować ze źródeł, patrz B1).

#### B4. Jedno złe źródło odrzuca cały plik przez schemat (ważne)
- Dowód: `__main__.py:64-67` (kod 2 i brak zapisu, nic nie jest publikowane); przypadek BTC x100.
- Skutek: schemat jest ostatnią siatką, ale odrzuca całość zamiast jednej pozycji. Przez godziny nowe dane (także poprawne stopy, pogoda, ISS) nie docierają na tablicę.
- Poprawka: przy błędzie schematu pozycji usunąć tylko tę pozycję (ostatnia dobra wartość z `stan.ostatnie` z ostrzeżeniem), reszta idzie dalej; kod wyjścia 2 tylko gdy błąd dotyczy struktury. Koszt: średni.

#### B5. Źródła bez własnej kontroli formatu (drobne)
- `chile` (`rentownosci.py:184-197`) i `islandia` (regex na XML) parsują HTML/XML wyrażeniami regularnymi; zmiana układu strony daje `BladZrodla` albo, gorzej, przesunięcie kolumn: Chile sprawdza `len(dni) == len(komorki)`, Islandia nie sprawdza niczego poza regexem. Wyjście: ostrzeżenie w raporcie jest, więc skutek to tylko brak wartości (OECD miesięczne). Drobne.
- `gpw` (`rynki.py:76`) łapie wszystko w trybie DAY i ignoruje (poprawne). Pogoda: `aerozole` opcjonalne, brak wartości jest ok.
- Open-Meteo: temperatura bez zakresu (`niebo.py:73`); -40..45 jest w dokumentach (`03_dane.md`, "Walidacja"), ale w kodzie nie ma. Jedna linia kontroli. Drobne, koszt mały.

## 2. Wydajność, limity, minuty

### B6. Statystyki przebiegów (API GitHuba, 300 ostatnich przebiegów `strona`, 4-5.12.2026)
- Budzik daje przebieg co **300 s** (mediana odstępu), czyli co 5 minut, a nie co 10 jak piszą `docs/09_odswiezanie.md`, `docs/03_dane.md` i komentarz w `strona.yml`. Albo ustawienie w cron-job.org, albo dokumenty są nieaktualne (drobne, do poprawy w dokumentach po potwierdzeniu przez właściciela; nie zmieniałem).
- Na 285 przebiegów z budzika: 52 zbudowały dane (mediana odstępu 30 min, najkrótszy 1 min, czyli okno otwarcia), 233 skończyły się na zadaniu `sprawdz` (średnio 28 s). Przebieg z budową ma średnio 107 s (zadania: `sprawdz` ok. 24 s, `budowa` 36-64 s, `publikacja` 9-16 s). 1 przebieg anulowany (oczekujący zastąpiony nowszym, patrz B10).
- Minuty Actions na miesiąc, liczone z zaokrągleniem do pełnej minuty na zadanie: (288 przebiegów `sprawdz` + 52 x 2 zadania) x 30 dni, czyli ok. **11 700 min**. Repo publiczne: standardowe runnery są darmowe (limit minut nie obowiązuje). Gdyby repo kiedykolwiek stało się prywatne (konto Free 2000 min, Pro 3000), automat przekroczy limit ok. 4-6 razy. Jeśli etap "prywatne repo kodu" ma kiedyś nastąpić, trzeba najpierw obniżyć częstość (budzik co 15 min, sprawdzenie bez instalacji Pythona).
- Wniosek: nic nie jest zagrożone, ale `sprawdz` instaluje Pythona i pip za każdym razem (ok. 20 s) tylko po to, żeby w 80% przypadków nic nie zrobić. **Pomysł:** pierwszy krok samym `curl`+`jq` (wiek `wygenerowano_utc` poniżej 25 min i brak terminu okna: kończyć w 3 s); do Pythona przechodzić tylko, gdy może być okno. Koszt mały, zysk: mniej hałasu, 5x krótsze przebiegi.

### B7. Zapytania na przebieg (replay na nagraniach, `pipeline/testy`)
Zimny start: 86 zapytań do 31 serwerów (Yahoo 20, GPW 16, Riksbank 7, NBP 5, CoinGecko 4). Kolejne przebiegi ze stanem: +30 min 29 zapytań (Yahoo 10, GPW 8, CoinGecko 4), +1 h 37, +6 h 57, +24 h 78. Przy 52 budowach na dobę to ok. 1500 zapytań na dobę, z czego Yahoo ok. 500, GPW ok. 400, CoinGecko ok. 200 (4 na przebieg: dwa kursy i dwie historie, ok. 6 200 na miesiąc; plan Demo to 10 000 kredytów, czyli zapas jest, ale w oknach otwarcia, gdy budowa idzie co 5 minut, rośnie).
- Dwa równoległe `market_chart` dla BTC i ETH w każdym przebiegu to dodatek (1M i 1W); mógłby być pobierany co 6 godzin (`co_ile_h` dla historii osobno). Zysk: -2 zapytania na przebieg do CoinGecko. Koszt mały.
- Yahoo: 10 zapytań na przebieg wynika z tego, że każdy symbol ma własne `chart` z `range=3mo`. Nie ma sposobu na zbiorcze zapytanie bez ciasteczka (docs/13 rozważa `v7/quote`, nie obchodzone). Zostaje.

### B8. Brak pamięci o odmowie (ważne)
- Dowód: `pipeline/pobieracz.py:46-60`: wynik błędu jest tylko w pamięci jednego przebiegu (`self.wyniki`), a `stan.dane["zrodla"][nazwa]` zapisuje się wyłącznie po sukcesie. Źródło, które stale zawodzi, ma w stanie stary czas, więc w każdym kolejnym przebiegu jest pytane znowu. Replay: BoE, Bank of Canada i RBA (2 zapytania) są pytane przy każdym przebiegu +30 min, bo w nagraniach te odpowiedzi to błąd.
- Skutek: `docs/03_dane.md` mówi, że CelesTrak i FRED CSV nie odpowiadają z GitHuba. CelesTrak podaje: pobranie co 2 godziny, ponad 50 błędów HTTP (301/403/404) w 2 godziny to blokada IP, i radzi zatrzymać skrypt po 403. Przy 52 budowach na dobę to ok. 4 próby na 2 godziny (poniżej progu), ale to są błędy, które nie powinny się powtarzać. RBA F2 "serwer odmawia automatom" jest pytany przy każdej budowie, a nasza zasada mówi, że odmów nie obchodzimy.
- Poprawka: wpis negatywny w stanie (`zrodla_bledy[nazwa] = {czas, rodzaj}`); po 403/429 nie pytać przez 6 godzin, po timeoucie 1 godzinę, po 5xx 30 minut; raport pokazuje "pominięte do hh:mm". Koszt mały, ryzyko małe (może opóźnić powrót źródła o maksymalnie okres wstrzymania).
- Weryfikacja bez sprzętu: w raporcie przebiegu (Podsumowanie zadania `budowa`, tabela "Źródła") policzyć, ile razy w ciągu doby przy wierszach `celestrak`, `rba_f2`, `fred_*` stoi "BŁĄD". Tego nie mogłem odczytać przez API bez klucza (Podsumowanie wymaga logowania).

### B9. Brak budżetu czasu przebiegu (drobne)
- Dowód: `siec.py:55-85`: ponowienia i timeout 30 s; milczący serwer pomijany; brak limitu całkowitego. Najgorszy wypadek: ok. 30 serwerów x 30 s = 15 min przy wszystkich wiszących; zadanie `budowa` ma limit 20 minut (`strona.yml:82`), po którym przebieg jest zabijany bez zapisu stanu i bez publikacji, a powolny serwer wysyłający po bajcie na 29 s nie jest przerywany wcale. Pomiary: normalna budowa 36-64 s, więc ryzyko jest teoretyczne.
- Poprawka: globalny termin (np. 8 minut): po jego przekroczeniu `Siec` rzuca `BladZrodla` bez zapytania, a przebieg kończy się z tym, co ma; `stream=True` z limitem całkowitego czasu odpowiedzi. Koszt mały.

## 3. Współbieżność (ustalenie 5 z zadania)

### B10. Dwa przebiegi nie wchodzą sobie w drogę (OK, z uwagami)
- `strona.yml:24-26`: `concurrency: group: pages, cancel-in-progress: false` na poziomie całego workflow. Przebiegi stoją w kolejce po jednym; GitHub trzyma tylko jeden oczekujący i zastępuje starszy oczekujący nowszym (to jest ten 1 anulowany przebieg w historii). Zadanie `sprawdz` drugiego przebiegu zaczyna się dopiero po zakończeniu pierwszego, więc widzi już świeży plik (adres `?przebieg=<run_id>` omija pamięć podręczną Pages).
- Zapis gałęzi `dane`: krok `git push` bez `--force` z płytkiego klonu; jedyny pisarz to ten workflow (przebiegi z innych gałęzi nie zapisują: `if: github.ref == 'refs/heads/main'`), więc wyścigu nie ma. Kopia w prywatnym repo: `--force` z jednego commita (`tools/prywatne_repo.py:54`), jeden pisarz, ok.
- Uwaga (ważne, B11): kopia w prywatnym repo ma `continue-on-error: true`, a **tablica czyta właśnie stamtąd** (`firmware/src/tablica/siec.cpp:19`, adres `.../tablica-led-dane/contents/dane.json`, token odczytu), a nie z Pages. Gdy klucz wdrożeniowy wygaśnie, repo zniknie albo push się nie uda, przebieg jest zielony, strona publiczna świeża, a tablica dostaje stare dane. Nic tego nie ostrzega poza adnotacją w przebiegu. Tablica pokaże "BRAK POLACZENIA" dopiero po 3 godzinach. Poprawka: gdy krok kopii zawiedzie, zadanie `budowa` kończy się czerwono (z `continue-on-error: false`, publikacja Pages i tak może iść, jeśli kolejność kroków zostanie zmieniona na "Pages najpierw") albo dopisać ostrzeżenie do `dane.json` (`ostrzezenia`, poziom `stare`). Koszt mały. Zasada z `CLAUDE.md` "tablica pobiera tylko jeden dane.json z GitHub Pages" nie jest dziś spełniona: dane z prywatnego repo; do zaktualizowania.
- Rozjazd kolejności: stan na `dane` zapisuje się przed publikacją Pages. Jeśli publikacja Pages padnie, kolejny przebieg widzi stary plik, buduje ponownie, a źródła są w stanie, więc jest to prawie darmowe: samonaprawia się. Drobne.
- Gałąź `dane` rośnie: 325 commitów w 6,7 doby (ok. 48 na dobę), repo 10,6 MB (`size` z API). Przy tym tempie ok. 1,5 MB na dobę, ok. 550 MB rocznie (stan.json 177 KB, z czego `zrodla` 153 KB: BIS 42 KB, Open-Meteo 19 KB). Nie jest to limit (zalecenie GitHuba: poniżej 1 GB), ale to jedyny składnik, który rośnie bez końca. Poprawka: raz na kwartał lub miesiąc przycinać gałąź `dane` do jednego commita (`git checkout --orphan`, force-push), albo trzymać w stanie tylko to, co jest potrzebne (`zrodla` dla BIS tylko 100 dni, już jest). Pomysł, koszt mały.

## 4. Budżet 20 KB `dane.json`

### B12. Rozbicie bajtów prawdziwego `dane.json` (5.12.2026, sobota, 19 875 B)

| Sekcja | Bajty | Udział | Uwagi |
|---|---|---|---|
| rentownosci_10y | 5 329 | 26,8% | 38 pozycji, ok. 140 B każda |
| pasek | 4 617 | 23,2% | 20 pozycji, ok. 230 B |
| stopy | 4 096 | 20,6% | 38 pozycji, ok. 108 B |
| gieldy | 2 598 | 13,1% | w dzień roboczy do ok. 5,9 KB |
| pogoda | 2 426 | 12,2% | 14 godzin po ok. 165 B |
| gpw_fazy_utc | 326 | 1,6% | w dzień roboczy do ok. 930 B |
| iss_tle | 155 | 0,8% | |
| voyager1 | 77 | 0,4% | |
| wersja, mock, wygenerowano_utc, ostrzezenia | 79 | 0,4% | |

Rozbicie pól (suma bajtów w sekcji):
- stopy: `nowe_od_utc` 999, `data` 740, `zrodlo` 714, `zmiana_1m` 598, `wartosc` 542, `kod` 418.
- rentownosci_10y: `data` 740, `zrodlo` 720, `nowe_od_utc` 703, `zmiana_1m` 666, `szara_od_utc` 646, `zolta_od_utc` 646, `wartosc` 585, `kod` 418, `bez_benchmarku` 110.
- pasek: `szara_od_utc` 684, `zmiana_proc_1m` 458, `zmiana_proc_1d` 450, `zmiana_proc_1w` 447, `zrodlo` 434, `data` 400, `od_szczytu_proc` 392, `ath_data` 384, `wartosc` 356, `nazwa` 320, `ath` 243.
- Wszystkie znaczniki czasu ISO: 188 sztuk, 4 136 B (21% pliku). Daty `RRRR-MM-DD`: 110 sztuk. `zrodlo`: 94 wartości, 1 774 B, w tym 17x `ebc_stopa` i 13x `ebc_10y`.

**Szacunek dnia roboczego** (funkcja `kalendarz` na wtorek 8.12.2026 13:00 UTC): `gieldy` 5 944 B (sobota 2 589), `gpw_fazy_utc` 931 B (sobota 311): plik ok. **23,8 KB**, czyli 16% powyżej budżetu 20 KB, 45% ponad cel 16 KB z `03_dane.md` i `__main__.py:CEL_ROZMIARU`. Dokumenty (`03_dane.md:184`: 15,6/17 KB) są nieaktualne po dodaniu 20 pozycji paska i pól świeżości.

Czy to groźne? Dla tablicy nie: limit odpowiedzi to 200 KB (`siec.cpp:20`), plik czytany jest do PSRAM. Realny koszt to transfer (bez gzip) przy każdej zmianie pliku: 24 KB co 5 minut w oknach otwarcia, co 30 minut poza nimi, oraz czas TLS (w `docs/11_odpornosc.md` pamięć wewnętrzna przy połączeniu jest wąskim gardłem, nie rozmiar ciała). Raport automatu (`__main__.py:35`) przypomina "ponad cel", ale nikt tego nie egzekwuje.

#### Co da się skrócić bez straty informacji (propozycje, zmieniają format, więc do decyzji właściciela)
1. **`gieldy` jako reguły zamiast list sesji** albo jako czas w minutach od `wygenerowano_utc`: sesje ISO to 2 znaczniki po 22 B w każdej sesji. Zapis `[minuty_od_teraz_otwarcie, minuty_zamkniecie]` (liczby całkowite) zmniejsza sekcję ok. 3-krotnie: dzień roboczy 5,9 KB do ok. 2 KB. Wymaga zmiany `core/data_model` i `swiezosc`. Oszczędność ok. 3,5 KB (największa).
2. **Znaczniki `szara_od_utc`, `zolta_od_utc`, `nowe_od_utc`** (3 x ok. 700 B = 2,0 KB; plus pasek 684 B): zapisywać jako liczbę minut względem `wygenerowano_utc` (4-6 cyfr zamiast 22 znaków). Oszczędność ok. 1,6 KB. Dodatkowo `nowe_od_utc` jest potrzebne tylko do rotacji "świeżych" krajów przez kilka godzin: usuwać po 24 godzinach (dziś 46 wpisów, żaden nie starszy niż 48 godzin, więc teraz zysk 0, ale to chroni przed wzrostem).
3. **`zrodlo` skrócone do 1-2 znaków z tabeli w `schemat.json`** (94 wpisy, 1 774 B): ok. 1,2 KB zysku, ale to pole służy diagnostyce w pilocie, więc zmiana jest widoczna.
4. **Pogoda `noc`**: `czas_utc` dla 14 kolejnych godzin można zastąpić jednym `start_utc` i indeksem (14 x 22 B = 300 B), `wiatr_250` i `porywy` są potrzebne rdzeniowi; zysk ok. 300 B.
5. Format: plik ma 159 znaków nowej linii; rozdzielanie wierszy po pozycji jest dla czytelności. Zysk zerowy.
6. Nie skracać: nazw pól dla czytelności (`zmiana_proc_1m` itd.): łącznie ok. 1,9 KB nazw pól w `pasek`, ale mapowanie ruszałoby rdzeń i schemat (zysk ok. 1 KB, ryzyko średnie, nie polecam).

Razem pozycje 1-4: ok. 6,5 KB, czyli dzień roboczy ok. 17,3 KB. Koszt: średni (rdzeń, schemat, symulator, wzorce golden), więc **tylko po decyzji właściciela**, a jeśli budżet 20 KB nie ma uzasadnienia sprzętowego, prościej uznać, że obowiązuje 28 KB (komentarz w `__main__.py` i `03_dane.md`) i pilnować go testem (`test_automat`: `len(tekst) <= 28 KB` dla chwili w środku dnia roboczego).

#### Gzip i pamięć podręczna
- Pages odpowiada na `Accept-Encoding: gzip` (przy nagłówku curl rozmiar transferu 3 296 B zamiast 19 875 B, 6x mniej), ale **tablica nie prosi o gzip** (`siec.cpp` nie ustawia `Accept-Encoding`, w `samoloty.cpp:61` jest jawny komentarz "bez prośby o gzip", bo `esp_http_client` nie rozpakowuje sam). Tablica czyta jednak nie z Pages, tylko z Contents API prywatnego repo (B11) z nagłówkiem `application/vnd.github.raw+json`; to API nie kompresuje gzipem odpowiedzi surowych zawsze, więc transfer to pełne 20-24 KB.
- `ETag` i `If-None-Match`: obsługiwane (`siec.cpp:114`, wynik 304 to "bez zmian"); odpowiedź 304 nie liczy się do limitu 5000 zapytań na godzinę dla uwierzytelnionych. Częstość pytania: co 30 min, w oknach (35 min po otwarciu rynku, fixingu albo terminie) co 5 min (`pobieranie.h:31-33`). Ile kosztuje to w dobę: do ok. 70 zapytań na dobę w trybie zwykłym i okien razem; transfer tylko przy zmianie pliku (co 30 min poza oknami, w oknach co przebieg budowy), czyli rzędu 52 x 24 KB = 1,2 MB na dobę. Nic groźnego.
- `Cache-Control` Pages: `max-age=600` (nagłówek z odpowiedzi 5.12.2026), `Last-Modified` i `ETag` są. Dotyczy symulatora i pasków diagnostycznych; tablica go nie używa.
- Heatmapy: nie ma jeszcze publikacji (`/heatmapy.json` na Pages: 404, są tylko `mock/heatmapy.json`).

### B13. `mock/heatmapy.json` (9 395 B, 4 plansze, 410 kafelków)
| Plansza | Kafelków | Bajty |
|---|---|---|
| S&P500 | 200 | 4 418 |
| STOXX600 | 131 | 2 946 |
| WIG | 65 | 1 535 |
| KRYPTO | 14 | 410 |
Każdy kafelek `[x,y,w,h,zmiana*10,"ALIAS"]` to ok. 22 B. Razem z `dane.json` (24 KB w dzień roboczy) daje to ok. 33 KB na cykl odświeżenia, jeśli heatmapa miałaby być odświeżana tak samo często.
- **Pomysł (bez straty):** rozdzielić układ od zmian. Układ (x, y, w, h, alias) zależy od kapitalizacji i zmienia się najwyżej raz na dobę (z histerezą, jak sugeruje `docs/13`), a zmiany procentowe co przebieg: tablica pobiera `heat_uklad.json` (ok. 8 KB, raz na dobę, z ETag) i `heat_zmiany.json` (tablica liczb w kolejności kafelków, ok. 410 x 4 B = 1,6 KB co 30 minut). Zysk: ok. 8 KB mniej na cykl, a układ stabilny między dniami (to też rozwiązuje punkt otwarty w `docs/13`). Alternatywa: squarify w rdzeniu, gdzie plik niesie tylko `[alias, kap, zmiana]`; kosztuje czas klatki na ESP32, nie polecam.
- Kolor kafelka i napis: dobrze, że liczy je tablica.

## 5. Licencje i warunki użycia

Sposób ustalenia: strony warunków czytane 5.12.2026 przez narzędzie do czytania stron (dosłowny tekst tylko tam, gdzie zaznaczono; streszczenia modelu oznaczone "stream." przy fragmentach nieczytanych w całości). Nic nie obchodzono; strony zablokowane są oznaczone "nieodczytane". To nie jest porada prawna.

| Źródło (pozycje) | Automaty | Publikacja wartości w publicznym repo | Skąd to wiem | Ryzyko |
|---|---|---|---|---|
| **Yahoo Finance chart** (SPX, NASDAQ, STOXX600, NIKKEI, KOSPI, DAX, MDAX, złoto, srebro, ropa + ATH) | NIE bez zgody: ToS §2(d)(9) "using any automated means" | NIE bez pisemnej zgody (§2(h)), bez wyjątku hobbystycznego | legal.yahoo.com/us/en/yahoo/terms/otos (dosłownie) i .../product-atos/apiforydn (YDN: limity "at Yahoo's sole discretion") | **Wysokie** prawnie (10 z 20 pozycji), niskie operacyjnie dopóki Yahoo nie zablokuje IP Actions |
| **FRED** (zapasy: SP500, NASDAQ100, NIKKEI225, ropa, BTC, ETH, DGS10, miesięczne 10Y, DFEDTARU) | API z kluczem: tak. Scraping strony: zakazany | NIE bez zgody: `/legal/` zakazuje "store, cache, or archive" i publikacji; SP500 "Reproduction ... prohibited" (S&P DJI), NIKKEI225 wymaga zgody Nikkei | fred.stlouisfed.org/docs/api/terms_of_use.html, /legal/, /series/SP500, /series/NIKKEI225 | **Wysokie** dla S&P i Nikkei, średnie dla reszty. Pełne odpowiedzi FRED leżą publicznie w stanie na gałęzi `dane` i w `pipeline/testy/nagrania` |
| **CoinGecko** (BTC, ETH; planowane krypto w heat mapie) | tak, przez API w limitach planu | NIE: §4.1.6 "re-distribute", §6.2; wyjątek tylko Enterprise; wymagany napis "Powered by Coingecko" (§4.3) | coingecko.com/en/api_terms (5.9.2025), /en/api/pricing | **Średnie-wysokie**; brak napisu atrybucji na tablicy i w repo |
| **GPW Benchmark** (WIG, WIG20, mWIG40, sWIG80; adres wykresu nieudokumentowany) | nieodczytane (regulamin: 404 pod `/regulamin`) | nieodczytane | brak strony do przeczytania | **Nieznane**, adres `chart-json.php` to wewnętrzny interfejs strony; wymaga zapytania do GPW Benchmark o zgodę |
| **NBP** (kursy, stopa referencyjna) | publiczne API (api.nbp.pl) bez zakazu | niejasne: stopka "Wszystkie prawa zastrzeżone", licencji nie ma na api.nbp.pl; nbp.pl za ochroną antybotową ("nieodczytane") | api.nbp.pl (odczytane), nbp.pl nie | Niskie-średnie (dane publiczne, ale bez licencji) |
| **EBC** (stopy, EURUSD, 10Y konwergencji) | brak zakazu w odczytanej treści | tak, ze wskazaniem EBC i oznaczeniem zmian | ecb.europa.eu/services/disclaimer (streszczenie częściowe); Data Portal nieodczytany | Niskie |
| **BIS** (stopy, zapas wszędzie) | brak zasad na stronie warunków | niekomercyjnie ze wskazaniem; **statystyki Data Portal mają osobne warunki ("About BIS statistics"), nieodczytane** | bis.org/terms_conditions.htm | Średnie (do przeczytania osobne warunki) |
| **OECD** (10Y miesięczne MX, CO, CR, CH, NZ, IL, KR, AU) | nieodczytane (403) | nieodczytane; powszechnie podawana licencja CC BY 4.0 dla danych OECD, ale tego nie sprawdziłem | oecd.org: 403 | Nieznane do potwierdzenia |
| **Open-Meteo** (pogoda i aerozole) | tak, darmowe API tylko niekomercyjnie: 600/min, 5000/godz., 10 000/dzień | tak, CC BY 4.0 z atrybucją | open-meteo.com/en/terms i /en/pricing (dosłownie) | **Niskie**, ale atrybucja "Open-Meteo.com" jest wymagana (do dodania na stronie symulatora i w README) |
| **JPL Horizons** (Voyager 1) | API HTTP, bez zasad dla automatów | brak zasad na stronie API; materiały NASA zwykle bez ograniczeń (nieczytane) | ssd-api.jpl.nasa.gov/doc/horizons.html | Niskie |
| **CelesTrak** (ISS) | tak, ale pobieranie tylko raz na 2 godziny; ponad 50 błędów HTTP na 2 godziny to blokada IP; zalecenie: zatrzymać skrypt po 301/403/404 | usage-policy nieodczytana | celestrak.org/NORAD/documentation/gp-data-formats.php | Średnie (B8), niskie dla publikacji TLE |
| **wheretheiss.at** (zapas ISS) | strona deweloperska nie odpowiedziała (ECONNREFUSED); limit "ok. 1 zapytanie na sekundę" wiem tylko z zadania, nie sprawdzony | nieodczytane | brak | Nieznane |
| **US Treasury, NY Fed** (10Y US, górna granica Fed) | nieodczytane (nie podałem adresów stron warunków) | zwykle dane publiczne USA bez ograniczeń (ogólna wiedza, nieweryfikowana) | brak | Niskie, do sprawdzenia |
| Banki centralne (Bundesbank, Riksbank, Norges, BoC, RBA, BoE, MNB, ČNB, DN, SNB, BoJ/MoF, BdE, NBB, BCCh, Sedlabanki) | patrz `docs/03_dane.md` i `docs/08_dzienne_10y.md`: warunki wg streszczeń wyszukiwarki; SNB: tylko użytek niekomercyjny | wg tych dokumentów ze źródłem; BoC i RBA (CC BY 4.0) potwierdzone, reszta nie | `03_dane.md` (nieczytane przeze mnie ponownie) | Niskie-średnie; SNB i NBP do rozstrzygnięcia na końcu |
| **BondSpot** (10Y Polska, fixing) | strona HTML bez zasad w odczycie | nieodczytane | brak | Średnie: serwis komercyjny, nie ma licencji |

Zakres tego, co jest publiczne, jest większy niż `dane.json` (nowe ustalenie B14):
- gałąź `dane` (publiczna): `stan.json` 177 KB z pełnymi odpowiedziami źródeł (`zrodla`: m.in. `yahoo_*`, `szczyt_*` z całą historią ATH, `fred_*`, `gpw`, `coingecko`, `bis`) oraz `historia/RRRR.csv` z dziennymi wartościami;
- `pipeline/testy/nagrania` (718 KB, w repo `main`): 47 odpowiedzi FRED, 26 Yahoo, 9 GPW, 4 CoinGecko.
To już jest "store, cache, archive" w rozumieniu FRED i "reproduce" w rozumieniu Yahoo. `docs/00_stan.md` ma zapis "na koniec rozstrzygnąć"; dopisać do tego zakresu stan.json i nagrania, bo usunięcie samej publikacji `dane.json` ich nie obejmie (gałąź `dane` wymaga usunięcia lub przeniesienia do prywatnego repo).
**Propozycja (do decyzji właściciela):** (a) gałąź `dane` przenieść całkowicie do prywatnego repo (kopia już istnieje, B11), publiczny pozostaje tylko `dane.json` z Pages bez surowych odpowiedzi; (b) nagrania testowe skrócić do pól, które test czyta, albo zastąpić syntetycznymi; (c) dodać atrybucje do strony i README: Open-Meteo.com, FRED (notka "uses the FRED API ...", gdy zostanie), CoinGecko "Powered by CoinGecko" (gdy zostanie), EBC, NBP, BIS, RBA, BoC, BoE (OGL).

### Źródła kapitalizacji do heat map (zapytanie z zadania)
| Opcja | Co wiem z przeczytanych stron | Ocena |
|---|---|---|
| Yahoo (kursy, `v7/quote` z kapitalizacją) | ToS zakazuje automatów i publikacji (j.w.); `v7/quote` wymaga ciasteczka (nie obchodzić) | **odradzam** jako podstawę; kursy to już ryzyko z B14 |
| Nasdaq.com screener | strona warunków nie odpowiedziała (timeout), brak odczytu | **nieznane**; scraping screenera jest nieudokumentowanym API, nie polecam bez odczytu warunków |
| companiesmarketcap.com | regulamin §5c: bez zgody nie wolno "reproduce, distribute, or create derivative works" (poza użyciem redakcyjnym); brak zakazu scrapingu wprost; ostatnia zmiana regulaminu 10.11.2023 | **odradzam**: publiczne repo hobbystyczne to nie "użycie redakcyjne" |
| CoinGecko `coins/markets` (250 monet jednym zapytaniem, 1 kredyt) | Demo: 10 000 kredytów/mies., 100/min, "Attribution required"; ToS zakazuje redystrybucji (Enterprise wyjątek) | **do zapytania** do CoinGecko; jedno zapytanie na przebieg wystarcza (ok. 1500/mies.), plan Demo wystarcza ilościowo |
| Financial Modeling Prep, Finnhub | strony cenników: 403 i pusta odpowiedź | nieodczytane, brak oceny |
| Alpha Vantage | darmowy klucz: 25 zapytań/dobę; płatny od 49,99 USD/mies.; dane czasu rzeczywistego "for personal use" | za mało dla 4 plansz w ciągu dnia (wymagane 64-128 zapytań na dobę) |
| Twelve Data | Basic: 800 zapytań/dobę, "not licensed for commercial use"; wyświetlanie publiczne wymaga planu biznesowego | niejasne dla publicznej publikacji |
| EODHD | darmowy: 20 zapytań/dobę; Fundamentals (kapitalizacja historyczna) płatny od 49,99 USD/mies., cennik "personal" | płatne, nie w tym projekcie |
| SEC EDGAR (liczba akcji, XBRL `companyfacts`) | API bez klucza, dane publiczne; limit i User-Agent z `sec.gov` nie potwierdzone na przeczytanej stronie | **najbezpieczniejsze dla spółek USA** (liczba akcji) |
| Wikipedia / Wikidata (skład indeksów) | Wikidata CC0 (potwierdzone), lista S&P 500 na Wikipedii CC BY-SA (nie czytałem) | dobre na skład, nie na kapitalizację |

**Rekomendacja:** kapitalizacja = cena x liczba akcji. Liczbę akcji (zmienia się raz na kwartał) wpisać do **ręcznej tabeli w repo** (`pipeline/heat_akcje.json`, aktualizacja raz na kwartał ze sprawozdań i SEC EDGAR dla USA, skład z Wikipedii z atrybucją); wagi kafelków z tej tabeli, nie z żywego źródła, więc problem licencji kapitalizacji znika. Pozostaje licencja **ceny i zmiany dziennej** (te same ryzyka co pasek: Yahoo i CoinGecko). Do rozstrzygnięcia z właścicielem: czy akceptujemy to samo ryzyko dla ok. 400 spółek, czy kupujemy licencjonowane dane (np. plan biznesowy, poza zakresem hobby). Alternatywa niskiego ryzyka: plansze tylko dla źródeł oficjalnych (np. same indeksy i waluty zamiast spółek) kosztem pomysłu. Żadnych kont nie zakładałem.

## 6. Wpływ na tablicę (skrót)
- Źródło danych tablicy to **prywatne repo** przez Contents API z tokenem odczytu (ważny do 29.11.2027), nie Pages: `firmware/src/tablica/siec.cpp:19`. Zapytanie z `If-None-Match`; odpowiedź 304 bez ciała.
- Tablica nie prosi o gzip i nie ma jak go rozpakować (`samoloty.cpp:61`); plik leci w całości (20-24 KB).
- Częstość: co 30 min, w oknach co 5 min (`pobieranie.h:31-33`), po błędzie 2/5/10 min. Dane po stronie automatu zmieniają się najwyżej 52 razy na dobę, więc większość zapytań w oknach to 304.
- Weryfikacja na sprzęcie (Diagnostyka pilota): liczba pobrań z wynikiem "bez zmian" kontra "nowe" w ciągu doby i rozmiar ostatniej odpowiedzi; pozwoli stwierdzić, czy 24 KB po TLS nie koliduje z buforem 4 KB w `siec.cpp:48` (bufor 4096 jest rozmiarem pojedynczego odczytu, nie limitem ciała).

## Spis ustaleń
| Id | Obszar | Waga | Koszt |
|---|---|---|---|
| B1 | walidacja paska, ATH nieodwracalne | ważne | średni |
| B2 | walidacja stóp i 10Y | ważne | mały-średni |
| B3 | uszkodzony stan.json zatrzymuje automat | ważne | mały |
| B4 | jeden zły wpis odrzuca cały plik | ważne | średni |
| B5 | parsery regexowe, brak zakresu temperatury | drobne | mały |
| B6 | częstość budzika i minuty Actions | drobne (dokumenty), pomysł (sprawdzanie curlem) | mały |
| B7 | zapytania na przebieg | pomysł | mały |
| B8 | brak pamięci odmów, ponowne pytanie źródeł z odmową | ważne | mały |
| B9 | brak budżetu czasu przebiegu | drobne | mały |
| B10 | współbieżność | OK, uwagi | |
| B11 | kopia prywatna `continue-on-error`, tablica czyta stamtąd | ważne | mały |
| B12 | rozmiar `dane.json` | ważne | średni |
| B13 | heatmapy: rozdzielić układ i zmiany | pomysł | średni |
| B14 | licencje, zakres publicznych kopii | krytyczne (prawo) / ważne | średni |
