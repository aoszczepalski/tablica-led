# 21. Pilot 2.0, C6: alarmy cen dla pozycji paska (makieta do akceptacji)

Stan 7.12.2026: **zaprogramowane** (rdzeń, firmware, strona pilota, symulator), na sprzęcie nieuruchomione. Poniższy opis powstał przed kodem; decyzje z wdrożenia są w `docs/decyzje_bez_pytania.md` (wiersze "C6 kod").

- Makieta strony: `docs/makiety/pilot_alarmy_cen.html` (jeden plik, bez zewnętrznych zasobów, nic nie łączy się z tablicą; wartości i progi zmyślone). Stan początkowy z adresu: `#s=gotowe|wywolany|dwa|stare|pusto`.
- Zrzuty strony 390 px (skala 2): `docs/img/pilot_alarmy_gotowe.png`, `pilot_alarmy_wywolany.png`, `pilot_alarmy_dwa.png`, `pilot_alarmy_stare.png`, `pilot_alarmy_pusto.png`.
- **Baner na panelu z prawdziwego kodu rdzenia** (czcionki F3 i F5, ekran Notowania z `mock/dane.json`; narzędzie podglądu `tools/podglad/c5_c6_zrzuty.py`, układ baneru to propozycja): `docs/img/c6_baner_gorny.png` (BTC powyżej 100000), `c6_baner_dolny.png` (EURPLN poniżej 4.20), `c6_baner_dwa_1.png` i `c6_baner_dwa_2.png` (dwa alarmy na zmianę, licznik 1/2 i 2/2), `c6_baner_stare.png` (cena żółta z datą `Z 05.12`), `c6_bez_banera.png` (ekran bez alarmu, dla porównania).

## Funkcja

Dla każdej z pozycji paska notowań (dziś 20: SPX, NASDAQ, STOXX600, NIKKEI, KOSPI, WIG, WIG20, MWIG40, SWIG80, DAX, MDAX, BTC, ETH, EURUSD, EURPLN, USDPLN, GBPPLN, ZLOTO, SREBRO, ROPA) można ustawić **próg górny** (alarm, gdy cena dojdzie do niego od dołu) i/lub **dolny** (gdy spadnie do niego od góry). Najwyżej 20 pozycji z progami.

## Jak liczone

- **Kiedy:** tylko przy każdym **nowym `dane.json`** (po udanym parsowaniu, gdy zmienił się `wygenerowano_utc`), nie co klatkę i nie co sekundę. Funkcja czysta w rdzeniu: `evaluateAlarms(const BoardData&, const AlarmConfig&, AlarmState&, nowMs)`; wynik wchodzi do klatki jako lista aktywnych banerów. Cena to `TickerItem::value`.
- **Wyzwalanie na zboczu:** alarm zapala się, gdy stan jest "uzbrojony" i cena osiąga próg (górny: `wartość >= próg`, dolny: `wartość <= próg`). Ustawienie progu, który cena już przekroczyła, **nie** zapala alarmu: pozycja startuje jako "po przekroczeniu" i strona mówi to wprost ("BTC jest już powyżej progu: alarm zadziała po spadku poniżej X i ponownym przekroczeniu").
- **Histereza przeciw migotaniu:** alarm wraca do gotowości dopiero, gdy cena cofnie się za próg o **0,5% progu** (górny: `wartość < próg x 0,995`, dolny: `wartość > próg x 1,005`). Cena krążąca ±0,4% wokół progu przez 100 kolejnych plików zapala alarm **raz** (test przy kodzie). Pojedyncza stała `kAlarmHysteresisPct = 0.5`; dla par walutowych (EURPLN 4,25: 0,02) i indeksów to samo 0,5%, do zmiany po obserwacji.
- **Stany (RAM):** `uzbrojony` -> `wywołany` (baner widoczny, od chwili wywołania) -> `wyciszony` (skasowany ręcznie albo po 6 h; baner schowany) -> `uzbrojony` po cofnięciu o histerezę. Po restarcie stany nie są zapamiętywane (tylko progi): pozycja, której cena jest po przekroczeniu progu, startuje jako "po przekroczeniu" (cicho), więc po restarcie nie ma fałszywego alarmu; alarm zgubiony przez restart nie wraca. Ta wada jest zamierzona i opisana.

## Jak wygląda baner na panelu

