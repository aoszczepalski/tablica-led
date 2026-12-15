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
| 07:00-22:00 | **Ekran Notowania** (notowania). O każdej :00 i :30 **mapa świata na 2 min**, potem powrót |
| 22:00-22:30 | **Księżyc i niebo** |
| 22:30-07:00 | cykl 40 min w kółko: **Układ Słoneczny 5 min, mapa 15 min, Księżyc 5 min, mapa 15 min** |

Od 1.12 do 6.01 w dziennych okienkach (:00 i :30, 2 min) zamiast mapy jest **ekran świąteczny F5** (decyzja właściciela, 30.11.2026). Noc bez zmian, bez F5.

Jasność: dzień 100% ustawionego limitu, noc ok. 25% (konfigurowalne). **Jasność według Słońca (decyzja właściciela 3.12.2026, domyślnie włączona):** jasność przechodzi płynnie między dzienną a nocną zależnie od wysokości Słońca nad Warszawą (`sunBrightnessPercent` w `core/light.cpp`): pełna dzienna od +6 stopni, nocna poniżej -6 stopni, pomiędzy liniowo; progi i przełącznik "Jasność według Słońca" w portalu i w symulatorze; plan ekranów (godziny dnia i nocy) bez zmian, zmienia się tylko jasność; jasność ręczna z pilota i ogranicznik 3,5 A działają jak dotąd. Przybliżone godziny (kilka-kilkanaście minut): 21.12 nocna do ok. 7:00, pełna dzienna ok. 8:45-14:20, nocna od ok. 16:10; 21.06 nocna do ok. 3:25, pełna dzienna ok. 5:10-20:05, nocna od ok. 21:50. Testy: `tests/test_slonce.cpp`. Czujnik światła (`autoBrightness`) odłożony, ma pierwszeństwo, gdyby kiedyś był włączony. Szczegóły i opis: `docs/12_obudowa_czujnik_zasilanie.md`. Przejścia między ekranami: krótkie wygaszenie albo zwykłe przełączenie (do decyzji w symulatorze, bez fajerwerków).

## F1. Ekran Notowania 7-22 (`F1_Dzien.dc.html`)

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
- **Rentowność opóźniona** (od 5.12.2026 wg reguły świeżości z sekcji "Świeżość wartości" na końcu tego pliku; dla kraju bez terminów w pliku i dla starego pliku: więcej niż 2 dni robocze, liczone od poniedziałku do piątku po dacie wartości aż do dzisiaj włącznie, czas Warszawy, świąt tablica nie zna; próg ustawia `kFreshYieldMaxBusinessDays` w `core/screens/day_screen.h`, po zmianie `python tools/golden/generuj.py`): wartość 10Y na żółto, w miejscu strzałki data odczytu `dd.mm` F3 na żółto od x90, zmiana 1M małą czcionką F3 przy prawej 127 w zwykłych kolorach. Dotyczy też PL i US.
- **Kraje bez dziennego benchmarku** (EE, LV, LT, LU, CR; w danych `bez_benchmarku`): wartość miesięczna na żółto, data F3 od x90, w kolumnie zmiany zmiana za ostatni miesiąc (ostatnia wartość miesięczna minus poprzednia) F3 w zwykłych kolorach zmian (od 3.12.2026 zamiast napisu `MIES.`).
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
- Noc (od 4.12.2026, zastępuje `night.png` i twarde pasy zmierzchu; makieta rysowała ją inaczej, odstępstwo właściciela, zadanie 7): dla każdej diody sinus wysokości Słońca (wzór jak w `mapa.js`). Powyżej +1° dzień, poniżej -12° pełna noc, pomiędzy płynne przejście (smoothstep, kolor dnia do koloru nocy, lekki niebieski odcień w środku), bez pasów. Noc jest liczona z **mapy dziennej bieżącego miesiąca** (`core/screens/map_screen.cpp`, funkcja `nightColor`), więc zmienia się razem z porą roku jak mapy dzienne:
  - ocean prawie czarny (1,3,8), ląd bardzo ciemny z lekkim odcieniem biomu (zarys wybrzeży), lód morski i śnieg na lądzie lekko widoczne; śnieg jaśniejszy przy większej fazie Księżyca (współczynnik 0,55 w nów do 1,0 w pełnię, `moonPhase`),
  - światła miast z NASA Black Marble 2016 (VIIRS, `BlackMarble_2016_3km_gray.jpg`, domena publiczna NASA): 3 poziomy (`assets/mapy/128x64/swiatla.png`, 2 bity na diodę w `kNightLights`) w ciepłych barwach (ciemny pomarańcz, pomarańcz, jasny żółty), tylko na lądzie, wchodzą dopiero w głębszym zmierzchu. Poziom diody wynika ze średniej jasności próbek (progi `PROGI` w `tools/mapy/noc.py`): megamiasta i gęste regiony (Europa, wschodnie USA, Indie, Japonia, wschodnie Chiny) najjaśniejsze, drogi i sznury nadmorskie słabsze. Jedna dioda to ok. 300 km, więc pojedyncze miasta zlewają się z okolicą.
  - Księżyc liczony dla całej mapy jednym współczynnikiem (nie wysokość nad horyzontem w danym miejscu). Obrazki: `docs/img/mapa_noc_przed_po.png`.
- Punkt podsłoneczny: kwadrat 3x3 GOLD.
  - **Odstępstwo od makiety (5.12.2026, decyzja właściciela):** znacznik Słońca i linia nocy liczone z `sunPosition` (`core/astro.cpp`), czyli z równaniem czasu i prawdziwą deklinacją (`subsolarPoint` w `core/screens/map_screen.cpp`). Makieta (`mapa.js`) liczyła deklinację z cosinusa, a długość ze średniego Słońca, bez równania czasu (do ±16 min, czyli ±4 st.). Pomiar w audycie E: błąd długości do 4,11 st. (1,46 diody, najwięcej w dniu 307 roku, początek listopada), średnio 1,80 st. Po zmianie: do 0,0053 st. długości i 0,0027 st. szerokości względem JPL Horizons (12 dat, 15. dzień każdego miesiąca 2027; test `mapa_slonce_zgodne_z_horizons_z_rownaniem_czasu`, próg 0,1 st.). Wzorce golden `mapa_*` (12 migawek z rdzenia) zaktualizowane. Podgląd przed i po, 12:00 UTC: 3.11.2027 (dzień 307) `docs/img/mapa_slonce_przed_1103.png` i `mapa_slonce_po_1103.png`, oraz 5.12.2026 `docs/img/mapa_slonce_przed_0512.png` i `mapa_slonce_po_0512.png` (bez ISS). Znacznik przesuwa się o ok. 1,5 diody w listopadzie, linia nocy o tyle samo.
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
  - **Definicja odległości:** od środka Ziemi, z uwzględnieniem czasu światła (kolumna `delta` tabeli obserwatora JPL Horizons, obiekt -31, środek `500@399`), taka sama jak w `pipeline/zrodla/niebo.py`.
  - Z JPL Horizons zakotwiczony model (od 5.12.2026, szczegóły i liczby: sekcja "Voyager: kotwica modelu" na końcu pliku): pomiar z dane.json (`km`, `kms`, `czas_utc`) plus ruch modelu od chwili pomiaru, a gdy pomiar starszy niż 7 dni albo go brak, sam model.
  - Model awaryjny z makiety: lot radialny od Słońca w kierunku RA 17h17m, Dec +12,42°, 16,92 km/s, skalibrowany do 1 dnia świetlnego od Ziemi 18.11.2026 10:16:07 UTC (NASA), plus pozycja Ziemi na orbicie. Odległość rośnie raz szybciej, raz wolniej w ciągu roku.
- Słońce w (64,32): rdzeń 5x5 `#ffd23f`, środek `#fff4c0`, poświata pierścieniem `#5a3a00`.
- Orbity jako elipsy (pochylenie widoku: y × 0,46), promienie **nie w skali**: Merkury 8,5, Wenus 13, Ziemia 17,5, Mars 22,5, Jowisz 31, Saturn 40, Uran 49, Neptun 57 (w diodach). Kształt orbity i pozycja z elementów Keplera JPL (tabela 1800-2050, w `uklad.js`), odległość wyświetlana = promień_orbity × r/a, więc widać mimośród Merkurego i Marsa. Orbita Ziemi `#1a2440`, pozostałe `#1e1e28`.
- Planety: 1x1, Jowisz 3x3 z pasem, Saturn 2x2 z pierścieniem, kolory w `uklad.js`. Podpisy F3 dla Ziemi, Jowisza, Saturna, Urana, Neptuna, układane bez nachodzenia (lista pozycji kandydackich).
- y59: `WIDAC:` (skrócone z `DZIS WIDAC:`, żeby zrobić miejsce na zegar) + skróty planet (MER, WEN, MAR, JOW, SAT w ich kolorach), które tej nocy z Warszawy są > 10° nad horyzontem (Merkury > 5°) przy Słońcu < -8°. **Zegar w prawym dolnym rogu**: `HH:MM` F3 `#5ab4ff` + `:SS` F3 `#3a7fc0`, wyrównany do prawej krawędzi (x127), y59, odświeżany co 1 s. Jeśli lista planet jest tak długa, że `:SS` by na nią wchodziło (pozostaje < 2 px odstępu), pokazuj samo `HH:MM`. Przy 4 planetach mieści się pełne `HH:MM:SS`.
  - Dokładny warunek jak w makiecie: sekundy widać, gdy kolumna następnego napisu listy (za ostatnią planetą i odstępem 4) plus 2 i szerokość `HH:MM:SS` mieści się w 128.

## F5. Świąteczny: niebo jak geochron (w sezonie 1.12-6.01)

**Stan: zaprogramowane 1.12.2026** (`core/screens/xmas_screen`, `core/sky_view`). Na panelach jeszcze nie widziane. Zastąpiło pierwszą wersję F5 (stała noc, `F5_Swieta.dc.html`), której pliki zostają w `design/` tylko do wglądu.

