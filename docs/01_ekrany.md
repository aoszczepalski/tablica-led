# 01. Ekrany (wersja zatwierdzona 29.11.2026)

Wzorzec prawdy to makiety w `design/finalna/`. Każda jest rysowana dioda po diodzie prawdziwymi czcionkami bitmapowymi, więc to, co jest w makiecie, ma być 1:1 na tablicy. Logika rysowania jest w JS na dole każdego pliku (`renderVals()`), ten sam kod rozbity na pliki jest w `design/finalna/zrodla_js/`. Rdzeń C++ ma dawać **identyczne piksele** (testy golden, patrz `04_symulator.md`).

Układ współrzędnych: x 0-127 od lewej, y 0-63 od góry. Czcionki: **F5** 5x7 (zmienna szerokość, odstęp 1), **F3** 3x5 (odstęp 1). Definicje glifów, flag 7x5 (38 krajów OECD + strefa euro) i ikon są w `zrodla_js/core.js` (obiekty `F5`, `F3`, `FLAGS`, `ICONS`). Napisy bez polskich znaków.

Kolory bazowe (sRGB, przed korekcją gamma panelu):

| Nazwa | Hex | Użycie |
|---|---|---|
| BLUE | `#5ab4ff` | zegary, nazwy w pasku |
| WHITE | `#e6e6e6` | wartości |
| AMBER | `#ffb000` | stopy procentowe, nazwy miast |
| GREEN | `#39ff6a` | wzrost, otwarte, dobre |
| RED | `#ff3b2f` | spadek, zamknięte, złe |
| YEL | `#ffc400` | ostrzeżenie, stare dane, fazy przejściowe |
| ORG | `#ff9f43` | zachód, "średnio słabe" |
| GRAY | `#7a7a7a` | etykiety |
| SEP | `#262626` | linie podziału |
| GOLD | `#ffd23f` | ATH, Słońce |

## Plan doby (`F0_Plan.dc.html`)

Czas Warszawy, wszystko konfigurowalne w panelu ustawień.

| Pora | Co |
|---|---|
| 07:00-22:00 | **Ekran dzienny** (notowania). O każdej :00 i :30 **mapa świata na 2 min**, potem powrót |
| 22:00-22:30 | **Księżyc i niebo** |
| 22:30-07:00 | cykl 40 min w kółko: **Układ Słoneczny 5 min, mapa 15 min, Księżyc 5 min, mapa 15 min** |

Od 1.12 do 6.01 w dziennych okienkach (:00 i :30, 2 min) zamiast mapy jest **ekran świąteczny F5** (decyzja właściciela, 30.11.2026). Noc bez zmian, bez F5.

Jasność: dzień 100% ustawionego limitu, noc ok. 25% (konfigurowalne). Przejścia między ekranami: krótkie wygaszenie albo zwykłe przełączenie (do decyzji w symulatorze, bez fajerwerków).

## F1. Ekran dzienny 7-22 (`F1_Dzien.dc.html`)

```
y0   15:42  GPW ■ NOTOWANIA            (ikona) -3°  ▪  <- kropka błędu danych w (126,0)
y8   ──────────────────────────────────────────────
y10  n/18          STOPA       10Y        ZM. 1M
y17  [PL] PL ▪  4.00 -     5.21 ▼     -0.18
y26  [US] US ▪  3.75 ▼     4.12 ▲     +0.06
y35  [xx] xx ▪  ...                          <- para zmienna 1
y44  [yy] yy ▪  ...                          <- para zmienna 2
y52  ──────────────────────────────────────────────
y55  SPX 6812 +0.31% ★ATH · NASDAQ 23950 +0.52% ATH -4.2% · ...   (przewijany)
```

Rząd górny:
- Zegar F5 BLUE w (0,0). W fazie `NOTOWANIA` (i tylko wtedy) działa **sekundnik z paskiem minuty**, wariant C wybrany przez właściciela 2026-11-29 (szczegóły w podrozdziale niżej).
- Podczas `NOTOWANIA` zmienia się układ rzędu: bez napisu "GPW", zegar `HH:MM`, zaraz za nim sekundy, potem kropka fazy i nazwa fazy (rozmieszczenie w podrozdziale "Sekundnik" niżej).
- "GPW" F3 GRAY w (33,1), kropka fazy 3x3 w (47,2), nazwa fazy F3 od x52, kolor jak kropka:
  - 08:30-09:00 `PRZED OTW.` żółty
  - 09:00-16:50 `NOTOWANIA` zielony
  - 16:50-17:00 `PRZED ZAMK.` żółty
  - 17:00-17:05 `DOGRYWKA` żółty
  - poza tym i w dni wolne `ZAMKNIETA` czerwony
  - Godziny faz GPW **zweryfikować** z aktualnym harmonogramem GPW i brać z kalendarza w `dane.json`, nie wpisywać na sztywno.