Baner **zastępuje pasek notowań** (wiersze 53-63, pod separatorem y52) na ekranie Notowania, na ciemnobursztynowym pasmie `#241800` (bez wielkiej plamy światła). Elementy: trójkąt 7x4 (w górę: próg górny, w dół: dolny), nazwa pozycji F5 błękitna, cena F5 biała (żółta z datą `Z dd.mm`, gdy stara), próg `PROG 100000` F3. **Kierunek jest podany kształtem trójkąta i słowem**, a nie samym kolorem: kolor górnego to żółty `#ffc400`, dolnego pomarańcz `#ff9f43`; nie ma pary czerwony i zielony, a obok niebieskiego nie ma czystej szarości (licznik `1/2` jest beżowy `#b09a7a`). Baner **nie miga** i nie ma dźwięku (tablica jej nie ma). Przy kilku alarmach banery zmieniają się co 3 s z licznikiem `1/2` (słowo `PROG` znika, żeby się zmieściło).

Baner jest tylko na ekranie Notowania (domyślnie jedynym w planie). Na innych ekranach (mapa, niebo, wybrane z pilota) alarm nie jest rysowany; pilot pokazuje go zawsze jako kartę "Alarmy na tablicy" z przyciskiem Skasuj, a baner pojawi się po powrocie na Notowania.

## Jak się kasuje

1. Przycisk **Skasuj alarm** na stronie pilota (stan wyciszony, pozycja wraca do gotowości po cofnięciu ceny o histerezę).
2. Samoczynnie: gdy cena cofnie się o histerezę (stan uzbrojony), albo po **6 godzinach** od wywołania (stan wyciszony), bo nikt nie musi być przy tablicy.
3. **Usuń pozycję** kasuje oba progi (zapis NVS). Zmiana progu zeruje stan tej pozycji.

## Dane stare albo zamrożone (kontrola serii)

Pozycja jest "niewiarygodna", gdy spełnia którykolwiek warunek z istniejących reguł świeżości: `TickerItem::delayed` (cena o sesję w tyle, w tym zamrożona seria, którą `kontrola_serii` zamienia na `opozniony`), cena nie jest z bieżącej sesji (`tickerPriceIsCurrent` fałsz), pozycja jest na liście `BoardData::seriesNotes` (`ZAMROZONA`, `COFNIETA`), plik jest stary (stan `stare` z Diagnostyki: ponad 3 h bez udanego pobrania w dzień roboczy) albo pobranie odrzucone (`accessDenied`). Wtedy:

- **nowy alarm się nie zapala** i **stan nie wraca do gotowości** (stara cena nie jest dowodem ani na przekroczenie, ani na powrót): stan pozycji jest zamrożony do czasu świeżej wartości;
- **baner już pokazany zostaje**, ale cena jest żółta z datą `Z dd.mm`, tak jak na pasku (`c6_baner_stare.png`); przy 6 godzinach liczy się czas od wywołania;
- strona pokazuje przy pozycji "DANE STARE: wstrzymany" (żółta cena z datą), a w Diagnostyce wiersz "Alarmy cen: wstrzymane N pozycji (stare dane)".
To zgadza się z regułą projektu: stara wartość jest pokazywana jako stara, nie ukrywana i nie traktowana jak świeża. Przy świętach (rynek zamknięty) wartość jest prawdziwa, ale niezmieniona, więc zdarzenie na zboczu nie powtarza się.

## Architektura, pamięć i zapis

- **NVS:** jeden blob `alarmy`: nagłówek 4 B (wersja, liczba, 2 B zapasu) + wpisy po **10 B** (id pozycji 1 B, flagi 1 B: czy jest próg górny i dolny, próg górny `float` 4 B, próg dolny `float` 4 B) + CRC16 2 B. Czyli **8 B progów na pozycję plus 2 B klucza i flag**, najwyżej 20 pozycji: **206 B**, we flashu 7 wpisów NVS po 32 B (224 B). Zapis tylko po "Zapisz progi na tablicy" (jeden zapis, nigdy w trakcie edycji). `float` ma 24 bity mantysy: ceny rzędu 100000 mają rozdzielczość 0,008, a kursy walut rzędu 4 mają 5e-7, więc nie traci się znaczących miejsc.
- **Id pozycji:** indeks w stałej tabeli nazw pozycji paska w rdzeniu (`kAlarmNames[]`, nowe nazwy tylko na końcu, jak tabela `screen_choice`), bo nazwy w `dane.json` mogą się zmienić; test pilnuje zgodności tabeli rdzenia i strony. Pozycja z nazwą spoza tabeli nie ma alarmu.
- **RAM:** stan alarmów (2 bity stanu + chwila wywołania 8 B na pozycję) = ok. 200 B stałego obiektu, bez alokacji. **Nowe bufory w PSRAM: żadne.** **Koszt pamięci wewnętrznej: ok. 0** (stały stan, brak alokacji w pętli i w poleceniach).
- **Rysowanie:** baner to kilkanaście wywołań `drawText` w wierszach 53-63 po narysowaniu ekranu (zastępuje `drawTicker`); bez nowych buforów.

## Protokół