Pełna specyfikacja: **`F5_niebo_geochron.md`**. Wzorzec: `design/finalna/F5_niebo_geochron.html` (suwak czasu), kod `zrodla_js/geo_scene.js` i `geo_astro.js`, obrazki `podglad_niebo/`. 33 wzorce golden `swieta_*` (16 chwil z paczki i 17 dodatkowych) są identyczne z makietą co do diody; sama makieta bez zmian daje dokładnie obrazki z paczki (sprawdza to `generuj.py --sprawdz`).

W skrócie: niebo i światło krajobrazu zależą od wysokości Słońca nad Warszawą (dzień, złota godzina, zachód, niebieska godzina, noc), widać prawdziwe Słońce, Księżyc z fazą, cztery planety i jasne gwiazdy; domek z bałwanem po lewej, choinka po prawej; sanie na zmianę w prawo i w lewo w kolorze światła; śnieg pada zawsze (30 płatków, przy śniegu 62, przy deszczu krople); 24.12 po zachodzie `JEST GWIAZDKA!`.

**Decyzje właściciela:**

- (30.11.2026) Okres 1.12-6.01. F5 zastępuje wtedy mapę świata w dziennych okienkach (:00 i :30, 2 min). W nocy bez F5, nocny cykl bez zmian (więc także o północy w Sylwestra).
- (30.11.2026) Od 2 do 5.01 na dole sama data, bez daty u góry; 6.01 `TRZECH KROLI` w trybie event. Limit prądu przyciemnia F5 tak samo jak resztę.
- (1.12.2026) `JEST GWIAZDKA!` w Wigilię także przy zachmurzonym niebie, od chwili, w której gwiazdę byłoby widać na czystym niebie (ok. 15:55 do ok. 16:40). Migające światełko pojawia się tylko, gdy gwiazdę naprawdę widać.
- (1.12.2026, punkt 15) Domek z lewej, choinka z prawej; prawdziwa pogoda (chmury z 3 warstw jak na F3); napis `JEST GWIAZDKA!`; Księżyc o promieniu 4,2 diody; przelotu ISS na razie nie ma.

**Jak działa na tablicy:**

- Niebo, ciała niebieskie i światło są liczone co 10 s, na tablicy po 8 wierszy na klatkę (obraz po przeliczeniu taki sam jak liczony od razu); co klatkę (20 na sekundę) tylko migotanie gwiazd, sanie, płatki, lampki, dym, gwiazdka i baner. Bufory ok. 300 KB w PSRAM.
- Zegar animacji (sanie, płatki, lampki) rusza od zera przy każdym pokazie, więc pierwszy przelot jest zawsze w prawo.
- Sanie (decyzja właściciela, 15.12.2026): przelot trwa dłużej o ogon iskier (38 diod drogi przy tej samej prędkości: 18,5 s, w święta 11,3 s), żeby ostatnia iskra zjechała za brzeg ekranu. Okres przelotów bez zmian. Test: swieta_sanie_i_iskry_zjezdzaja_za_brzeg_przed_koncem_przelotu; odstępstwo od makiety w 	ools/podglad/makieta_f5.js.
- Pogoda: opad (ikona `snow`/`rain` albo opad > 0,1 mm: śnieg do 0,5 stopnia, wyżej deszcz), potem mgła (ikona `fog`, czyli kody 45 i 48), potem zachmurzenie efektywne `1 - (1-niskie)(1-0,85·średnie)(1-0,45·wysokie)`: poniżej 20% pogodnie, 20-80% chmury kłębiaste (tym gęstsze, im większy procent; przy 55% jak w makiecie), od 80% zakryte niebo. Bez warstw w danych decyduje sama ikona. Chmury przesuwają się co 10 s o ok. 1,5 diody.
- Prawy górny róg: temperatura (przy odrzuconym tokenie żółta), termometr i ikona zgodna z niebem (słońce albo księżyc według tego, czy Słońce jest nad horyzontem).

**Gdzie różni się od makiety albo specyfikacji:**

- Tarcza Księżyca ma morza z mapy z ekranu F3 zamiast trzech plam (punkt 6 specyfikacji). Razem z napisem o gwiazdce to trzy odstępstwa od makiety (`tools/podglad/makieta_f5.js`).
- **Napis odliczania na dole (decyzja właściciela, 3.12.2026, trzecie odstępstwo):** czerwony napis ("DO WIGILII 21 DNI", "SYLWESTER ZA 4D", data w dniach 2-5.01 bez napisu) ginął na śniegu i krajobrazie. Teraz leży na ciemnogranatowej podkładce (`#0a1a3c`) z 1 diodą marginesu wokół napisu i czerwonym obramowaniem (`#c4121c`, świąteczny akcent, jak baner wydarzeń: ta sama wysokość 9 diod od wiersza 55, litery od wiersza 57), litery jasnobursztynowe (`#ffe9a8`) w dzień i w nocy. Kontrast wynika z jasności liter na granacie, nie z koloru. Napis bez wydarzenia dalej jest jasny na ciemnym także na jasnym śniegu rano i w południe. Baner wydarzeń (WESOLEJ WIGILII! itd.) bez zmian. Kod: `drawTexts` w `core/screens/xmas_screen.cpp`, makieta: `tools/podglad/makieta_f5.js`; zmieniło się 10 z 33 wzorców `swieta_*` (te z napisem odliczania lub datą), pozostałe bez zmian. Przed i po: `docs/img/f5_napis_przed_po.png`.
- Astronomia z rdzenia (te same wzory co F2-F4): Słońce, planety i gwiazdy zgadzają się z makietą do 0,05 diody. Księżyc ma w F3 o kilka wyrazów mniej: średnio 0,2 diody różnicy, nisko nad horyzontem do 1 diody (0,8 stopnia); chwile z tabeli w punkcie 14 mieszczą się w 0,5 diody. Dołożenie wyrazów tylko dla F5 zmniejszyłoby błąd do 0,14 diody (sprawdzone obliczeniem, nie wdrożone).
- Prąd w modelu symulatora przy 100% (24.12): pogodnie 2,6-5,0 A, przejaśnienia w południe 6,4 A (jasne chmury; ponad bezpiecznik 5 A, gdyby nie limit), zakryte niebo 5,2 A. Limit 3,5 A ściemnia wtedy do 48-64%; przy jasności dziennej z planu poniżej ok. 50% nie działa w ogóle. Między klatkami jasność zmienia się najwyżej o 1 stopień z 255.

## F7. Mandelbrot (hobby, poza planem doby)

**Stan: zaprogramowane 1.12.2026** (`core/screens/mandelbrot_screen`). Na panelach jeszcze nie widziane: czas klatki i prąd do sprawdzenia na sprzęcie.

Wzorzec: `design/finalna/F7_Mandelbrot.dc.html`, logika w `zrodla_js/mandelbrot.js`. 15 wzorców golden `mandelbrot_*` liczy `tools/podglad/makieta_f7.js` (ta sama makieta z obliczeniami w float) i rdzeń daje obrazy identyczne co do diody.

**Co widać:**

- Cykl 120 s: 110 s zoomu od całego zbioru do x100 000 z łagodnym startem i hamowaniem, potem 10 s stoi, a kolory powoli płyną.
- Trzy miejsca po kolei: `KONIKI MORSKIE`, `SPIRALA`, `DOLINA SLONI`. Każde kolejne wejście na ekran to następne miejsce (licznik w pamięci, po restarcie od początku); przy pokazie dłuższym niż 2 minuty miejsca zmieniają się też co cykl. Czas liczony od wejścia na ekran.
- Palety pod daltonizm: `złoto i błękit` (domyślna), `lód`, `szarości`. W każdym obiegu 24 kolorów jasność idzie od prawie czerni do bieli, więc sąsiednie pasy różnią się jasnością.
- Napisy F3 na podkładce `#050505`: `MANDELBROT` w (1,1) `#7a7a7a`, powiększenie `X100 000` przy prawej krawędzi y1 `#e6e6e6`, nazwa miejsca w (1,58) `#ffb000`, zegar `HH:MM` czasu Warszawy przy prawej krawędzi y58 `#5ab4ff`.

**Plan doby i ustawienia (decyzja właściciela, 1.12.2026):** poza planem. Na stronie ustawień tablicy jest przełącznik "Pokazuj tylko Mandelbrota zamiast planu doby" (jasność dzienna i nocna według godzin, dane pobierają się dalej) i wybór palety. W symulatorze ekran wybiera się z listy, paletę obok.

**Obliczenia:**

- Widok i współrzędne diod w podwójnej precyzji, iteracja i kolor w float (podwójna precyzja na ESP32-S3 jest programowa). Przy x100 000 inny kolor niż w podwójnej precyzji ma 14-27% diod (wzorce, porównanie z makietą bez zmian), przy x300-x700 ok. 4%; to szum na brzegu zbioru, kształty są te same.
- Logarytm do kolorów jest własny (`log2Float`, błąd poniżej 1e-6), identyczny w C++ i w makiecie wzorcowej, więc nie ma różnic między bibliotekami matematycznymi.
- Główna kardioida i duże koło są rozpoznawane bez iterowania, punkty wewnątrz także po okresowości (obrazu to nie zmienia). Najcięższa klatka: 1,71 mln kroków pętli (dolina słoni, 65 s).
- Na tablicy wiersze liczą oba rdzenie na przemian. W czasie postoju zostają zapamiętane liczby kroków i tylko zmieniają się kolory. Cel: co najmniej 8 klatek na sekundę (niezmierzone, szacunek).

**Prąd (model symulatora):** to najbardziej prądożerny ekran. Przy 100% jasności klatka bierze 1,3-12,2 A (średnio ok. 4-4,6 A), więc limit 3,5 A przyciemnia 56-66% klatek, najmocniej do ok. 25%; jasność zmienia się wtedy między klatkami do 11 stopni z 255, co może być widać jako pulsowanie. Przy jasności dziennej 20% limit nie działa, przy 25% sięga go tylko paleta `lód`.