- Temperatura na dworze F5 WHITE wyrównana do prawej krawędzi x123, ikona pogody (sun/cloud/part/rain/snow/moon) 9 px na lewo od liczby.
- Kropka błędu danych 2x2 w (126,0): brak = wszystko świeże, żółta = dane stare, czerwona = źródło padło (szczegóły niżej).

### Sekundnik i pasek minuty (tylko `NOTOWANIA`, wariant C, zatwierdzony)

Wzorzec: `design/finalna/F1_Dzien.dc.html`, kod `zrodla_js/dzien.js` (blok `V === 'C'`). Poza `NOTOWANIA` ekran wygląda jak wyżej i nic nie tyka.
- Zegar `HH:MM` F5 BLUE w (0,0), jak zawsze. Szerokość `w1` = szerokość tekstu `HH:MM` + 1 diody odstępu.
- Sekundy `:SS` F3 w (w1, 2) (dół znaków na linii dołu zegara), kolor BLUE przyciemniony do 62%.
- Kropka fazy 3x3 w (w1 + szerokość `:00` F3 + 5, 2), nazwa fazy F3 (`NOTOWANIA`, zielone) 5 diod na prawo od kropki, y1. Bez napisu "GPW".
- **Pasek minuty w y8** (zamiast zwykłej linii `SEP`), 128 diod = 60 s:
  - `pos = (ss + ms/1000) / 60 * 128`, `i0 = floor(pos)`, `fr = pos - i0`;
  - diody `i < i0`: BLUE przyciemniony do 28%; reszta: `SEP`;
  - główka: dioda `i0` = `#9fdcff` jasność `1 - 0.35*fr`; dioda `i0+1` = `#9fdcff` jasność `0.65*fr`; dioda `i0-1` = `#9fdcff` jasność 45%;
  - na pełnej minucie pasek zaczyna od nowa (bez efektów).
- Odświeżanie: ekran w tej fazie przerysowywany co 33-50 ms (cel 20-30 klatek/s), tylko wiersze y0-y8, reszta ekranu jak dotąd. Poza `NOTOWANIA` powrót do odświeżania co minutę.
- Cyfry sekund **o stałej szerokości** (monospace, np. każda cyfra 3 diody + 1 odstępu), żeby napis nie drgał przy zmianie cyfr.
- Czas z NTP, sekundy i milisekundy z tego samego zegara co zegar `HH:MM` (jeden `now`), żeby pasek i sekundy się nie rozjeżdżały.
- Test golden: zamrozić czas z sekundami i milisekundami (np. `2026-12-01T14:42:27.400Z`) i porównać z `design/finalna/podglad/dzien_1542.png`. Odrzucone pomysły A (same sekundy) i B (sekundy + ms cyframi) są w `design/archiwum/` tylko do wglądu.

Tabela (separator `SEP` w y8 i y52; w y8 w fazie `NOTOWANIA` pasek minuty):
- Nagłówki F3 GRAY w y10: `STOPA` prawa krawędź 53, `10Y` prawa 87, `ZM. 1M` prawa 127. Licznik pary `n/18` F3 `#3a3a3a` w (0,10).
- Wiersze w y = 17 + 9·i, **zawsze PL i US**, potem 2 kraje z rotacji:
  - flaga 7x5 w (0, y+1), kod kraju F5 WHITE od x9,
  - **kropka giełdy 2x3 w (22, y+2): zielona = główna giełda kraju ma teraz sesję, czerwona = zamknięta** (z kalendarza sesji, uwzględnia święta i przerwy, np. Tokio w południe),
  - stopa banku centralnego F5 AMBER, prawa krawędź 53, strzałka zmiany stopy (5x3) w (55, y+2),
  - rentowność 10Y F5 WHITE, prawa krawędź 87, strzałka zmiany 1M w (89, y+2),
  - zmiana 1M F5 ze znakiem, prawa krawędź 127, zielona gdy > 0, czerwona gdy < 0, szara gdy 0.
- **Rentowność opóźniona** (ma więcej niż 2 dni robocze: liczone są dni od poniedziałku do piątku po dacie wartości aż do dzisiaj włącznie, czas Warszawy, świąt tablica nie zna; więc dane z czwartku są białe jeszcze w poniedziałek, z piątku we wtorek; próg ustawia `kFreshYieldMaxBusinessDays` w `core/screens/day_screen.h`, po zmianie `python tools/golden/generuj.py`): wartość 10Y na żółto, w miejscu strzałki data odczytu `dd.mm` F3 na żółto od x90, zmiana 1M małą czcionką F3 przy prawej 127 w zwykłych kolorach. Dotyczy też PL i US.
- **Kraje bez dziennego benchmarku** (EE, LV, LT, LU, CR; w danych `bez_benchmarku`): wartość miesięczna na żółto, data F3 od x90, w kolumnie zmiany `MIES.` F3 na żółto (zamiast zmiany).
- Stopy banków centralnych nie mają oznaczenia opóźnienia.
  - Strzałki: w górę zielona, w dół czerwona, płasko szara kreska `#4a4a4a` (próg 0,004).
