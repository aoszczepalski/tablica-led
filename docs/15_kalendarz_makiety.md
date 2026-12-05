# Ekran KALENDARZ: makiety do akceptacji (grudzien 2026)

**Stan 5.12.2026: makiety zaakceptowane (runda 4), rdzen C++ ekranu, golden, symulator i wiersze pilota zaprogramowane (opis: sekcja "Ekran KALENDARZ" w `docs/01_ekrany.md`, format pliku: `docs/03_dane.md`). Na sprzecie nieuruchomione, tablica jeszcze nie pobiera `kalendarz.json`.** Skrypt: `python tools/podglad/kalendarz_makieta.py` (rysuje `tools/podglad/makieta_kalendarz.js` czcionkami z `core.js`, obraz z diodami jak heat, skala 6). Lista zdarzen ze zrodlami i statusem: `mock/kalendarz_2026-12.yaml` (strefy zoneinfo, czas polski liczy kod).

## Pliki (`docs/img/`)

| Plik | Co pokazuje |
|---|---|
| `kalendarz_dzien.png` | DZIEN, SR 9.12 13:22:40: dzis KR PKB i FOMC, osobny wiersz JUTRO (bursztyn z kreska), US CPI, odliczenie w naglowku |
| `kalendarz_dzien_odliczanie.png` | CZ 10.12 12:15: "CPI ZA 2H 15M" |
| `kalendarz_dzien_miganie_a.png`, `_b.png` | minuta publikacji 14:30: wiersz miga co sekunde |
| `kalendarz_dzien_po_publikacji.png` | stan po publikacji, PT 4.12 15:00: NFP z WYN i strzalka (wartosci przykladowe) |
| `kalendarz_dzien_strona1.png`, `_strona2.png` | CZ 17.12, 6 zdarzen, 4 na strone: 1/2 i 2/2 co 6 s |
| `kalendarz_tydzien.png`, `_tydzien_17_a/_b.png`, `_tydzien_swieta.png` | TYDZIEN, w tym przelaczanie w kolumnie (17.12 ma 3 zdarzenia) i swieta |
| `kalendarz_miesiac.png`, `_b.png`, `_c.png` | MIESIAC: trzy kolejne fazy przelaczania |

## Kolory (po uwagach wlasciciela z 5.12.2026)

- Wzrost zielony `#39ff6a`, spadek czerwony `#ff3b2f`, zawsze ze znakiem i strzalka wzgledem POP.
- Cieply bez `#b09a7a`: POP, data, licznik stron, dni tygodnia, etykiety drugorzedne (etykiety miesiaca o waznosci 1 i 2). Ciemny bez `#6e6250`: przeszlosc, placeholdery (`--:--`, `??:??`, `B/D`), puste slupki waznosci. Ciemny bez jest wyraznie brazowy, odroznia sie od niebieskich godzin (sprawdzone wzrokowo na PNG). Czystej szarosci nie ma nigdzie; separator poziomy to ciemny bez `#2a241a`.
- Etykiety zdarzen i wypelnione slupki biale `#e6e6e6`, godziny niebieskie `#5ab4ff`, sekundy zegara `#3a7fc0`, odliczenie zolte `#ffc400`, JUTRO i dni bez sesji (ZAM, 1/2) bursztyn `#ffb000`.

## Uklad