## F8. Warszawa z samolotami na żywo (hobby, poza planem doby)

**Stan: zaprogramowane 1.12.2026** (etapy F8.1-F8.5, specyfikacja `docs/F8_warszawa.md`). Działa w testach i w symulatorze z nagrań; firmware tylko się kompiluje. **Na sprzęcie nieuruchomione.**

Wzorzec: `design/finalna/F8_Warszawa.dc.html`. 32 wzorce golden `f8_*` (14 samego miasta w różnych porach dnia, 2 z kropką braku danych, 16 klatek z nagrania) liczy `tools/podglad/makieta_f8.js` i rdzeń daje obrazy identyczne co do diody. Na nagraniu z 1.12 rodzaje samolotów i napisy zgadzają się z `tests/f8/oczekiwane.json` (przeliczanym z makiety: `node tools/f8/oczekiwane.js`).

**Gdzie to jest:** mapa i rysowanie `core/screens/f8_screen`, model ruchu `core/f8_traffic`, czytanie odpowiedzi i nagrań `core/f8_data`, zasady sieci `firmware/logika/f8_siec`, pobieranie `firmware/src/tablica/samoloty.cpp`.

**Plan doby i ustawienia (decyzja właściciela, 1.12.2026):** poza planem. W portalu tablicy jest przełącznik prób (domyślnie wyłączony), położenie domu (puste: bez znacznika) i przycisk "Pokaż F8 przez 5 minut". W symulatorze ekran wybiera się z listy i odtwarza nagrania z `tests/f8` w pętli; trasy w symulatorze są zmyślone.

**Gdzie różni się od makiety albo specyfikacji:**

- Płynny ruch samolotów (decyzja właściciela, 2.12.2026): po nowym odczycie rysowana pozycja samolotu przesuwa się przez 1,5 s (`kF8SmoothSeconds`) z miejsca, w którym był według poprzedniego odczytu, do pozycji z nowego, zamiast skakać o 1-2 diody. Liczone w rdzeniu (`f8Evaluate` w `core/f8_traffic.cpp`), więc działa tak samo na tablicy i w symulatorze (także z nagraniem). Rodzaj ruchu, wykrywanie lądowania, napisy, gasnięcie i ślad liczą się z surowej pozycji, więc `tests/f8/oczekiwane.json` się nie zmienił. Samolot bez poprzedniego odczytu pojawia się od razu na swoim miejscu. Częstotliwość zapytań bez zmian. Makieta z tym odstępstwem: `tools/podglad/odstepstwa_f8.js`; zmieniły się tylko 2 wzorce golden w oknie 1,5 s (`f8_lot_napis_miga`, `f8_lot_napis_gasnie`), pozostałe 14 bez zmian. **Na sprzęcie niesprawdzone:** czy ruch wygląda płynnie przy prawdziwych odczytach co 10 s.
- Szara kropka 2x2 w lewym dolnym rogu, gdy od 30 s nie było udanego odczytu samolotów (także gdy po wejściu na ekran żaden nie przyszedł). Samoloty są wtedy już zgaszone. Udany odczyt bez samolotów jej nie zapala, a pierwszy udany ją gasi. Decyzja właściciela, 1.12.2026.
- Dodatkowy filtr rzetelności: samolot w powietrzu bez wysokości jest pomijany (w nagraniu taki przypadek niczego nie zmienia w wyniku).
- Odpowiedź większa niż 64 KB nie jest przerywana w trakcie: nadmiar nie jest zapisywany, a całość liczy się jak błąd (punkt 6.1 mówi "przerwać").
- Utrzymywane połączenie z adsb.fi jest zamykane, gdy trzeba pobrać `dane.json` albo trasę, bo nie wolno mieć dwóch sesji TLS naraz. Następne zapytanie o samoloty łączy się od nowa.
- Wzorce golden samego miasta rysuje makieta z wyłączonymi samolotami (`tools/podglad/odstepstwa_f8.js`, tam też kropka).
- W kopii makiety w repo trasy i nazwy miast są zmyślone (warunek adsbdb).

**Prąd (model symulatora, nagranie dzienne):** do 3,71 A przy 100% bez ogranicznika, więc limit 3,5 A lekko przyciemnia dzień; przy jasności 25% do 1,53 A.

**Niesprawdzone, wymaga sprzętu (Etap 6):** czas klatki, najmniejsza wolna pamięć wewnętrzna w czasie pokazu, stabilność WiFi obok paneli przez godzinę, prąd, certyfikaty adsb.fi, adsbdb i airplanes.live, zapas stosu zadania samolotów (12 KB), przełączenie na zapas i reakcja na błędy serwerów na żywo. Dziennik płytki wypisuje co minutę czas klatki i pamięć, a zadanie samolotów kod odpowiedzi i liczbę samolotów.

**Nowe nagranie:** `.\.venv\Scripts\python.exe tools\f8\nagraj.py` (15 minut, `--minuty` do 60, `--trasy` zapisuje trasy tylko lokalnie w `build/f8/`). Plik trafia do `tests/f8/`; w symulatorze w internecie pojawi się dopiero po dodaniu do repo.

## Pilot z telefonu (ręczne sterowanie)

**Stan: zaprogramowane 2.12.2026** (decyzja właściciela, zatwierdzona warunkowo: `docs/06_decyzje.md`). Rdzeń i symulator są sprawdzone testami. Serwer w firmware kompiluje się w GitHub Actions, ale **na sprzęcie nieuruchomiony** (zasilacza jeszcze nie ma).

**Rdzeń (`core/remote`):** polecenia nadpisujące plan: ekran na 15 minut, 1 godzinę albo do odwołania (potem powrót do planu), następny i poprzedni ekran (lista: dzień, mapa, niebo, układ, świąteczny w sezonie, Mandelbrot, F8 tylko gdy włączone próby F8; bez wzornika; z planu bez nadpisania zaczyna od ekranu z planu i trwa godzinę), jasność w krokach po 10 punktów procentowych, wygaszenie i włączenie, paleta Mandelbrota, próba F8 (5 minut), "wróć do planu" (kończy nadpisanie, zeruje jasność ręczną i wygaszenie). Stan jest tylko w pamięci: po restarcie tablica wraca do planu. Nadpisany ekran dostaje jasność pory doby; ogranicznik prądu działa jak zawsze.

**Symulator:** te same polecenia pod listą "Pokazywany ekran" (czas trwania, poprzedni i następny, jaśniej i ciemniej, wygaś, próba F8, wróć do planu). Przycisk "Steruj tablicą" otwiera `http://tablica.local` w nowej karcie: zwykłe przejście, strona niczego nie pobiera z tablicy (przeglądarka blokuje połączenia z https do sieci lokalnej).

**Firmware (`firmware/src/tablica/pilot_serwer.cpp`, logika w `firmware/logika/pilot`):** ustawienie "Pilot z telefonu" w portalu (domyślnie wyłączone). Po włączeniu: WiFi stale połączone w trybie oszczędnym modemu, mDNS `tablica`, serwer HTTP na porcie 80 w osobnym zadaniu. Strona pilota (`firmware/pilot/`) leży we flashu razem z programem (generator `tools/zasoby/pilot.py`), nie w LittleFS: jedno wgranie aktualizuje wszystko i kasowanie pamięci jej nie zgubi. Adresy: `/api/stan` (wersja, ekran, jasność, ostatnie pobranie danych, szacowany prąd, wolna pamięć oraz diagnostyka: czas klatki, czas od startu, powód restartu, ostatnie błędy pobierania i zapytań o samoloty; sekcja "Diagnostyka" na stronie, także: partycja i wersja, czy wersja po aktualizacji jest potwierdzona, czy był powrót do poprzedniej, kwarantanna automatu danych z `dane.json`: pozycja, odrzucona wartość i od kiedy), `/api/polecenie`, `/api/klatka` (surowe RGB 128x64, strona odświeża raz na sekundę), `/api/odswiez`, parowanie `/api/pin` i `/api/paruj`, `/api/wyloguj`.

**Adres i brak WiFi (3.12.2026, na prośbę właściciela, poza makietami):** adres IP tablicy jest w wierszu pod komunikatem startowym, przez 6 s po starcie (pilot włączony) i w portalu (ostatni znany). Na ekranie F5 czerwony napis BRAK WIFI w lewym dolnym rogu, gdy ostatnie pobranie nie połączyło się z WiFi albo (pilot włączony) WiFi jest zerwane ponad 30 s. Rysowane w firmware po klatce rdzenia, wzorce golden bez zmian.

**Bezpieczeństwo:** tylko sieć lokalna, nic nie jest wystawione do internetu. Parowanie: telefon prosi o PIN, tablica pokazuje sześć cyfr zamiast ekranu (ważne 2 minuty, 5 prób, potem minuta przerwy), po poprawnym PIN-ie telefon dostaje ciasteczko (128 bitów, `HttpOnly`, `SameSite=Strict`); do 4 telefonów, w pamięci nieulotnej. Wszystkie polecenia wymagają ciasteczka, nagłówka `X-Pilot` i zgodnego `Origin`, a adres `Host` musi być `tablica.local` albo adresem IPv4 (ochrona przed przekierowaniem DNS). Ruch w sieci domowej nie jest szyfrowany (http): pilot ma działać tylko w zaufanej sieci.

**"Odśwież dane teraz":** budzi zadanie pobierania, które pobiera `dane.json` wspólnym łączem (nigdy dwie sesje TLS naraz), nie częściej niż co 30 sekund. Strona pokazuje godzinę, z której są dane, i wynik ostatniego sprawdzenia. Tablica nie ma ani nie potrzebuje tokenu z prawem zapisu (token tylko do odczytu, jak dotąd).