- Brak 10Y dla kraju (np. Estonia nie ma benchmarku): `B/D` F3 GRAY przy prawej 87 i `BRAK 10Y` F3 `#4a4a4a` przy prawej 127.
- Rotacja: 36 krajów bez PL i US, wszystkie zostają, kolejność bazowa jak w `dzien.js` (`DE GB JP FR IT ES NL CH SE NO DK FI AT BE IE PT GR CZ HU SK SI EE LV LT LU CA MX CL CO CR AU NZ KR IL TR IS`).
  - Kraj z bieżącą dzienną wartością pojawia się w jednym obiegu **3 razy**, opóźniony, miesięczny albo bez danych **raz**. Proporcję ustawia stała `kFreshRotationWeight` w `core/screens/day_screen.h` (po zmianie: `python tools/golden/generuj.py`, bo zmieniają się wzorce).
  - Powtórki są rozłożone równomiernie (płynna rotacja ważona). Gdy wszystkie kraje są świeże albo wszystkie opóźnione, idą po prostu po kolei, jak w makiecie.
  - Pary po dwa miejsca z tak ułożonej listy; ten sam kraj nie stoi w obu wierszach. Licznik `n/N` pokazuje liczbę par w obiegu (przy kilkunastu świeżych krajach ok. 35 zamiast 18).
  - Indeks pary = `(dzień_roku * 15 + (godzina - 7)) mod N`: zmiana co pełną godzinę, każdy dzień zaczyna tam, gdzie skończył poprzedni. Gdy w ciągu dnia dane zmienią, kto jest świeży, para może przeskoczyć poza pełną godziną.

Pasek (y55, F5, przewijany w lewo o 1 diodę, ok. 22 diody/s, płynnie, w pętli):
- 13 pozycji: SPX, NASDAQ, BTC, WIG, DAX, STOXX600, NIKKEI, EURUSD, EURPLN, USDPLN, ZLOTO, SREBRO, ROPA.
- Każda: nazwa BLUE, wartość WHITE, zmiana dzienna % (zielona/czerwona/szara), potem:
  - gdy wartość = ATH (najwyższe zamknięcie w historii): złota gwiazdka 3x3 + `ATH` F3 GOLD,
  - inaczej `ATH -x.x%` F3 GRAY (odległość od szczytu, 1 miejsce po przecinku),
  - waluty (EURUSD, EURPLN, USDPLN) bez ATH.
- Separator: kropka `#3a3a3a` i 9 diod odstępu.

Awaria danych (makieta: Tweaks "stan danych"):
- `stare`: kropka żółta, na początku paska `! DANE Z 27.11 18:30, BRAK POLACZENIA` (YEL).
- `awaria`: kropka czerwona, wartość z padniętego źródła na żółto, w kolumnie zmiany `Z 27.11` (data ostatniej dobrej wartości), na początku paska `! BRAK: 10Y PL (STOOQ), POKAZUJE 27.11` (RED).
- Treść komunikatów pochodzi z pola `ostrzezenia` w `dane.json` plus z wieku pliku liczonego przez tablicę (np. > 3 h bez udanego pobrania w dzień roboczy = stare).

## F2. Mapa świata (`F2_Mapa.dc.html`)

Kiedy: w dzień o :00 i :30 na 2 min, w nocy bloki po 15 min.