- Naglowek jak na innych ekranach: z lewej "KALENDARZ" F5 niebieski i widok F3 (DZIEN, TYDZIEN, MIESIAC) w bezu, z prawej zegar z sekundami. Druga linia (y8): data z lewej, licznik stron ("1/2") obok niej, odliczenie do najblizszego zdarzenia waznosci 3 z prawej (zolte).
- DZIEN: 4 zdarzenia na strone (strony co 6 s). Wiersz JUTRO (bursztyn z kreska do konca linii) przed pierwszym zdarzeniem jutra na stronie. Naglowki POP i WYN w drugiej linii z prawej. Odliczenie do najblizszego zdarzenia waznosci 3 stoi w kolumnie WYN tego zdarzenia zamiast "--:--" (zolte, krotko: "ZA 19M", "2H15M", "1D3H"); gdy to zdarzenie nie jest na biezacej stronie, odliczenie wraca do drugiej linii. Banki: "POP>WYN", np. "4.00>ZA 19M", "4.00>--:--" przed publikacja.
- Wiersz bez godziny (np. BoJ 17.12): w kolumnie godziny "-".
- TYDZIEN: odliczenie zostaje w drugiej linii. Siatka przesunieta o 5 diod w dol, dwa zdarzenia na kolumne (flaga, waznosc, etykieta do 5 znakow, godzina; skroty tygodnia: "CPI M", "WIG20", "WYG.", "SPRZ."), licznik kolumny u dolu. Gielda: etykieta GPW albo NYSE bursztyn, pod nia CALY (zamknieta) albo godzina zamkniecia 19:00 (skrocona).
- MIESIAC: odliczenie w drugiej linii. Siatka przesunieta o 5 diod w dol, etykieta 3 litery tylko z listy: CPI, PKB, FED, NFP, EBC, BOE, BOJ, PCE, PPI (kraj rozroznia widok dnia; BOK, RPP i HCP sa na liscie, ale w grudniu 2026 nie ma ich w makiecie). Poza lista zostaly trzy etykiety, do decyzji wlasciciela: RET (sprzedaz detaliczna, z pierwszej listy), W20 (rewizja WIG20) i WYG (wygasanie kontraktow 18.12); wiec nazwa "KPI" zniknela (Korea CPI to CPI). Dni bez sesji bursztyn: kod gieldy GPW albo NYS; skrocona sesja NYSE 24.12 to "1/2" (gielde pokazuje widok dnia: "NYSE 1/2"). 24.12: GPW zamknieta i NYSE skrocona (dwie fazy), 25.12: NYS i GPW zamkniete (dwie fazy), 31.12: tylko GPW zamknieta, NYSE otwarta (sprawdzone w `exchange_calendars`, XNYS zamkniete tylko 25.12, XWAR 24, 25, 31.12).
- BoJ: etykieta "BOJ" bez "1/2". 17.12 (pierwszy dzien posiedzenia) wiersz bez godziny i bez wartosci, z napisem POSIEDZENIE; godzina "DZIEN" tylko 18.12 (decyzja).
- Waznosc: BoE, BoJ = 3; CPI i PKB UK, Japonii, Korei = 2. "CALY" = zamkniete caly dzien.
- CPI US 10.12: glowny wiersz r/r (waznosc 3) z POP "B/D*", drugi wiersz "CPI M/M" (waznosc 2) z POP (wartosc przykladowa).

## POP i przypis do CPI r/r

**Wartosci w obrazach w repo sa PRZYKLADOWE (wymyslone).** Plik `tools/podglad/kalendarz_przyklad_wartosci.json` (jedyny dozwolony w repo); skrypt domyslnie (`--przyklad`) bierze z niego POP i WYN, a flaga `--wartosci plik.json` pozwala wyrenderowac prawdziwe wartosci poza repo. Docelowo POP to ostatnia opublikowana wartosc przed zdarzeniem, z FRED (PPI, sprzedaz detaliczna, PCE r/r, PKB US i NFP: serie FRED; decyzje banków centralnych (Fed, EBC, BoE, BoJ, RPP): POP to stopa sprzed decyzji z mechanizmu stop tablicy, a WYN z komunikatu banku albo z tego mechanizmu, FRED tylko jako kontrola wsteczna, patrz docs/03_dane.md, sekcja "Decyzje banków w kalendarzu"). PKB US 23.12 to trzeci szacunek, wiec POP to ostatni odczyt tego samego kwartalu. Zadnych konkretnych liczb nie trzymamy w repo (publiczne).

**Przypis do "B/D*" przy CPI US r/r (tylko wydanie z 10.12.2026).** r/r za listopad da sie policzyc, bo baza (listopad 2025) istnieje. Nie ma natomiast POP, czyli r/r za pazdziernik: BLS nie zebral danych za pazdziernik 2025 (przerwa w finansowaniu rzadu), wiec nie ma bazy rocznej i nie publikuje 12-miesiecznych zmian za pazdziernik 2026. Dlatego POP = B/D, bez strzalki po publikacji, a ostatniego dostepnego r/r (wrzesien) nie podstawiamy. Dodatkowy wiersz CPI M/M ma pelny POP (pazdziernik m/m) i strzalke.

## Daty i godziny: stan potwierdzenia (szczegoly w yaml)

Potwierdzone w oficjalnych zrodlach: NFP 4.12 8:30 ET (BLS), PPI 15.12 8:30 ET (BLS), US CPI 10.12 8:30 ET (BLS), sprzedaz detaliczna 16.12, Japonia PKB 8.12 08:50 JST, Japonia CPI 18.12 08:30 JST, UK PKB 22.12 07:00, FOMC 8-9.12 (data), EBC 16-17.12 (data), BoE 17.12 (data), BoJ 17-18.12 (decyzja 18.12), rewizja WIG20 po sesji 18.12, NYSE 24.12 do 19:00 PL i 25.12 zamknieta.