**Niesprawdzone, wymaga sprzętu (Etap 6):** miganie paneli przy stałym WiFi i z serwerem, zapas pamięci wewnętrznej (zadanie pilota ma 10 KB stosu), stabilność przez godzinę, prąd płytki, działanie mDNS (`tablica.local`) na telefonie, czas odpowiedzi podglądu, zachowanie po zerwaniu WiFi (nadzór co obieg: próba przywrócenia co 10 s, sprawdzanie własnego serwera co 15 s, mDNS od nowa po powrocie sieci; opis w `docs/11_odpornosc.md`, punkt 6), dodanie strony do ekranu głównego telefonu.

**Pilot 2.0 (5.12.2026, decyzje właściciela; szczegóły i stan: `docs/pilot2/ocena.md`):** nowe polecenia w `core/remote`: `jasnosc` (suwak 0-100%, bez odblokowania do 70%), `odblokuj`, `kino`, `wygas` z czasem, `kolory`, `czas`, `skok`, `teraz`, `bieg`, `tempo` (maszyna czasu: mapa, niebo, układ i ekran świąteczny liczą datę z czasu wirtualnego, Układ pokazuje datę zamiast zegara), `pokaz` (wszystkie ekrany po 20 s), `kraj`, `tasma`, `tasmatempo` (ekran Notowania: kraj przypięty w pierwszym wierszu rotacji, pauza i tempo paska, na godzinę). Twardy sufit prądu paneli 4,0 A (`kHardCurrentLimitAmps`) działa bez względu na ustawienia i suwak. Pobór prądu i koszt liczy telefon z modelu tablicy i ceny kWh wpisanej przez właściciela.

### Wybór ekranów w pilocie (5.12.2026, zadanie właściciela; nowy układ strony wdrożony 5.12.2026; na sprzęcie niesprawdzone)

Sekcja **Ekrany** na stronie pilota to jedna lista kafli w trzech sekcjach (układ zaakceptowany przez właściciela: `docs/17_pilot_uklad.md`, makieta `docs/makiety/pilot_uklad.html`): **Rynki** (NOTOWANIA, WIG20, MAG 7, cztery HEAT, trzy KALENDARZ), **Świat i niebo** (MAPA ŚWIATA, KSIĘŻYC I NIEBO, UKŁAD SŁONECZNY, ŚWIĄTECZNY F5), **Inne** (WARSZAWA SAMOLOTY F8, MANDELBROT, RYSOWANIE). Nad listą jeden przełącznik **Na stałe | 15 min | 1 h | 3 h**; dotknięcie kafla od razu zmienia ekran na tablicy. Pod listą jeden przycisk **Wróć do planu doby**, a kafle niedostępne są zwinięte w bloku "Niedostępne (N)" z powodem w wierszu. Zegary, ISS i Voyager to tylko podpisy kafli (nie ma osobnych ekranów). Wzornik diod nie jest na liście: to przycisk **Test paneli 1 min** w Diagnostyce (polecenie `ekran` z ekranem `kTest` na 1 minutę). Opis dla właściciela: `docs/INSTRUKCJA.md`, punkt 4a w "Pilot z telefonu".

Decyzje projektowe:
- **Jedna tabela** (`core/screen_choice.cpp`, 17 wierszy): grupa, widok, trwały identyfikator (np. `heat.wig`), czy ekran jest zaprogramowany, ekran rdzenia, numer planszy, warunek dostępności i znacznik "tylko na czas". Nowe wiersze są zawsze na końcu tabeli, identyfikatory starych wierszy (numery 0 do 9) nie zmieniły się, więc zapisy w pamięci nieulotnej (`1:id`) i numery w `Remote::choice` działają dalej. Dopisane 7 wierszy: `swiat.mapa`, `swiat.niebo`, `swiat.uklad`, `swiat.swieta` (grupa `kWorld`), `inne.f8`, `inne.mandelbrot`, `inne.rysowanie` (grupa `kOther`). `inne.rysowanie` ma `programmed=false` ("w budowie": ekranu C11 nie ma w rdzeniu). Strona pilota ma te same wiersze w `WYBOR` (`firmware/pilot/pilot.js`) plus kolejność kafli w sekcjach, zgodność tabeli, grup i listy "tylko na czas" pilnuje `tests/test_wybor.cpp`. Stan każdego kafla (`wyborDost` w `/api/stan`, zwięzła tablica liczb) liczy tablica, strona niczego nie ocenia sama.
- **Wybór na stałe i na czas to jedno polecenie** `wybor` (`kPinScreen`): `v` to numer wiersza, `min` to czas (0 albo brak: na stałe). Na stałe: pole `Remote::choice`, zapis w pamięci nieulotnej, bez końca. Na czas: osobne pola `Remote::timedChoice`, `timedSinceMs`, `timedUntilMs` (tylko w pamięci); po upływie czasu tablica wraca do wyboru na stałe, a bez niego do planu doby; restart kasuje wybór na czas (pilot po restarcie widzi tylko wybór na stałe). Wybór na czas nie rusza wyboru na stałe, a wybór na stałe (także NOTOWANIA) kończy trwający wybór na czas. W stanie: `wyborCzas` (wiersz albo -1) i `wyborCzasDo` (UTC w ms). Maksymalny czas jak przy nadpisaniu (`kMaxManualMin`).
- **F8 tylko na czas** (decyzja właściciela): wiersz `inne.f8` ma znacznik `timedOnly`, więc `applyCommand` odrzuca go bez czasu, `pinnedChoiceText` go nie zapisuje, a `pinnedChoiceFromText` i `sanitized` go ignorują. Strona w trybie "Na stałe" pokazuje kafel nieaktywny z dopiskiem "tylko na czas". Wymaga też `f8Enabled` (inaczej "próby F8 wyłączone w ustawieniach" w bloku Niedostępne). Polecenie `f8` (próba 5 minut) zostaje w rdzeniu (portal nadal go używa po starcie), strona go nie pokazuje; `nastepny` i `poprzedni` też zostały w rdzeniu, ale strona ich nie pokazuje.
- **Świąteczny F5 cały rok:** wiersz `swiat.swieta` nie ma warunku sezonu. Plan doby (`core/scheduler.cpp`) pokazuje F5 samoczynnie tylko od 1.12 do 6.01 (sprawdzone testem, logiki planu nie zmieniałem).
- **Stan i czas, pierwszeństwo w `resolve`:** czasowe nadpisanie ekranu (`ekran`, np. Test paneli 1 min), pokaz wszystkich ekranów, wybór na czas, wybór na stałe (bez końca, bez rotacji), plan doby. Nowy wybór kończy trwające nadpisanie i pokaz. Jasność wybranego ekranu jak przy nadpisaniu (pora doby, bez wygaszania na brzegach odcinków planu). "Wróć do planu" kasuje oba wybory.
- **Trwałość:** `Settings::pinnedGroup` i `pinnedView` (-1: brak), zapis pod kluczem `wybor` jako `1:identyfikator` (`pinnedChoiceText`), tylko przy zmianie wyboru na stałe (`savePinnedChoice`; wybór na czas niczego nie zapisuje). Brak klucza, pusty tekst, inna wersja, nieznany identyfikator, nieprawidłowa para albo wiersz tylko na czas dają brak wyboru.
- **Brak danych:** tablica nie przełącza się na pusty ekran. `applyCommand(kPinScreen)` odrzuca wiersz niezaprogramowany, wyłączony albo bez danych (stan bez zmian), a `resolve` pokazuje plan, gdy wybrany ekran stał się niedostępny. `validateChoice` (co obieg pętli) cofa taki wybór na stałe do NOTOWAŃ i zapamiętuje powód (`choiceLost`, `choiceLostEntry`), a wybór na czas, który stracił ekran, po prostu się kończy. Przed pierwszym udanym odczytem danych (stan `kWaiting`) wybór niczego nie cofa i nie jest pokazywany.
- **NOTOWANIA to brak wyboru na stałe**, nie przypięty ekran: wybór NOTOWAŃ na stałe kasuje przypięcie i tablica pokazuje plan. Przy trybie na czas NOTOWANIA pokazują ekran Notowania (`kDay`) na wybrany czas. Na tablicy `onlyQuotes` jest domyślnie włączone, więc plan to sam ekran Notowania.
- **Rozmiar odpowiedzi stanu:** bufor `kStatusJsonCapacity` podniesiony do 20 KB w PSRAM (6.12.2026, decyzja właściciela; skrajność z pełnymi listami z danych ok. 16,4 KB też się mieści); nowe pola to dwa krótkie klucze (`wyborCzas`, `wyborCzasDo`) i 7 liczb więcej w `wyborDost`. Test `wybor_rozmiar_najwiekszego_stanu_miesci_sie_w_buforze_z_zapasem_1_kb` buduje stan z wszystkimi listami i napisami na najdłuższych wartościach i pilnuje zapasu co najmniej 1 KB. Pętla stanu i obsługa zapytań niczego nie alokują (test 500 zapytań w `tests/test_wytrzymalosc.cpp` dalej daje netto 0).
- **Ustawienie planszy heat map** ("Ustawienia ekranów" na stronie) wysyła `heat` z ujemnym czasem: ustawia tylko planszę dla pokazu wszystkich ekranów, bez pokazywania heat map teraz (kafle HEAT same wskazują planszę).
- **Ograniczenia stanu repozytorium, nie tej zmiany:** `heatEnabled` nie ma pola w portalu, a program tablicy nie pobiera `heatmapy.json`, więc cztery kafle HEAT będą w bloku Niedostępne ("wyłączone w ustawieniach"), dopóki nie powstanie pobieranie i włącznik. Symulator ma własną kontrolkę planszy (`tl_choice` ma polecenie bez czasu).
- **Niesprawdzone:** kompilacja firmware g++ (zmiany w `main.cpp`, `pilot_serwer.cpp`, `pilot.cpp`, `pamiec.cpp` kompiluje tylko CI), zapis i odczyt klucza `wybor` w NVS na płytce, F8 wybrany z pilota na tablicy, wygląd i obsługa strony na prawdziwym iPhonie z Safari (strona oglądana tylko w Chrome na 390 px), zachowanie po restarcie na sprzęcie.