- Tło: mapa miesiąca `assets/mapy/128x64/day_MM.png` (klimaty, śnieg i lód morski zmienne w roku). Rzut walcowy równoodległościowy, 2,8125° na diodę, środek diody (i+0,5).
- Noc: dla każdej diody wysokość Słońca (deklinacja z dnia roku, punkt podsłoneczny z UTC; wzór w `mapa.js`). Słońce < -6°: piksel z `night.png` (ciemny ląd + światła miast). Od -6° do 0°: zmierzch, kolor dnia przyciemniony o 50% z lekkim niebieskim. Powyżej 0°: dzień.
- Punkt podsłoneczny: kwadrat 3x3 GOLD.
- **ISS**: znacznik 3x3 `#7fe7ff` z białym środkiem, napis `ISS` F3 na czarnym prostokącie obok (po prawej, a przy prawej krawędzi po lewej). Ślad: przeszłe 45 min co 2 min `#1f6f8b`, przyszłe 30 min co 4 min `#174a5c`. W makiecie orbita jest uproszczona, docelowo **SGP4 z TLE** z `dane.json`.
- **Miasta**: 12 kropek (bez napisów na mapie), szare `#8a8a8a`. Dwa aktualnie pokazywane w ramce migają (biały/GOLD co 500 ms).
  - Kolejność od zachodu: HON, LA, NY, RIO, LON, DUB, MALE, BANG, HONG, SEUL, TOK, MELB (Honolulu, Los Angeles, Nowy Jork, Rio de Janeiro, Londyn, Dubaj, Malé, Bangkok, Hongkong, Seul, Tokio, Melbourne).
  - Strefy z regułami czasu letniego (POSIX TZ, np. Melbourne `AEST-10AEDT,M10.1.0,M4.1.0/3`), nie stałe offsety.
- **Ramka zegarów** (czarna `#050505`, w kształcie litery L na Pacyfiku, nie zasłania lądu):
  - górna część: prostokąt (0,29) o szerokości `max(28, secX + textW(":00") + 2)` i wysokości 14 (przy dacie `DD.MM` wychodzi 32 kolumny, nadal tylko Pacyfik), w nim zegar Warszawy F5 BLUE w (1,30), data `DD.MM` F3 `#6a6a6a` w (1,38) i **sekundnik** `:SS` F3 `#3a7fc0` w (secX,38), gdzie `secX = 1 + textW(DD.MM) + 3`. Sekundy rosną co 1 s, cyfry o stałej szerokości, zegar HH:MM bez zmian,
  - dolna część: prostokąt (0,43) 37x13, dwa wiersze miast w y44 i y50: nazwa F3 AMBER od x1, godzina F3 WHITE do prawej krawędzi 36.
  - Miasta idą **parami, od najwcześniejszej lokalnej godziny do najpóźniejszej** (sortowanie po godzinie lokalnej 0-1439 w danej chwili), zmiana pary co 4 s. 12 miast = 6 par, zawsze dwa naraz.
- **Bez animacji startu**: przy każdym pojawieniu się mapy od razu rysujesz stan bieżący (linia nocy, ISS, zegar i miasta na czasie rzeczywistym). Żadnych widocznych przejść na żywo. Zmiana położenia linii nocy między kolejnymi pokazami (co 30 min, ok. 7,5 stopnia, prawie 3 diody) jest widoczna sama z siebie. ISS jest od razu na swoim miejscu. W nocy w trakcie 15-minutowego pokazu linia nocy przesuwa się sama, razem z czasem rzeczywistym.

## F3. Księżyc i niebo (`F3_Niebo.dc.html`)

Kiedy: 22:00-22:30 i po 5 min w nocnym cyklu. Lokalizacja: Warszawa (52,23 N, 21,01 E), po przeprowadzce adres w ustawieniach.

Lewa kolumna:
- **Tarcza Księżyca** środek (16,16), promień 15,5, nadpróbkowanie 4x4 na diodę.
  - Mapa jasności: `assets/ksiezyc/moon96.gray8.bin` (96x96, 8 bit, rzut ortograficzny widoku z Ziemi, północ u góry; wygenerowana z mapy NASA, skrypt w `tools/ksiezyc/`).
  - Pozycje Księżyca i Słońca liczone (formuły w `core.js`: `moonPos`, `sunAlt`, `altOf`). Faza z kąta fazowego, oświetlenie Lommel-Seeliger, kąt jasnego brzegu `chi` i kąt paralaktyczny `q`, więc tarcza jest obrócona tak, jak widać ją z Warszawy (zenit u góry).
  - Przy oświetleniu < 40% ciemna część ma słabe światło Ziemi (szarość 9-39 zależnie od albedo).
  - Kolor jasnej części: ciepła biel (250, 242, 214) × jasność^0,85.
- Pod tarczą (F3, wyśrodkowane na x16): nazwa fazy (`NOW`, `SIERP`, `KWADRA`, `GARB`, `PELNIA`) w y35, procent oświetlenia + `ROSN`/`MAL` w y41.
- y47: najbliższy **wschód lub zachód Księżyca**: gdy Księżyc jest nad horyzontem, pomarańczowa strzałka w dół + godzina zachodu; gdy pod, zielona strzałka w górę + godzina wschodu. Próg wysokości +0,13°.