| Polecenie / trasa | Parametry | Skutek |
|---|---|---|
| `GET /api/alarmy` | | lista progów (do 20 x ok. 40 B = 800 B) i stany; pobierana po rozwinięciu sekcji, nie co zapytanie o stan |
| `POST /api/polecenie?c=alarm` | `n` id pozycji, `g` próg górny, `d` próg dolny (puste: brak), `zap=1` | ustawia próg w pamięci; `zap=1` zapisuje blob do NVS; 400 przy `d >= g`, progu <= 0 albo poza tabelą |
| `c=alarmkasuj` | `n` | skasuj wywołany alarm (stan wyciszony) |
| `c=alarmusun` | `n` | usuń oba progi pozycji |

Liczby w adresie to tekst dziesiętny z kropką (np. `g=100000`, `d=4.2`), parsowanie bez alokacji i bez `locale` (przecinek strona zamienia na kropkę). Te same bramki co inne polecenia (PIN, ciasteczko, Origin), te same limity zapytań.

## Wpływ na `/api/stan` (limit 20 KB, zapas co najmniej 2 KB)

W stanie tylko **wywołane** alarmy: `alarmy: [{"n":11,"k":1,"od":"14:05","st":0}]` (ok. 25 B na alarm, najwyżej 20 = **ok. 500 B** w najgorszym przypadku) i liczba pozycji z progami. Progi pobiera osobne `GET /api/alarmy`. Test przy kodzie: najgorszy stan z 20 wywołanymi alarmami mieści się w buforze 20 480 B z zapasem co najmniej **2048 B** (razem z polami C5 i C2). Aktualnego rozmiaru najgorszego stanu **nie mierzyłem**.

## Testy (do napisania przy kodzie)

1. `tests/test_alarmy.cpp`: zbocze i próg (górny i dolny, równość), histereza (cena krążąca ±0,4% przez 100 plików daje 1 alarm; cofnięcie o 0,5% uzbraja), próg już przekroczony przy ustawieniu (bez alarmu), niewiarygodne dane (`delayed`, `seriesNotes`, plik stary, `accessDenied`: brak alarmu, brak uzbrojenia, baner zostaje z żółtą ceną), kasowanie ręczne i po 6 h, restart (progi tak, stany nie), 20 pozycji, nazwy spoza tabeli, CRC i uszkodzony blob (brak progów, nie zawieszenie), liczby `float`.
2. Golden: 4 wzorce baneru (górny, dolny, dwa, stary) z `tools/podglad`; ekran Notowania bez alarmów bez zmian co do diody.
3. **Test 500 poleceń netto 0** (`alarm`, `alarmkasuj`, `alarmusun`, błędne wejścia, 100 kolejnych plików z danymi): netto 0 B, 0 alokacji małych w pętli, żywe alokacje bez zmian.
4. `tests/pilot_js`: zgodność tabeli nazw z rdzeniem, walidacja `d < g`, wykrycie "już po przekroczeniu", przecinek jako kropka.
5. Sprzęt: przy prawdziwych danych sprawdzić jeden alarm w obie strony i kontrolę starych danych w weekend; pamięć wewnętrzna przed i po (różnica 0 KB).

## Pytania do właściciela (z REKOMENDACJĄ, przyjęte w `docs/decyzje_bez_pytania.md`)

1. Wyzwalanie na zboczu (nie na poziomie), ustawienie progu już przekroczonego nie zapala alarmu? **Tak.**
2. Histereza 0,5% progu? **Tak** (do zmiany po tygodniu obserwacji).
3. Baner tylko na ekranie Notowania, zamiast paska, bez migania i dźwięku? **Tak.**
4. Znikanie po cofnięciu ceny, po 6 h albo ręcznie? **Tak.**
5. Stare dane: bez nowych alarmów, baner zostaje z żółtą ceną i datą? **Tak.**
6. Po restarcie progi zostają, stany alarmów nie? **Tak.**
7. Do 20 pozycji, dwa progi na pozycję? **Tak.**
8. Kolory baneru żółty (górny) i pomarańcz (dolny), kierunek też kształtem i słowem? **Tak.**

## Niesprawdzone

- Wszystko po stronie tablicy: nic nie zaprogramowano ani nie uruchomiono. Wygląd baneru na prawdziwym panelu (kontrast pasma `#241800` przy małej jasności, czytelność F3 `PROG 100000`) nie oceniony.
- Histereza 0,5% i szóstka godzin to propozycje bez danych historycznych o zmienności; brak pomiaru, jak często cena krąży wokół progu.
- Zachowanie przy świętach i zamkniętych rynkach opisano z reguł świeżości, nie sprawdzono na żywych danych.
- Rozmiar najgorszego stanu `/api/stan` po dodaniu pól: ocena.
- Makieta oglądana w Edge (headless, ramka 390 px); iPhone z Safari niesprawdzony.