Data oficjalna, godzina nie:
- FOMC 9.12: Fed podaje oficjalnie 14:00 ET dla komunikatu z 16.09.2026, dla grudnia strona godziny nie podaje. Przyjete 20:00 PL.
- EBC: strona ECB nie podaje godziny; przyjete zwyczajowo 14:15 PL.
- BoE: godzina niepotwierdzona; przyjete zwyczajowo 13:00 PL (12:00 UK).
- BoJ: brak stalej godziny; w tablicy napis DZIEN. Zwyczajowa konferencja ok. 15:30 JST, niepotwierdzona, nie uzyta.
- UK CPI 16.12 08:00 PL (07:00 UK wg polityki ONS), PCE i PKB US 23.12 14:30 PL (8:30 ET zwyczajowo), Korea CPI 2.12 (godziny brak).
- KR PKB 9.12 00:00 PL (08:00 KST wg kalendarza BoK z raportu F, odczytu nie ponawialem).

Niepotwierdzone w oficjalnych zrodlach: GPW zamknieta 24, 25 i 31.12 (tylko `exchange_calendars` w repo), RPP 1-2.12 i NBP KONF 3.12 (zrodlo wtorne; strony NBP nie ruszalem; oba juz minely), PL CPI flash 30.12 (w makiecie przyklad z gwiazdka, strona dzienna GUS nie pokazuje publikacji krajowych, szybki szacunek jest w rocznym PDF).

Uzupelnienia z 5.12.2026 (zgoda wlasciciela na pobranie publicznych kalendarzy do katalogu tymczasowego, nic z nich nie uruchamiane, pliki poza repo):
- Roczny PDF GUS (`stat.gov.pl/kalendarz-roczny/?pdf=1`): w grudniu ma tylko publikacje do 3.12.2026, wiec grudniowych dat krajowych (PL CPI flash, place, PKB) tam nie ma. Znalezione i juz minione: wstepny szacunek PKB Q3 30.11, place za pazdziernik 23.11. PL CPI flash 30.12 w makiecie zostaje przykladem z gwiazdka.
- Eurostat ICS: strona pokazuje tylko generator linku (kalendarz ladowany skryptem), pliku ICS nie dalo sie pobrac. PKB i zatrudnienie EZ Q3: 7.12.2026 wg komunikatu Eurostatu z 30.10 (z wyszukiwarki; godzina nieznana). Bezrobocie EZ: data nieznana.
- Kalendarz ECB (oficjalny): HICP flash za listopad 1.12 (minal), ostateczny odczyt za listopad 17.12 (dodany do yaml, waznosc 1, w makiecie go nie ma), flash za grudzien 6.01.2027 (godziny w kalendarzu ECB 15:00 i 12:00 sa bledne, patrz nizej: 11:00 CET). W grudniu 2026 flasha HICP wiec nie ma.

W yaml wciaz `data: null` (8 pozycji, uzupelniamy po publikacji terminow, wyniki spolek w styczniu): bezrobocie EZ, PKB PL, place PL, protokol FOMC, BoK, wyniki M7 i BRK, wyniki PKO, PKN, ALE, odciecia dywidend WIG20. **Przypomnienie w Diagnostyce pilota (zrobione: pole `bez_daty` w `kalendarz.json`, wiersz "Kalendarz" w sekcji Diagnostyka):** sekcja Diagnostyka ma pokazywac liste pozycji YAML bez daty, na najblizsze 30 dni (z etykieta i krajem), zeby bylo widac, co trzeba uzupelnic.

Wygasanie kontraktow: status `regula` (data z reguly specyfikacji kontraktow GPW: trzeci piatek miesiaca wygasniecia). Piatki grudnia 2026 to 4, 11, 18, 25, wiec trzeci to 18.12 (sprawdzone). Pokazane w makietach (dzien, tydzien, miesiac). Zrodla specyfikacji w tej sesji nie czytalem, regule podal wlasciciel.

## Godziny: poprawki z 5.12.2026 i statusy

Nowe pole yaml `godzina_status`: `potwierdzona` (wpis oficjalnego zrodla), `zwyczajowa` (zwyczaj instytucji, bez wpisu na dzien), `brak`. Poprawione na polecenie wlasciciela:
- HICP flash i ostateczny (Eurostat): 11:00 CET (komunikat Eurostatu 09:00Z), nie 15:00 i 12:00 jak w kalendarzu ECB. Dotyczy: flash za listopad 1.12, ostateczny za listopad 17.12, flash za grudzien 6.01.2027. Status godziny: zwyczajowa (wg wlasciciela, nie sprawdzone w tej sesji).
- PKB i zatrudnienie EZ Q3 7.12 oraz bezrobocie EZ: 11:00 CET zwyczajowo.
- PL CPI flash: 09:30 (strona GUS: opracowania sygnalne od 18.03.2026 o 09:30), data 30.12 nadal przykladowa.
Przejrzane i bez zmian: US (BLS, Census 8:30 ET potwierdzone; BEA 8:30 ET zwyczajowa), FOMC 14:00 ET (potwierdzona tylko dla 16.09.2026), BoE 12:00 UK i EBC 14:15 CET (zwyczajowe), UK CPI i PKB 07:00 UK (zwyczajowa, polityka ONS), Japonia PKB 08:50 i CPI 08:30 JST (potwierdzone), Korea PKB 08:00 KST (kalendarz BoK z raportu F), NYSE 13:00 ET 24.12 (potwierdzona). Strefy zoneinfo: America/New_York, Europe/London, Europe/Berlin (CET), Asia/Tokyo, Asia/Seoul, Europe/Warsaw; przesuniecie czasu (DST) liczy kod, w grudniu zadne z tych dni nie przypada na zmiane czasu.