Prawa kolumna (od x37):
- y0: zegar F5 BLUE w X0=37, zaraz za nim **sekundnik** `:SS` F3 `#3a7fc0` (y2, odstęp 2 px od HH:MM), po prawej temperatura F5 WHITE z ikoną termometru. **Termometr**: od 0° w górę ikona `therm` (czerwona rtęć), poniżej 0° ikona `thermc` (niebieska rtęć, `L`); decyduje zaokrąglona wartość pokazana na ekranie. **Ikona obecnej pogody** 7x7 w (x termometra - 9, 0), czyli tuż przed termometrem. Wybór ikony dla bieżącej minuty (noc): opad > 0,1 mm/h => `snow` (T <= 0,5°) albo `rain`; mgła (T - Td < 1,5 i wilgotność > 90%) => `fog`; zachmurzenie efektywne < 20% => `moon`; < 60% => `npart` (Księżyc z chmurką); w przeciwnym razie `cloud`. Kod pogodowy burzy z Open-Meteo => `storm`. Wzorzec: `F3_Niebo.dc.html`, bitmapy w `zrodla_js/core.js` (`ICONS`: `npart`, `fog`, `storm`, `thermc` są nowe).
  - W `dane.json` opad i kod pogody każdej godziny to pola `opad` i `kod` (`03_dane.md`); burzę rozpoznajemy po kodzie 95 i wyższym.
- Wiersze F3 (etykieta GRAY od x37, wartość do prawej 127) w y9, 16, 23, 30, 37:
  - `CHMURY`: zachmurzenie efektywne % + trzy słupki 2x5 w x104/107/110 (niskie, średnie, wysokie),
  - `WILGOTN.`: % (zielony <= 80, żółty <= 90, czerwony > 90),
  - `PKT ROSY`: punkt rosy °C, przy ryzyku mgły z przedrostkiem `MGLA` (kolor wg zapasu T - Td: zielony >= 3, żółty 1-3, czerwony < 1),
  - `SEEING`: n/5,
  - `PRZEJRZ.`: n/5 (przejrzystość).
- y44: gwiazdka + werdykt F5 (`SWIETNE`, `DOBRE`, `SREDNIE`, `SLABE`, `ZLE`) i `n/10` F3 przy prawej krawędzi.

Dół (separator y52):
- y54: `NOC ASTR.` + przedział nocy astronomicznej (Słońce < -18°).
- y59: `CIEMNE NIEBO` + najdłuższe okno w tej nocy, gdy: noc astronomiczna, zachmurzenie efektywne < 30%, brak mgły, Księżyc pod horyzontem albo oświetlony < 40%. Minimum 30 min. Inaczej `CHMURY`, `KSIEZYC` albo `BRAK` (ORG).
- Prawy dolny róg: **wschód i zachód Słońca nadchodzącego dnia**, strzałka w górę GOLD + godzina w y54, strzałka w dół ORG + godzina w y59 (prawa krawędź 127, próg -0,833°).

Ocena warunków (funkcja `rate()` w `niebo.js`, tę samą logikę implementuje automat danych albo rdzeń):

| Składnik | Reguła |
|---|---|
| Zachmurzenie efektywne | `1 - (1-niskie)(1-0,85·średnie)(1-0,45·wysokie)`; wysokie cirrusy przeszkadzają najmniej |
| Punkty za chmury | < 10% → 5, < 25% → 4, < 45% → 3, < 70% → 2, inaczej 1 |
| Przejrzystość 1-5 | start 5; wilgotność > 90% -2, > 80% -1; wysokie chmury > 30% -1; AOD (aerozole) > 0,5 -2, > 0,25 -1 |
| Seeing 1-5 | wiatr na 250 hPa > 45 m/s → 2, > 35 → 3, > 25 → 4, inaczej 5; porywy > 10 m/s -1; wiatr przy ziemi > 6 m/s -1 |
| Mgła | T - Td < 1,5 °C i wilgotność > 90% |
| Punkty (0-10) | `chmury·1,2 + (przejrz.-1)/4·2 + (seeing-1)/4·2`; zapas rosy < 1,5 °C: -3, < 3 °C: -1,5; przy zachmurzeniu >= 70% albo mgle maksymalnie 2 |
| Werdykt | >= 8,5 ŚWIETNE, >= 7 DOBRE, >= 5 ŚREDNIE, >= 3 SŁABE, inaczej ZŁE |

Księżyc nie obniża werdyktu (świetnie się go wtedy ogląda), za to decyduje o oknie `CIEMNE NIEBO`. Źródła reguł (fora i serwisy astronomiczne): meteoblue (prąd strumieniowy > 35 m/s = zły seeing, chmury w 3 warstwach), Astropolis (punkt rosy blisko temperatury = rosa, styk = mgła), Clear Sky Chart (przejrzystość z pary wodnej, cirrusy). Progi są do strojenia po kilku nocach obserwacji.

## F4. Układ Słoneczny (`F4_Uklad.dc.html`)

Kiedy: po 5 min w nocnym cyklu.