**Daty i pomocnicze napisy obok niebieskiego zegara w ciepłym beżu (5.12.2026, decyzja właściciela):** `color::kBeige` (#b09a7a) zamiast szarego: data na Mapie i data z dniem tygodnia na Notowaniach. Rozszerzone 5.12.2026 na wszystkie szare napisy obok niebieskiego, patrz sekcja "Kolory dla osoby słabo rozróżniającej barwy" na końcu.

## Odświeżanie

Ekran Notowania w fazie `NOTOWANIA` rysowany jest ok. 30 razy na sekundę (pasek minuty), tak jak i poza nią przez przewijany pasek notowań. Ekran świąteczny: co 50 ms. Mandelbrot: tak często, jak płytka zdąży liczyć (do 20 na sekundę). Warszawa z samolotami: 10 razy na sekundę. Mapa, Księżyc i niebo oraz Układ Słoneczny mają sekundy: co najmniej raz na sekundę, równo z jej początkiem (mapa co 500 ms przez migające miasta). Czas z NTP, strefa Europe/Warsaw. Symulator rysuje na bieżąco.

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
| Układ Słoneczny | planety na 21:00 UTC tego wieczoru; Voyager: model zakotwiczony do pomiaru z JPL, gdy nie starszy niż 7 dni, inaczej sam model z makiety |

## Zmiany z 3.12.2026 (Notowania i Mapa)

- Notowania (dawniej Dzień, w kodzie kDay): dwa dolne wiersze rotują losowo (reguły i uwaga o częstości w `docs/06_decyzje.md`), bez licznika n/N. Pasek 20 pozycji, układ A, 28 px/s, ATH z płomieniem (`drawFlamingAth` w `core/screens/day_screen.cpp`). Podgląd: `docs/img/pasek_20_pozycji.png`.
- Mapa: 18 zegarów, 9 par po 10 s (obieg 90 s; od 4.12.2026, wcześniej 4 s). Reszta zmian mapy (wyspy, Arktyka, projekcja, Gibraltar, lodowce) czeka na zgodę na pobrania.
- Głębia koloru: tryb 6-bitowy z ditheringiem jest domyślny.


### Zegar na mapie (układ właściciela, 3.12.2026)

Lewy dolny róg, tło #050505 w kształcie schodka: wyżej data z dniem tygodnia (F3 #6a6a6a, tło od (0,50), szerokość daty + 3, wysokość 6), niżej zegar Warszawy (F5 BLUE w (1,57)) i sekundnik :SS (F3, 2 diody za godziną, y59), tło od (0,56), wysokość 8. Prawy dolny róg: dwa miasta obok siebie w wierszach 57-63 (nazwa AMBER, 2 diody, godzina WHITE, 5 diod przerwy), wyrównane do prawej. Ziemia Ognista (rzut A: kolumny 41-44, wiersze 50-51) nie jest zasłaniana (test `mapa_zegar_nie_zaslania_ziemi_ognistej`). Podgląd: `docs/img/mapa_zegar_uklad.png`.

### Ekran Notowania, zmiany z 3.12.2026 (drugi pakiet)

- Data z dniem tygodnia w (0,10) zawsze, także poza sesją GPW i w weekend (test `dzien_data_sekundnik_i_pasek_zawsze`).
- Sekundnik :SS i pasek minuty w y8 zawsze, nie tylko w NOTOWANIA; napis "GPW" usunięty, faza stoi w tym samym miejscu. Poza notowaniami kolory jak w NOTOWANIA (`setOffSessionDim(1.0)`, domyślnie); wersja przygaszona o 30 % to `setOffSessionDim(0.7)`. Podgląd obu: `docs/img/poza_sesja.png` (góra pełne, dół przygaszone).
- ATH jako ogień: litery to żar (złoto, pomarańcz, biel w środku, zmiana co 60-90 ms), nad nimi języki ognia w wierszach 52-56 z bezstanowej symulacji (kroki 70 ms), wyżej iskry; gwiazdka pulsuje. Klatki: `docs/img/ogien_ath.png`, animacja `docs/img/ogien_ath.gif`.
- Kraje miesięczne (EE LV LT LU CR): zmiana za ostatni miesiąc w F3 w kolorach zmian zamiast `MIES.`; data na żółto zostaje.

### Rzut mapy (decyzja właściciela 3.12.2026)

Rzut jak przed zmianami: liniowy, długość 0 pośrodku, pełny prostokąt 128x64, bez wag kolumn, zwężeń i rozciągania. Próby z wagami kolumn na północy (K = 4 i 6) i warianty A, B, C odrzucone: rzut z wagami przesuwał Europę i zachód USA. Zostały dodatki: wyspy i archipelagi, Gibraltar jako woda, lodowce całoroczne, ciemniejszy lód morski niż śnieg na lądzie, nowy układ zegara i 18 miast. Testy: `mapa_znane_miasta_leza_na_ladzie` (20 miast), `mapa_zegar_nie_zaslania_ziemi_ognistej`. Podgląd: `docs/img/mapa_zegar_uklad.png`.

Szerokość geograficzna po wierszach jest nieliniowa (3.12.2026, decyzja właściciela), długość bez zmian: góra mapy to 84 N (wyżej tylko lód morski; Ellesmere i północna Grenlandia mieszczą się), 84 N do 56 S liniowo (2,8125 stopnia na wiersz), 56 S do 66 S (Ocean Południowy) w 1,5 wiersza, 66 S do 90 S w pozostałych wierszach. Antarktyda jest dzięki temu wyżej, nad zegarem i miastami. Jedna tabela węzłów w `tools/mapy/rzut.py` i `core/map_projection.cpp`, z niej korzystają ląd, biomy, lód, noc, Słońce, ISS i miasta.

### Poprawki mapy i dithering (3.12.2026, pilne)

- Dithering Bayera tylko na ekranach z gradientem nieba (F5 i F3). Mapa i ekran Notowania bez ditheringu. Kanał poniżej 24/255 nigdy nie dostaje wzoru (zaokrąglenie w dół), żeby w nocy na mapie nie świeciły jasne kropki (`kDitherMinChannel` w `core/panel_model`, test `dithering_wylaczony_to_samo_zaokraglenie_bez_wzoru`).
- Lód morski: miesięczna mediana zasięgu z NSIDC Sea Index (wersja 1981-2010, bo w tym katalogu nie ma 1991-2020), oba bieguny, `tools/mapy/lod_morski.py`. Na południu od grudnia do marca prawie bez lodu. Lód ma kolor niebiesko-szary `#58789e`, wyraźnie ciemniejszy niż śnieg na Antarktydzie. W niektórych kierunkach maska ma pionowe szczeliny (metoda: najdalsza krawędź w danym azymucie).
- Ślad ISS i napis w jednym z trzech kolorów różniących się jasnością od lądu, oceanu i śniegu: magenta `#ff40d0` (domyślny), pomarańcz `#ff8a1a`, biały z ciemną obwódką. Bez zieleni i czerwieni. Podglądy: `docs/img/mapa_iss_*.png`. Wybór właściciela, ustawienie `setIssStyle`.

### ISS tylko magenta, napis zawsze w całości, ikona braku WiFi (4.12.2026)

- ISS: zostaje magenta `#ff40d0` (decyzja właściciela), pomarańcz i biały usunięte z kodu. Napis `ISS` (prostokąt 13x7 na tle bloków) szukany w kolejności: po prawej kropki, po lewej, nad nią, pod nią i w rogach, z pominięciem miejsc poza ekranem i bloków zegara, daty i miast; bez miejsca napis się nie rysuje. Kropka i ślad pod blokami są zakryte blokami. Test `mapa_iss_napis_zawsze_caly_i_nigdy_na_blokach` (16 pozycji, także obie krawędzie i nad blokami), podgląd `docs/img/mapa_iss_napis.png`.
- Ikona braku WiFi (`core/wifi_icon.*`): przekreślona ikona 5x5 diod, pomarańczowa `#ff8a1a` na czarnym tle 7x7, pulsuje 3 s (45 do 100 %), pojawia się po 60 s ciągłego braku WiFi, znika od razu po połączeniu. Róg: Notowania między napisem stanu a pogodą, Mapa (1,1), Księżyc i niebo (76,1), Układ (48,1), F5 (1,58), F7 (90,57), F8 (1,1); wzornik bez ikony. Podgląd `docs/img/wifi_ikona_ekrany.png`. Stary czerwony napis BRAK WIFI na F5 usunięty. Ekran "szukam WiFi" jest tylko przy prawdziwym starcie (czas systemowy nieustawiony).

### Znaczniki transakcji pakietowych GPW i ikona WiFi 7x5 (4.12.2026, decyzja właściciela)

- Górny pasek ekranu Notowania: za napisem fazy sesji dwa znaczniki F3: `B` (akcje i kontrakty indeksowe, 8:30-17:20) i `FX` (kontrakty walutowe, 8:45-10:30), czas warszawski, początek włącznie, koniec wyłącznie. Włączony jasnoniebieski `#5ab4ff`, wyłączony ciemnoszary `#3a3a3a`. Tylko w dni sesyjne GPW (dzień, w którym plik ma fazy sesji, ten sam kalendarz co faza), w weekendy i święta oba szare. Źródło godzin: GPW, "Block trades" (gpw.pl/pub/GPW/czlonkostwo/Block_trades.pdf), godziny podał właściciel, dokumentu sam nie otwierałem. Kod: `gpwBlockTradesOpen` w `core/market_clock`, test `gpw_transakcje_pakietowe_B_i_FX_godziny_i_dni_sesyjne`.
- Miejsce: napis fazy zaczyna się w tej samej kolumnie co dotąd, `B` 2 diody za nim, `FX` 2 diody za `B` (1, gdy brakuje miejsca przed ikoną pogody). Przy najdłuższym napisie "PRZED ZAMK." (41 diod) i temperaturze -3 jest zapas, przy temperaturze szerokiej (np. -13) znaczniki dochodzą do ikony pogody bez odstępu. Podgląd 8:40, 9:30, 12:00, 17:10, 18:00 (z ikoną WiFi i bez): `docs/img/dzien_pasek_gpw_b_fx.png`. Mock nie ma faz PRZED ZAMK. i DOGRYWKA, więc ich nie ma na podglądzie.
- Ikona WiFi ma 7x5 diod (trzy łuki, kropka, ukośna kreska), pomarańczowa `#ff8a1a`; rogi jak wcześniej, z wyjątkiem ekranu Notowania: tam stoi w miejscu ikony pogody (w pasku nie ma wolnych 9 kolumn) i na czas braku WiFi ją zasłania.
- Zmiana 4.12.2026 (wieczór): ikona WiFi bez przekreślenia, zwykła (dwa łuki i kropka, 11 diod; trzy łuki w 7x5 zlewały się w plamę), mruga na przemian pomarańczowym `#ff8a1a` i czerwonym `#ff2020`, okres 1,6 s. Pojawia się po 60 s bez WiFi. Podgląd: `docs/img/wifi_ikona_ekrany.png`, powiększenie `docs/img/wifi_ikona_powiekszona.png`.

### Kolor ceny na pasku i plan ekranów (4.12.2026)

- Cena na pasku Notowań jest **biała**, gdy pochodzi z dzisiejszej sesji, i **przygaszona szara `#a0a0a0`**, gdy to poprzednie
  zamknięcie. Dzień sesji to data notowania w pliku porównywana z dzisiejszym dniem warszawskim (`isCurrentSessionPrice`
  w `core/screens/day_screen.cpp`, test `notowania_kolor_ceny_wedlug_sesji`). Skutek: o 8:00 WIG, WIG20, mWIG40, sWIG80, DAX,
  MDAX i STOXX600 są szare, od pierwszej ceny po 9:00 białe (DAX, MDAX, STOXX600; **WIG, WIG20, mWIG40 i sWIG80 dopiero po
  sesji**: GPW Benchmark publikuje ich wartości ok. 18:00-19:45 UTC, więc szare są prawie cały dzień sesji, `docs/03_dane.md`); SPX i NASDAQ szare do pierwszej ceny po 15:30 (NASDAQ (^NDX) i
  NIKKEI (^N225) idą od 4.12.2026 z Yahoo jak SPX, FRED jest zapasem z datą poprzedniego dnia, więc przy awarii Yahoo są szare); w weekend i
  święta wszystko szare. Kursy walut (NBP, EBC) bieleją po dzisiejszej publikacji (NBP ok. 12:00, EBC ok. 16:00).
  Złoto, srebro, ropa: białe przy dzisiejszej dacie notowania. Kryptowaluty handlują całą dobę: białe, dopóki dane
  nie są starsze niż godzina (liczone od czasu zbudowania pliku).
- Kolory zmian M, W, D bez zmian. Zmiana D jest zawsze liczona od zamknięcia sesji poprzedzającej sesję ceny (Yahoo:
  `regularMarketChangePercent`, GPW: dwa ostatnie zamknięcia), więc przygaszona cena ma zmianę z poprzedniego dnia.
- Wyjątek: kolor żółty (błąd źródła albo odmowa dostępu) ma pierwszeństwo.
- **Plan ekranów:** tablica domyślnie pokazuje tylko Notowania, także w nocy (jasność nocna według planu jasności).
  Mapa, niebo, Układ, F5 i Mandelbrot tylko na żądanie z pilota. Ustawienie "Pokazuj tylko Notowania" w portalu (Plan
  ekranów) można odznaczyć, wtedy wraca pełny plan doby z tabeli wyżej. Godziny własnego planu ustawi właściciel później (C10).

### Cieniowanie morza (4.12.2026, zadanie 6)

Dawny ocean był gradientem szerokości (`ocean_t` do `ocean_p`) z jasnym pasem szelfu przy każdym lądzie. Przy 6 bitach bez ditheringu gradient dawał pasy (kanał B spadał o 13 kodów), a pas szelfu cień wokół lądu. Teraz: jedna jednolita głęboka woda i dwa poziomy płycizn z prawdziwej batymetrii ETOPO 2022 (NOAA NCEI). Mediana głębokości wody w diodzie (24x24 próbki) płytsza niż 200 m daje jaśniejszy szelf, płytsza niż 60 m jeszcze jaśniejszy kolor. Kolory są dobrane do poziomów 6 bitów (`poziom6` w `tools/mapy/mapa_v2.py`): to, co w podglądzie, jest tym, co pokaże panel. Dzięki temu płytko jest tylko tam, gdzie naprawdę płytko: Morze Północne, Bahamy, Arafura, Sunda, Morze Żółte, Beringa, Antarktyda. Kolory: głęboka (0,53,114), szelf (34,86,168), płytko (34,129,190), wszystkie po zaokrągleniu do poziomów 6 bitów. Odniesienie: zdjęcie NASA Blue Marble ma głęboki ocean prawie jednolity (średnio 25,36,61 od równika do 50 stopni szerokości), jaśniejsze i bardziej zielone są tylko płycizny (Morze Północne 26,49,72, Bahamy 28,58,75), więc gradient szerokości nie wynikał z zdjęć. Liczby: 4826 diod wody, w tym 382 szelfu (poniżej 200 m) i 203 płytkich (poniżej 60 m). Podgląd przed i po: `docs/img/morze_przed_po.png` (`tools/mapy/porownanie_morza.py`). Zmierzch (kolor dnia o połowę ciemniejszy) i noc bez zmian. **Wygląd na panelach do oceny na sprzęcie** (jasność głębokiej wody, czytelność płycizn przy 6 bitach).

### Noc na mapie, światła miast (5.12.2026, decyzja właściciela)

Po obejrzeniu obrazków: świeci tylko górne ok. 5% diod lądu nocą według jasności z Black Marble 2016 (169 z 3366 diod lądu), reszta lądu ciemna, bez brązowej mgły. Poziom 1 ciepły pomarańcz #b06a18 (większość świecących), 2 jasny złoty #f0a830 (górna czwarta świecących), 3 ciepła biel #ffe6b0 tylko dla 17 największych metropolii (Londyn, Paryż, Moskwa, Kair, Delhi, Mumbaj, Pekin, Szanghaj, Tokio, Seul, Nowy Jork, Los Angeles, Meksyk, São Paulo, Buenos Aires, Stambuł, Dżakarta). Generator: `tools/mapy/noc.py` (UDZIAL_SWIECACYCH, METROPOLIE), kolory: `kCityLight` w `core/screens/map_screen.cpp`. Obrazek przed i po: `docs/img/mapa_noc_przed_po_5_12.png`.

## Świeżość wartości (5.12.2026, decyzja właściciela)

Jedna reguła dla paska notowań i rentowności 10Y, wg kalendarza rynku danej wartości. Pipeline liczy chwile i wpisuje je do
`dane.json` (`szara_od_utc`, dla rentowności także `zolta_od_utc`; `pipeline/swiezosc.py`), a tablica porównuje z nimi swój
zegar, więc kolor zmienia się o właściwej porze także między odświeżeniami pliku.

- **Biała:** wartość z ostatniej zakończonej sesji (albo bieżąca w trakcie sesji); trzyma się do początku następnej sesji.
  NASDAQ po zamknięciu w piątek jest biały przez noc, sobotę i niedzielę, aż do otwarcia w poniedziałek 15:30.
- **Szara (ciepła, `#b0a690`, `color::kWarmGray`):** następna sesja się zaczęła (albo minęła pora następnej publikacji),
  a nowej wartości jeszcze nie ma: o jedną sesję w tyle.
- **Żółta z datą F3 (tylko rentowności):** o dwie sesje w tyle lub więcej. Wartości miesięczne bez zmian: żółte z datą.
- **Tolerancja (6.12.2026):** pasek przechodzi na szaro dopiero po otwarciu (albo fixingu) plus typowe opóźnienie źródła plus
  5 minut (`pipeline/opoznienia_publikacji.json`: `notowania_min`, `margines_min`: Yahoo USA 5 min, Yahoo poza USA, GPW
  Benchmark i kontrakty 20 min wg właściciela, NBP 10, EBC 5). Wartości 20 min są prowizoryczne: historia "Pierwszej ceny dnia"
  ma za mało próbek, pomiar po poniedziałku 7.12 ok. 9:30. Rentowności: opóźnienie publikacji plus te same 5 minut.
- **Moment przejścia na szaro:** indeksy i kontrakty: otwarcie następnej sesji giełdy (kalendarz świąt i czas letni z
  `exchange_calendars`); kursy NBP: fixing ok. 12:00 następnego dnia roboczego GPW, EBC: ok. 16:00 następnego dnia
  roboczego Xetra; rentowności: zamknięcie następnej sesji kraju plus typowe opóźnienie publikacji źródła
  (`pipeline/opoznienia_publikacji.json`, mediana pomiarów z historii automatu 29.11-5.12.2026, próbki krótkie, do
  poprawienia po dłuższym pomiarze; źródła publikujące następnego dnia roboczego mają termin przesunięty z weekendu
  i świąt na następny dzień sesji). PL (BondSpot, tylko drugi fixing po 16:00 UTC, audyt A3 i N4): opóźnienie +1,0 h od
  zamknięcia GPW (dawniej -5,5 h, czyli pora wstępnego fixingu), więc rentowność Polski z piątku jest biała przez cały
  poniedziałek do 17:05 UTC (18:05 czasu warszawskiego zimą), a nie do 10:35 UTC; test `pipeline/testy/test_swiezosc.py` i
  `swiezosc_rentownosci_biala_szara_zolta_wg_terminow_z_pliku` w `tests/test_dane.cpp`. Kryptowaluty: biała, gdy dane młodsze niż godzina, inaczej szara.
- Kolory zmian M, W, D bez zmian. Żółty kolor awarii źródła ma pierwszeństwo. Bez pól `szara_od_utc` (dane przykładowe,
  stary plik, kraje miesięczne) działają dawne reguły (dzień notowania dla paska, 2 dni robocze dla rentowności).
- **Okna odświeżania:** automat odświeża dane tuż po otwarciu każdej sesji rynku z paska poza GPW (punkty +2, +7, +15, +30 minut),
  po każdym fixingu (NBP, EBC) i po typowej godzinie publikacji rentowności każdego kraju z dziennym źródłem
  (`pipeline/okna_otwarcia.py`, `docs/09_odswiezanie.md`).

## Kolory dla osoby słabo rozróżniającej barwy (5.12.2026, decyzja właściciela, odstępstwo od makiet)

Powód: czerwony i zielony zlewają się, a szary obok niebieskiego wygląda jak niebieski. Szary `#7a7a7a` (luminancja względna Y 0,195) i sekundy `#3a7fc0` (Y 0,199) mają tę samą jasność. Podgląd przed i po (diody, jasność 100%, noc 25% z 6 bitami, symulacja deuteranopii): `docs/img/kolory_przed_*.png`, `docs/img/kolory_po_*.png`, `docs/img/kolory_po_deutan.png` (skrypt `tools/podglad/kolory_przed_po.py`). To symulacja, wygląd na panelach do sprawdzenia na sprzęcie.

**Beż zamiast szarego** (`color::kBeige` `#b09a7a`, Y 0,337: 1,7 raza jaśniejszy od sekund, ΔE CIELAB do sekund 62 wobec 40 dla szarego; od głównego błękitu `#5ab4ff`, Y 0,420, różni się odcieniem, nie jasnością):

| Miejsce | Było | Jest |
|---|---|---|
| Notowania: `STOPA`, `10Y`, `ZM. 1M` (`day_screen.cpp`, drawDayScreen) | `#7a7a7a` | `#b09a7a` |
| Notowania: litery `M W D`, zmiana zerowa, `ATH -x%` w pasku | `#7a7a7a` | `#b09a7a` |
| Notowania: napis z dwóch kresek i kropka fazy przed pierwszym pobraniem | `#7a7a7a` | `#b09a7a` |
| Niebo: etykiety CHMURY, WILGOTN., PKT ROSY, SEEING, PRZEJRZ., napis z dwóch kresek, `BRAK DANYCH` (`sky_screen.cpp`) | `#7a7a7a` | `#b09a7a` |
| Niebo: `NOC ASTR.`, `CIEMNE NIEBO`, napis z dwóch kresek | `#7a7a7a` | `#b09a7a` |
| Układ: `VOYAGER 1`, `WIDAC:`, `BRAK PLANET` (`solar_screen.cpp`) | `#7a7a7a` | `#b09a7a` |

Już w beżu (bez zmian): data na Notowaniach i Mapie, napisy Heat. Szare zostają tam, gdzie obok nie ma niebieskiego: `B/D` w wierszach krajów, kropka braku danych F8, `MANDELBROT`, płaskie strzałki i `BRAK 10Y` (`#4a4a4a`). Uwaga: beż jest bliski ciepłej szarości ceny sprzed jednej sesji (`#b0a690`, ΔE 8,7), więc litery M W D obok takiej ceny mają podobny odcień.

**Kształt obok koloru:**

- Kropka giełdy przy kraju (Notowania, wiersze PL, US i rotacja): 3x3 (x 22-24, te same wiersze). Otwarta: pełny kwadrat (zielony), zamknięta: krzyżyk z 5 diod (czerwony), brak kalendarza: kreska w środku (szara). Stany w kodzie są trzy, osobnej przerwy nie ma. Kropka fazy GPW w nagłówku ma obok napis, bez zmian.
- Oceny nieba (CHMURY, WILGOTN., PKT ROSY, SEEING, PRZEJRZ.): znak 3x3 w kolumnie x 72-74, między etykietą a wartością: zielony pełny kwadrat, żółty kreska, czerwony krzyżyk. Werdykt słowny (SWIETNE ... ZLE) i `n/10` bez zmian, bo niosą sens słowem.
- Strzałki zmian (stopa, 10Y) już mają kształt: trójkąt w górę, w dół, kreska dla zera; liczby mają znak. Domyślna paleta zmian zostaje zielony i czerwony (kształt wystarcza). Paleta "cyjan i pomarańcz" (`changePalette` 1, pilot) ma dużo lepszy kontrast dla deuteranopii (audyt: ΔE 92 kontra 25), ale zmienia charakter ekranu, więc włączenie to decyzja właściciela.
- Miejsca, gdzie czerwony i zielony nadal są głównym sygnałem, ale towarzyszy im znak lub słowo: kolor liczb zmian (znak + lub -), strzałki ruchu Księżyca i Słońca na niebie (kierunek strzałki i godzina), wartości ocen (znak 3x3). Heat: kafelki wzrost i spadek to niebieski i czerwony (etykieta ze znakiem), słaby wzrost `#34465e` i zero `#3c3048` są prawie nie do odróżnienia (audyt R7), do decyzji przy akceptacji makiety Heat; nie zmieniane.

Wzorce golden: zmienione `dzien_*` (32), `niebo_*` (35), `uklad_*` (5). Beż w Niebie i Układzie oraz znaki ocen: `tools/podglad/odstepstwa.js`. Dzień to migawki rdzenia (`tools/golden/migawki.py`).

## Znane ograniczenia (5.12.2026)

- **Wschód i zachód Księżyca na ekranie nieba (F3):** różnią się od JPL Horizons do ok. 3,4 min (audyt E, 30 zdarzeń: najgorsze 3,36 min, średnio 1,21 min). Przyczyny: uproszczony wzór pozycji Księżyca (błąd do 0,21 st.) i próg 0,13 st. na wysokości geocentrycznej zamiast paralaksy. Do tego siatka wyszukiwania co 6 min może dołożyć do 6 min. Decyzja właściciela (5.12.2026): zostaje tak, paralaksy ani siatki nie poprawiamy. Faza Księżyca (napis w procentach) jest dokładna, do 0,18 punktu procentowego.

## Voyager: kotwica modelu (5.12.2026, decyzja właściciela)

Licznik dalej pokazuje wszystkie cyfry i kręci się co sekundę. Odległość = pomiar z dane.json + (model(t) - model(czas pomiaru)) z prędkością radialną `kms` z pomiaru zamiast prędkości modelu: `km + kms * dt + (model(t) - model(tf) - v_modelu(tf) * dt)`. Czyli model daje tylko krzywiznę (zmienną prędkość od ruchu Ziemi po orbicie), a poziom i prędkość biorą się z pomiaru. Kod: `voyagerDistanceKm` (bez stanu) i `voyagerCounterKm` (ze stanem w `RenderCache::voyager`) w `core/screens/solar_screen.cpp`. Brak pola `kms` (0) kotwiczy sam model, prędkością modelu.

Pomiar liczb: JPL Horizons, tabela obserwatora, `delta` i `deldot`, krok 3 h od 1.11.2026 do 1.01.2028, pomiar z każdej chwili siatki ekstrapolowany prawdziwą funkcją rdzenia (km zaokrąglone do 1, kms do 4 miejsc, jak w dane.json). Błąd względem Horizons (km):

| wiek pomiaru | maksimum | mediana | dawna prosta z `kms` (maksimum) |
|---|---|---|---|
| 3 h | 28 | 12 | 302 |
| 6 h | 61 | 25 | 1 186 |
| 24 h | 367 | 145 | 18 721 |
| 3 doby | 2 131 | 773 | 167 977 |
| 5 dób | 5 223 | 1 913 | 466 233 |
| 7 dób | 9 571 | 3 528 | 913 293 |
| 10 dób | 18 253 | 6 643 | 1 862 235 |

Sam model bez kotwicy: od 1,27 do 3,32 mln km nad `delta` (mediana 2,73 mln km).

**Wygaśnięcie: 7 dób (`kVoyagerFixMaxDays`).** Kryterium: błąd do 10 000 km, czyli pierwsze 6 z 11 cyfr licznika zgodne z Horizons. Błąd rośnie mniej więcej z kwadratem wieku i przekracza 10 000 km po ok. 7,2 doby (interpolacja liniowa między 6,5 doby: 8 362 km a 7,0 doby: 9 571 km, dalej nie mierzone gęściej), więc 7 dób to największa pełna liczba dób w kryterium. Próg 10 000 km to mój wybór, nie wynik z danych; dla innego progu trzeba zmienić stałą (tabela wyżej). Kotwica nadal bije sam model wielokrotnie (130 do 340 razy przy 7 dobach), ale cyfry po szóstej przestają się zgadzać. Zbieżne z pipeline: `wyrozumialosc_h=24 * 6` (stary pomiar zostaje w pliku do 6 dób).

**Skok przy zmianie pomiaru.** Pipeline odświeża Voyagera co najwyżej co 20 h (`co_ile_h=20`), więc nowy pomiar zastępuje stary zwykle po 20 do 24 h; surowa różnica między nowym pomiarem a ekstrapolacją starego to błąd ekstrapolacji: **najwyżej 367 km** (maksimum z całego okresu przy 24 h, dawniej 18 721 km). Najgorszy przypadek (pomiar zastąpiony tuż przed wygaśnięciem, po 7 dobach): 9 571 km. Pokazywana wartość i tak nie skacze: licznik (`voyagerCounterKm`) przy zmianie pomiaru liczy, co pokazałby stary, i oddaje różnicę liniowo w czasie `2 * |różnica| / prędkość` (prędkość radialna z pomiaru, nie mniej niż 5 km/s), czyli przy połowie prędkości, gdy musiałby się cofnąć, a przy półtorej, gdy musi nadrobić. Dla 367 km to ok. 40 s, dla 9 571 km ok. 20 min. Dodatkowo strażnik: wartość nigdy nie jest mniejsza od ostatnio pokazanej; czas wstecz o więcej niż 5 s zaczyna licznik od nowa. Przy wygaśnięciu pomiaru (7 dób) i przy powrocie pomiaru po przerwie model jest o 1,3 do 3,3 mln km nad kotwicą, więc ta różnica rozkłada się na ok. 1,5 do 5 dób (2 razy różnica przez prędkość) w ten sam sposób (bez cofania).

**Zasięg pomiaru.** Liczby dotyczą okresu 1.11.2026 do 1.01.2028 (później nie sprawdzano). Stan licznika żyje w `RenderCache` (tablica i symulator); bez pamięci (`cache == nullptr`, część testów) liczy się wartość bez płynnej korekty. Na sprzęcie nieuruchomione.

## WIG20 i MAG 7 (ekrany OMOWIEN, 5.12.2026, poza planem doby)

Dwa ekrany z zaakceptowanych makiet (`docs/14_spolki_makiety.md`, wzorzec: `tools/podglad/makieta_spolki.js`): `Screen::kWig20` i `Screen::kMag7` (`core/screens/spolki_screen`), dane z `spolki.json` (format: `docs/03_dane.md`). Dostępne tylko z wyboru w pilocie (grupa OMOWIENIA, wiersze `omowienia.wig20` i `omowienia.mag7` w `core/screen_choice.cpp`), nie ma ich w planie doby, w "następny" i "poprzedni" ani w poleceniu "pokaż ekran" (odrzucane, bo bez danych pokazałyby `BRAK DANYCH`; wybór sprawdza dane). Przycisk jest aktywny, gdy wczytany `spolki.json` ma pozycje danego ekranu; na tablicy, dopóki firmware go nie pobiera, jest nieaktywny z powodem "brak danych", w symulatorze plik z paczki (`mock/spolki.json`) jest wczytany.

- Układ i kolory dokładnie jak w makietach (nagłówek z zegarem i sekundami, kreska sekundnika y=14, tracker Y M W D, siatka 4x5 w F3 bez strzałek, MAG 7: dwie kolumny 4+3 z paskiem 1M +-15% i białą kreską poza skalą, `M7 21.2 BLN $` w F3, pasek na dole `TICKER kurs Y M W D ATH`, `TERAZ`, `DYW`, `B/D`, `Z dd.mm`). Znak `$` dodany do F3 w `tools/podglad/rdzen_makiety.js` (jak `&`), czcionki wygenerowane na nowo.
- Świeżość jak na Notowaniach, tylko na danych (czas kursów w nagłówku, kurs na pasku, kapitalizacja M7): biało po zamknięciu ostatniej sesji, ciepły szary `#b0a690` o jedną sesję w tyle, żółty `#ffc400` z datą przy dwóch sesjach i więcej (znaczniki z pliku: `szara_od_utc`, `zolta_od_utc`).
- Pasek na dole przewija się z prędkością 22 diod/s (`kSpolkiTickerSpeed`), niezależną od pauzy i tempa paska z pilota (te dotyczą tylko ekranu Notowania).
- Ikona braku WiFi: w nagłówku, x=84 y=1 (`kSpolkiWifiX`), test pilnuje, że nie nachodzi na tekst czasu kursów ani na zegar. Wyjątek: gdy czas kursów ma żółtą datę (WIG20 po dwóch sesjach bez nowych danych), tekst sięga x=88 i ikona zasłania jego koniec, bo wolnego miejsca w nagłówku jest wtedy za mało.
- Odstępstwa od makiety (nie ma ich w makiecie, bo dane przykładowe ich nie mają): brak kursu na pasku to `B/D` (biały F5); brak zmiany 1M w MAG 7 to `B/D` w F3 zamiast paska; pusty plik lub brak planszy to napis `BRAK DANYCH`. Dzień tygodnia w czasie kursów jak w makiecie (`SB` dla soboty, nie `SO` jak w heat mapach).
- Testy: `tests/test_spolki.cpp` (parser, kolory szary i żółty, znaki, B/D, DYW, TERAZ, Diagnostyka, wybór w pilocie, ikona WiFi) oraz porównanie 10 klatek co do diody z makietą (`tests/gen/spolki.js` liczy wzorce kodem makiety na danych przykładowych: świeże, szare, żółte, DYW, dwa momenty paska, przejście paska przez koniec obiegu). Wzorce golden istniejących ekranów bez zmian.
- **Niesprawdzone:** wygląd na panelu P5 (kontrast F3, strzałki 3x2, bliskość `#b0a690` i `#b09a7a`), czas klatki na ESP32 (pasek liczony od nowa co klatkę, w tym próbny przebieg poza ekranem jak na Notowaniach), kompilacja firmware (ten commit nie zmienia plików firmware poza wygenerowaną stroną pilota z nazwami ekranów w Diagnostyce).
## Ekran KALENDARZ (5.12.2026)

Rdzeń ekranu w trzech widokach (DZIEN, TYDZIEN, MIESIAC) wg zaakceptowanych makiet (`docs/15_kalendarz_makiety.md`, wzorzec `tools/podglad/makieta_kalendarz.js`). Kod: `core/screens/calendar_screen`, dane `core/calendar_data` (plik `kalendarz.json`, format w `docs/03_dane.md`). Poza planem doby: dostępny z pilota (grupa KALENDARZ, trzy przyciski; widok to `Settings::calendarView`, ustawia go wybór w `withRemote`) i w symulatorze (ekran "Kalendarz" plus lista "Widok kalendarza"). Przycisk jest aktywny, gdy wczytano `kalendarz.json`; **na tablicy plik nie jest jeszcze pobierany** (firmware tego nie robi), więc na prawdziwej tablicy przyciski pokażą "brak danych", tak jak heat mapy bez pobierania. "Następny" i "poprzedni" w pilocie omijają kalendarz.

- **Zegar ekranu:** strona widoku dnia, kolumna tygodnia i komórka miesiąca zmieniają się co 6 s (`kCalendarPageMs`), liczone z czasu, od kiedy ekran jest widoczny (w makietach strony były zamrożone na wybranej sekundzie; w testach zegar ekranu to 0, 6000, 12000 ms).
- **DZIEN:** dziś, potem jutro (data kalendarzowa +1, także z piątku na sobotę), 4 zdarzenia na stronie, licznik stron obok daty. Odliczenie do najbliższego zdarzenia ważności 3 (z godziną, bez gwiazdki) stoi w kolumnie WYN tego zdarzenia, a gdy go nie ma na stronie, w drugiej linii z prawej (wtedy nagłówki POP i WYN znikają). Odliczenie liczone w pełnych minutach: w minucie publikacji go już nie ma, wiersz miga co sekundę (tło na parzystych sekundach). Po publikacji WYN zielony albo czerwony wg różnicy do POP (pierwsza liczba w tekście), ze strzałką; brak liczby: biały i kreska. Banki: "POP>WYN".
- **TYDZIEN:** PN-PT, dwa zdarzenia na kolumnę, przełączanie co 6 s z licznikiem kolumny, miniony dzień ciemnym bezem. Od soboty i niedzieli pokazany jest nadchodzący tydzień (decyzja moja, makieta tego nie rozstrzyga).
- **MIESIAC:** siatka dni roboczych bieżącego miesiąca (do 5 wierszy), jedna etykieta na dzień, przełączana co 6 s, kropki przy komórce (do 4). Zdarzenie bez etykiety miesiąca (pole `miesiac` puste, np. konferencja NBP) nie ma miejsca w siatce, jest w widoku dnia i tygodnia.
- **Znaki F3** `>` `?` `*` dodane do czcionki rdzenia (`tools/podglad/rdzen_makiety.js`, jak `&`).
- **Odstępstwa od makiety:** (1) data w nagłówku bierze prawdziwy miesiąc (makieta miała wpisane ".12"); (2) wartość WYN jutrzejszego wiersza jest pokazywana dopiero po publikacji (makieta porównywała samą godzinę z godziną teraz, bez dnia; w golden nie ma takiego wiersza, więc obrazy są identyczne); (3) kropki wielu zdarzeń w miesiącu urywają się na 4 (makieta rysowała tyle, ile zdarzeń).
- **Wzorce golden:** 14 obrazów z makiety w `tests/golden/kalendarz/` (`python tools/golden/kalendarz.py`, `--sprawdz` w `tools/testy.py`), rdzeń identyczny co do diody. Dane tych wzorców to `zdarzenia.json` z konwertera bez sześciu pozycji YAML, których makieta nie pokazuje (RPP, konferencja NBP, trzy HICP, PKB strefy euro 7.12). Przykładowy mock dla symulatora (`mock/kalendarz.json`) ma wszystkie pozycje z datą, więc 17.12 i 7.12 wyglądają tam inaczej niż na obrazach.
- **Na sprzęcie nieuruchomione.** Nie sprawdzone: czy ciemny beż `#6e6250` jest czytelny na panelu P5, czas klatki, wygląd migania.

### Pobieranie plików WIG20, MAG 7 i KALENDARZ w firmware (5.12.2026; na sprzęcie nieuruchomione)

Tablica pobiera `spolki.json` i `kalendarz.json` z prywatnego repo (ten sam token z portalu), osobnymi połączeniami po `dane.json` (`docs/09_odswiezanie.md`, sekcja "Pliki dodatkowe"). Do wczytania pliku przyciski WIG20, MAG 7 i KALENDARZ w pilocie są nieaktywne ("brak danych", a do pierwszej odpowiedzi serwera o tym pliku "czekam"); po wczytaniu stają się aktywne, a świeżość (biała, szara, żółta z datą) liczy rdzeń z pól `szara_od_utc` i `zolta_od_utc` w pliku. Ostatni dobry plik leży w pamięci nieulotnej i wraca po restarcie. Diagnostyka pilota ma wiersze "Pobieranie spolki.json" i "Pobieranie kalendarz.json" (ostatnia próba, wynik 200, 304, błąd, odłożone z powodem pamięci, rozmiar, plik na tablicy, następna próba), wiersz o spółkach z zamrożoną serią lub bez danych oraz pozycje kalendarza bez daty.