## Co sie nie miesci i kompromisy

- F3 mieści w wierszu etykiete do ok. 9 znakow; "CPI M/M" i "REW.WIG20" zajmuja miejsce POP, ktore przy pustym POP jest wolne.
- Z wierszem JUTRO strona ma 5 wierszy tekstu (61 z 64 diod), czyli 4 zdarzenia, tak jak chcial wlasciciel.
- Trzeciej strony ("3/3") w grudniu nie ma: najwiecej jest 6 zdarzen (2 strony), format licznika ten sam.
- Ciemny bez na czarnym przy 6 bitach i P5 moze byc slaby: ocena na sprzecie.

## Do decyzji

1. Czy zostaja oba wiersze CPI (r/r z B/D*, M/M z POP).
2. Czy zwyczajowe godziny EBC 14:15 i BoE 13:00 zostaja bez gwiazdki.
3. Daty PL i EZ, ktorych nie ma w PDF GUS ani w kalendarzu Eurostatu (null w yaml): czy wpisac recznie, gdy GUS dopisze grudzien.
4. Rozroznienie CPI i PKB roznych krajow w widoku miesiaca (te same trzy litery).

## Decyzje wlasciciela po rundzie 4 (5.12.2026)

- Etykiety spoza pierwotnej listy zaakceptowane: **RET** (sprzedaz detaliczna), **W20** (rewizja WIG20), **WYG** (wygasanie kontraktow). Pelna lista etykiet miesiaca: CPI, PKB, FED, NFP, EBC, BOE, BOJ, BOK, RPP, PCE, PPI, HCP, RET, W20, WYG.
- Eurostat (HICP flash i ostateczny): godzina 11:00 CET, `godzina_status: potwierdzona` na podstawie badania wlasciciela (znacznik publikacji 09:00Z). Uwaga: w pobranym tekscie stron produktow Eurostatu (np. `2-01092026-ap`, `2-01122026-ap`) godziny nie ma, tylko data; zrodlo godziny to badanie wlasciciela, nie ta strona.
- PKB strefy euro 7.12.2026 to trzeci odczyt Q3 z zatrudnieniem (pierwszy szybki szacunek byl 13.11.2026); godzina 11:00 CET zwyczajowa. Bezrobocie EZ: ostatnia publikacja 2.12.2026, nastepnej daty nie ma w dostepnych zrodlach.
- Wolumen w XLS GPW: test na wierszu PZU przy wdrozeniu. Pomiar godziny publikacji archiwum GPW: poniedzialek 7.12.2026 od 17:05.

## Rdzen: co zrobiono i co zostaje (5.12.2026)

- Zrobione: `core/calendar_data` (czytanie `kalendarz.json`), `core/screens/calendar_screen` (trzy widoki), znaki F3 `>` `?` `*` w czcionkach rdzenia, konwerter YAML na JSON (`pipeline/kalendarz.py`), `mock/kalendarz.json`, symulator (ekran "Kalendarz" i wybor widoku), wiersze KALENDARZ w pilocie (dostepne po wczytaniu pliku), wiersz "Kalendarz" w Diagnostyce, 14 wzorcow golden zgodnych z makietami co do diody. Pole `godzina_status` jest w pliku, ale ekran go nie uzywa (godziny zwyczajowe bez gwiazdki, decyzja 5.12).
- Rozszerzenia YAML (tylko to, co makiety wymagaly): `pop`, `opis`, `godzina_tekst`, `gwiazdka`, `etykieta_tydzien`, `etykieta_miesiac`.
- Etykieta miesiaca konferencji NBP (3.12) nie istnieje na liscie, wiec jest pusta: wpis jest w widoku dnia i tygodnia, w siatce miesiaca go nie ma. Do decyzji, czy dopisac etykiete.
- Zostaje (osobne zadania): pipeline pobierajacy (BLS iCal, BEA, Eurostat, FRED), publikacja pliku, pobieranie w firmware, odswiezanie WYN po publikacji.