- Nagłówek y0: `VOYAGER 1` F3 GRAY i **odległość Voyagera 1 od Ziemi w km** F3 WHITE do prawej krawędzi, z odstępami co 3 cyfry, odświeżana co sekundę.
  - Docelowo z JPL Horizons (zasięg i prędkość radialna z dane.json, interpolacja liniowa).
  - Model awaryjny z makiety: lot radialny od Słońca w kierunku RA 17h17m, Dec +12,42°, 16,92 km/s, skalibrowany do 1 dnia świetlnego od Ziemi 18.11.2026 10:16:07 UTC (NASA), plus pozycja Ziemi na orbicie. Odległość rośnie raz szybciej, raz wolniej w ciągu roku.
- Słońce w (64,32): rdzeń 5x5 `#ffd23f`, środek `#fff4c0`, poświata pierścieniem `#5a3a00`.
- Orbity jako elipsy (pochylenie widoku: y × 0,46), promienie **nie w skali**: Merkury 8,5, Wenus 13, Ziemia 17,5, Mars 22,5, Jowisz 31, Saturn 40, Uran 49, Neptun 57 (w diodach). Kształt orbity i pozycja z elementów Keplera JPL (tabela 1800-2050, w `uklad.js`), odległość wyświetlana = promień_orbity × r/a, więc widać mimośród Merkurego i Marsa. Orbita Ziemi `#1a2440`, pozostałe `#1e1e28`.
- Planety: 1x1, Jowisz 3x3 z pasem, Saturn 2x2 z pierścieniem, kolory w `uklad.js`. Podpisy F3 dla Ziemi, Jowisza, Saturna, Urana, Neptuna, układane bez nachodzenia (lista pozycji kandydackich).
- y59: `WIDAC:` (skrócone z `DZIS WIDAC:`, żeby zrobić miejsce na zegar) + skróty planet (MER, WEN, MAR, JOW, SAT w ich kolorach), które tej nocy z Warszawy są > 10° nad horyzontem (Merkury > 5°) przy Słońcu < -8°. **Zegar w prawym dolnym rogu**: `HH:MM` F3 `#5ab4ff` + `:SS` F3 `#3a7fc0`, wyrównany do prawej krawędzi (x127), y59, odświeżany co 1 s. Jeśli lista planet jest tak długa, że `:SS` by na nią wchodziło (pozostaje < 2 px odstępu), pokazuj samo `HH:MM`. Przy 4 planetach mieści się pełne `HH:MM:SS`.
  - Dokładny warunek jak w makiecie: sekundy widać, gdy kolumna następnego napisu listy (za ostatnią planetą i odstępem 4) plus 2 i szerokość `HH:MM:SS` mieści się w 128.

## F5. Wersja świąteczna (hobby, w sezonie 1.12-6.01)

**Stan: zaprogramowane 30.11.2026** (`core/screens/xmas_screen`), identyczne z makietą co do diody. Na panelach jeszcze nie widziane. Poniżej opis od właściciela i jego decyzje.

Plik: `design/finalna/F5_Swieta.dc.html`, źródło `zrodla_js/xmas.js`, podglądy `podglad/swieta_*.png`. Ekran w pełnych kolorach, 20 klatek na sekundę (tick 50 ms). Cała grafika jest rysowana z prymitywów (prostokąty, sprite'y znakowe), bez bitmap z zewnątrz. Czas ze wspólnego NTP, strefa Europe/Warsaw.

**Warstwy od tyłu:**
1. Niebo: 8 pasów granatu `#091a52` do `#5a8ccf` z ditheringiem (szachownica) na granicach pasów. 14 gwiazd mrugających sinusem (3 odcienie, jaśniejsze mają krzyżyk). Księżyc: dysk r=8 w (82,27) `#fff6c8`, kratery `#ecd985`, aura r<=10.8 w szachownicy `#4a7fd0`.
2. Daleki wzgórek `#2e5fa6` z konturem `hillY(x)=48+round(1.8 sin(x/9+0.4)+1.2 sin(x/3.1))`, 11 sosenek `#17506a` z białym czubkiem.
3. Domek (x 99-121, y 32-57): dach `#b3121c` z czapą śniegu, ściany w poziome belki `#c9895a/#b8774a`, dwa okna `#ffd45a` z krzyżakiem (losowe lekkie migotanie na `#ffb02e`), drzwi, komin z dymem (4 obłoczki wznoszące się i znoszone w prawo).
4. Śnieg na ziemi: kontur `gY(x)=53+round(1.5 sin(x/7)+sin(x/2.7+1))`, biały brzeg, niżej `#f4f9ff/#e8f1fc/#d9e8fa`, ciepła poświata okien na śniegu.
5. Choinka (środek x=16): 4 piętra (wysokość, szerokość: 6/9, 8/13, 9/17, 10/21 od y=22), światło z prawej (jasna zieleń `#2fd05a` po prawej krawędzi), śnieg na dolnych krawędziach pięter, złota girlanda, 13 lampek (5 kolorów, kolor przesuwa się co 350 ms, część na chwilę gaśnie), 5 bombek 2x2, gwiazda na czubku (pulsuje co 400 ms), pień, trzy prezenty (czerwono-złoty, biało-zielony, niebiesko-czerwony).
6. Mikołaj na saniach, lecą w prawo: sprite sań 26x16 z Mikołajem, workiem, złotą płozą; dwa renifery 12x8 (dwie klatki galopu co 170 ms, bujanie sinusem), złota lina, pierwszy renifer ma świecący nos (miga co 250 ms), za saniami 12 migających iskier (jasny żółty do niebieskiego). Cykl 24 s: przelot 15,5 s od x=-62 do x=134, potem pauza (w trybie eventu cykl 14 s, przelot 9,5 s). Tor: y=17+4 sin(t/1500). Przelot mija księżyc.
7. Spadająca gwiazda co 9 s (0,7 s) w prawej górnej części nieba.
8. Śnieg: 62 płatki przy pogodzie `snieg`, inaczej 30, prędkość 5 do 14 px/s, kołysanie sinusem, 20% płatków "bliskich" z krzyżykiem, znikają przy ziemi.
9. Fajerwerki tylko 31.12 i 1.01: 4 wyrzutnie w różnych kolorach, rakieta, rozbłysk w dwóch kręgach opadający grawitacyjnie.

**Napisy:**
- Lewy górny róg: godzina F5 biała w (2,1), sekundnik `:SS` F3 `#8fc2ff` w y=3, data `DN DD.MM` F3 `#bcd8ff` w (2,10), dni `ND PN WT SR CZ PT SB`.
- Prawy górny róg jak na Księżycu: temperatura F5 biała do x=127, termometr (`therm` od 0 stopni, niebieski `thermc` poniżej), 9 px dalej ikona pogody 7x7 (słońce 7-16, księżyc poza tym; tak samo przejaśnienia: słońce z chmurką 7-16, poza tym księżyc z chmurką).
- Dół (tekst F3 y=57 na śniegu): odliczanie czerwone `#d4141f`, np. `DO WIGILII 25 DNI` (1 dzień: `DZIEN`), 23.12 `WIGILIA JUTRO!`, 27-30.12 `DO SYLWESTRA N DNI` (jeśli szerzej niż 66 px, wariant skrócony `SYLWESTER ZA ND`). Napisy bez polskich znaków.

**Tryb event** (włącza się sam po dacie): 6.12 `MIKOLAJKI DZIS!`, 24.12 `WESOLEJ WIGILII!`, 25-26.12 `WESOLYCH SWIAT!`, 31.12 `SYLWESTER DZIS!`, 1.01 `SZCZESLIWEGO <rok>`. W evencie: czerwony baner (y=55-63, szerokość tekst+8, maks. 72) z białym napisem F3 w y=58 i złotymi lampkami na górnej krawędzi biegnącymi co 150 ms, lampki choinki migają szybciej (180 ms), sanie latają częściej.

**Tweaks makiety:** godzina (teraz/stałe), data (teraz lub każdy event), pogoda (snieg, zachmurzenie, przejasnienia, pogodnie, deszcz, mgla), sanie (co jakis czas / bez przerwy).

**Decyzje właściciela (30.11.2026):**

- Okres 1.12-6.01. F5 zastępuje wtedy mapę świata w dziennych okienkach (:00 i :30, 2 min). W nocy bez F5, nocny cykl bez zmian (więc także o północy w Sylwestra).
- Od 2 do 5.01 na dole sama data (`SB 02.01`, czerwona, w miejscu odliczania) i śnieg, bez napisu; data nie powtarza się wtedy u góry. 6.01 `TRZECH KROLI` w trybie event.
- Mgła: ta sama ikona `fog` co na F3. Automat daje `pogoda.teraz.ikona = "fog"` przy kodach 45 i 48; ekran dzienny pokazuje wtedy chmurę, jak dotąd.
- Limit prądu przyciemnia F5 tak samo jak resztę: bezpieczeństwo ważniejsze od kolorów.
- Przejaśnienia od 7 do 16 pokazuje słońce z chmurką (`part`), poza tymi godzinami księżyc z chmurką (`npart`), choć makieta ma zawsze `npart` (1.12.2026).

**Jak to działa na tablicy:** 20 klatek na sekundę, animacja zależy od aktualnej chwili (jak w makiecie). Z danych bierze tylko obecną temperaturę i ikonę: `sun` i `moon` rysuje jako słońce od 7 do 16 i księżyc poza tym, `part` tak samo jako `part` albo `npart`. Bez danych o pogodzie prawy górny róg jest pusty. Prąd wg modelu: ok. 4,6-5,3 A bez ogranicznika, więc limit 3,5 A ściemnia scenę do ok. 60-75%; między klatkami jasność zmienia się najwyżej o 2 stopnie z 255 (do sprawdzenia na panelach, czy tego nie widać).

## Odświeżanie

Ekran dzienny w fazie `NOTOWANIA` rysowany jest ok. 30 razy na sekundę (pasek minuty), tak jak i poza nią przez przewijany pasek notowań. Ekran świąteczny: co 50 ms. Mapa, Księżyc i niebo oraz Układ Słoneczny mają sekundy: co najmniej raz na sekundę, równo z jej początkiem (mapa co 500 ms przez migające miasta). Czas z NTP, strefa Europe/Warsaw. Symulator rysuje na bieżąco.

## Ekrany archiwalne

`design/archiwum/` to wcześniejsze wzory (tablica odjazdów, stopy vs 10Y, rynki, hero, zegar, wersja 2 ekranu głównego i mapy). **Nie implementować**, zostają tylko do wglądu.

## Zachowania spoza makiet (dodane w Etapie 3)

Makiety nie pokazują tych sytuacji albo liczą je inaczej, niż się da na tablicy. Opóźnione i miesięczne rentowności oraz ważona rotacja (decyzja właściciela, 29.11.2026) są dopisane do makiety dnia w `tools/podglad/odstepstwa.js`, więc obejmują je wzorce golden; pozostałe wiersze tej tabeli wzorców nie zmieniają.

| Sytuacja | Co robi tablica |
|---|---|
| Klatka wzięłaby ponad 3,5 A (dotyczy mapy przy wysokiej jasności) | jasność tej klatki spada tyle, żeby zmieścić się w limicie (decyzja właściciela, 29.11.2026) |
| Rentowność opóźniona albo miesięczna, a jej źródło padło | wygląd opóźnionej albo miesięcznej (data przy wartości), komunikat o awarii w pasku |
| Dane przykładowe (`mock`) | nie starzeją się: opóźnienie liczone względem chwili wygenerowania pliku |
| Odrzucone pobranie: brak tokenu, token wygasł albo bez dostępu (decyzja właściciela, 29.11.2026) | stare dane jak przy awarii źródła: stopy, 10Y, pasek i temperatura na żółto, przy 10Y `Z dd.mm` (opóźnione i miesięczne zachowują swój wygląd), w pasku daty notowań; czerwona kropka i `! BRAK DOSTEPU (TOKEN), DANE Z dd.mm GG:MM`; bez zapisanych danych `BRAK DANYCH: SPRAWDZ TOKEN`; na F5 żółta temperatura; pozostałe ekrany bez zmian; udane pobranie kasuje stan |
| Przed pierwszymi danymi | czerwona kropka błędu, w pasku `! BRAK DANYCH`, faza GPW `--`, w tabeli `B/D`, kropki giełd szare |
| Giełda bez kalendarza w danych (np. Kostaryka) | szara kropka zamiast zielonej albo czerwonej |
| Brak stopy kraju | `B/D` w kolumnie stopy |
| Awaria stopy albo notowania (`STOPA_XX`, `PASEK_NAZWA`) | wartość na żółto, tak jak przy 10Y |
| Notowanie starsze niż ostatnia zakończona sesja jego rynku (`opozniony`) | po zmianie procentowej `Z dd.mm` F3 na żółto (decyzja właściciela, 29.11.2026) |
| Plik starszy niż 3 h w dzień od poniedziałku do piątku | żółta kropka i `! DANE Z dd.mm GG:MM, BRAK POLACZENIA`; nie dotyczy danych przykładowych |
| Pasek i pary miast | zaczynają od początku przy każdym pojawieniu się ekranu (w makiecie pary miast liczy zegar) |
| Mapa wokół równonocy | noc liczona dla każdej diody osobno (makieta rysuje ją wtedy źle, `07_rozpoznanie.md` M1) |
| ISS | SGP4 z TLE; orbita starsza niż 3 dni = stacja ukryta |
| Brak prognozy na tę noc | w prawej kolumnie `--` i `BRAK DANYCH`, bez temperatury; Księżyc i Słońce liczone dalej |
| Po północy | do południa obowiązuje noc z poprzedniego wieczoru (`07_rozpoznanie.md` M5) |
| Układ Słoneczny | planety na 21:00 UTC tego wieczoru; Voyager z danych JPL, gdy nie starsze niż 7 dni, inaczej model z makiety |
