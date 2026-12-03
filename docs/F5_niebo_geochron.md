# F5 Swieta: niebo jak geochron (specyfikacja do wdrozenia)

Stan: zatwierdzone i zaprogramowane 01.12.2026 (decyzje do punktu 15 i roznice wobec rdzenia: sekcja F5 w `01_ekrany.md`). Makieta: `design/finalna/F5_niebo_geochron.html` (samodzielna strona z suwakiem czasu), kod: `design/finalna/zrodla_js/geo_scene.js` i `geo_astro.js`, wzorce: `design/finalna/podglad_niebo/`.

Makieta jest wzorcem piksel w piksel tak jak pozostale. Przenies logike do C++ i porownaj z PNG z punktu 14. Gdzie cos nie da sie zrobic na sprzecie, pokaz w symulatorze i zaproponuj zmiane.

## 0. O co chodzi

Obecny F5 to stala noc: ten sam granat, Ksiezyc zawsze w tym samym miejscu, gwiazdy wymyslone. Nowa wersja pokazuje prawdziwe niebo nad Warszawa w chwili pokazu, w stylu geochronu: plynne przejscie dzien, zlota godzina, zachod, niebieska godzina, noc.

- **Slonce** idzie po prawdziwym lagodnym luku grudnia: wschodzi na SE ok. 7:42, w poludnie wznosi sie tylko na 14,3°, zachodzi na SW ok. 15:25 (dla 21.12).
- **Ksiezyc** wschodzi i zachodzi o prawdziwych porach, z prawdziwa faza i nachyleniem. W Wigilie 2026 jest pelnia (24.12, 02:28), a Ksiezyc wschodzi o 15:33 na NE, zaraz po zachodzie Slonca.
- **Gwiazdy i planety** sa w prawdziwych miejscach (Wenus rano na SE, Jowisz, Saturn, Orion, Wega, Kapella, Syriusz) i pojawiaja sie po kolei w miare ciemnienia nieba.
- **Swiatlo calej sceny** (snieg, domek, choinka, wzgorza) zmienia sie razem z niebem. Okna zapalaja sie o zmierzchu, a w pelnie snieg robi sie srebrny.
- Jak w poprzedniej wersji: **pada snieg**, a **Mikolaj lata na saniach**, teraz na zmiane w prawo i w lewo. Kolor sanek dopasowuje sie do swiatla (cieply o zachodzie, niebieski w nocy, srebrzysty przy pelni).
- **Balwan** stoi obok domku, oswietlony jak snieg.
- F5 pokazuje sie o :00 i :30, wiec kazdy pokaz wyglada inaczej: tabela w punkcie 13 opisuje wszystkie 31 pokazow dnia.

## 1. Zasada nadrzedna

Wszystko liczymy z **wysokosci Slonca h** (i azymutu), nigdy z godziny zegara. Dzieki temu scena sama dopasowuje sie do kazdego dnia sezonu (wschod 7:22 w dniu 1.12, 7:45 w dniu 1.01) i do lokalizacji z ustawien tablicy.

- Faza dnia: `h >= 6` dzien, `0..6` zlota godzina, `-6..0` zmierzch cywilny (niebieska godzina), `-12..-6` zeglarski, `-18..-12` astronomiczny, `< -18` noc.
- Pomocnicze wspolczynniki: `day = smoothstep(-8, 6, h)` (0 noc, 1 dzien), `dark = 1 - smoothstep(-7, 2, h)`.

## 2. Rzut nieba na ekran

Panorama od NE przez poludnie do NW, jakbysmy patrzyli przez okno na poludnie.

- `x = (az - 40) / 280 * 127`, gdzie az to azymut od polnocy przez wschod. Poludnie (180°) wypada na x = 63,5, a 1 dioda to 2,19°.
- `y = 49 - 46 * sin(h)^0.75` dla h >= 0, a dla h < 0: `y = 49 + |h| * 0,9` (pod horyzontem, zasloniete przez wzgorza, ale poswiata dziala).
- Zakres 40-320° wybralem dlatego, ze grudniowa pelnia wschodzi na azymucie ok. 41° i zachodzi na ok. 319°. Ksiezyc w pelni jest wiec widoczny od wschodu do zachodu, a Slonce chodzi po srodku ekranu (x 40-87), miedzy domkiem a choinka.
- Wykladnik 0,75 rozciaga niskie wysokosci: wschody, zachody i zmierzch, gdzie dzieje sie najwiecej, dostaja najwiecej diod. Slonce w poludnie (14,3°) jest na y = 33, Ksiezyc w pelni o 22:00 (ok. 55°) na y = 11.
- Te same wzory dla Slonca, Ksiezyca, planet i gwiazd, wiec wzajemne polozenie jest prawdziwe (z dokladnoscia do zgniecenia pionu).
- Pozycje sa zmiennoprzecinkowe. Slonce przesuwa sie o ok. 1 diode na 10 minut, a dzieki wygladzaniu brzegu tarczy (punkt 5) ruch jest plynny, bez skokow.

## 3. Astronomia

Uzyj funkcji, ktore rdzen juz ma (F2 mapa: Slonce, F3 niebo: Ksiezyc z faza i nachyleniem, F4 uklad: planety z elementow Keplera). Potrzebne wejscia:

- Slonce: azymut i wysokosc.
- Ksiezyc: azymut i wysokosc **topocentryczna** (z paralaksa ok. 1°, inaczej wschody wychodza o kilka minut za wczesnie), elongacja od Slonca, oswietlenie tarczy `k = (1 - cos(elong)) / 2`.
- Planety: Wenus, Mars, Jowisz, Saturn (azymut, wysokosc, jasnosc stala z tabeli w `geo_astro.js`).
- Ok. 40 jasnych gwiazd z katalogu w `geo_astro.js` (RA/Dec J2000, jasnosc, kolor), z uproszczona precesja.

Sprawdzone z biblioteka ephem dla 8 chwil 1.12-3.01: najwiekszy blad 0,09°, czyli 0,04 diody.

## 4. Niebo

Dla kazdej diody nieba: wysokosc i azymut z odwrotnego rzutu, potem:

1. Gradient pionowy: `mix(Horyzont, Zenit, s^0.8)`, gdzie `s = (49 - y) / 46`.
2. Poswiata od strony Slonca (takze gdy jest pod horyzontem): `g = sila * exp(-(dAz / szerokosc)^2) * exp(-max(h_piksela, 0) / (10 + 6 * (1 - day)))`, kolor `mix(kolor, Poswiata, min(0.92, g))`.
3. Pas Wenus i cien Ziemi naprzeciw Slonca (h od -5,5 do +1,5): szaroniebieski pas `#343e64` tuz nad horyzontem, nad nim rozowy `#c47696`. Na tej panoramie widac go przy krawedzi ekranu (wieczorem lewej, rano prawej).
4. Wartosci miedzy klatkami interpoluj liniowo wg h:

| h Slonca | Zenit | Horyzont | Poswiata (kolor, sila, szerokosc) | Obiekty (R G B) | Snieg (R G B) |
|---|---|---|---|---|---|
| +15° | `#1e4ea0` | `#6892c6` | `#fff0cd`, 0.16, 40° | 1.00 1.00 1.00 | 0.80 0.82 0.86 |
| +8° | `#1c4694` | `#6488b6` | `#ffe1aa`, 0.26, 40° | 1.00 0.98 0.96 | 0.80 0.82 0.85 |
| +4° | `#1c3a7a` | `#80768a` | `#ffbe6e`, 0.48, 45° | 0.95 0.86 0.80 | 0.84 0.78 0.76 |
| +1° | `#203474` | `#b07062` | `#ff8c3e`, 0.78, 50° | 0.82 0.66 0.62 | 0.80 0.66 0.62 |
| -1° | `#1e2a68` | `#a05658` | `#fa7037`, 0.82, 55° | 0.66 0.52 0.58 | 0.70 0.56 0.62 |
| -3° | `#18225c` | `#764666` | `#e65f3c`, 0.70, 60° | 0.52 0.46 0.62 | 0.58 0.50 0.68 |
| -6° | `#101c52` | `#423c70` | `#be5546`, 0.45, 66° | 0.40 0.40 0.60 | 0.44 0.46 0.70 |
| -9° | `#0b184c` | `#2c3674` | `#82465a`, 0.22, 70° | 0.35 0.37 0.58 | 0.38 0.44 0.72 |
| -12° | `#09184e` | `#2e4688` | `#503c64`, 0.08, 70° | 0.34 0.37 0.58 | 0.36 0.43 0.72 |
| -18° | `#091a52` | `#38589c` | `#503c64`, 0.00, 70° | 0.34 0.37 0.58 | 0.36 0.43 0.72 |


W nocy horyzont jest jasniejszy niz zenit (poswiata miasta), tak jak na zatwierdzonej makiecie.

## 5. Slonce

- Rysuj, gdy h > -1,5. Promien 2,3 diody (do 2,9 przy horyzoncie), brzeg wygladzony: `pokrycie = clamp(R + 0,5 - odleglosc, 0, 1)`. To daje plynny ruch o ulamki diody.
- Kolor wg h: -1° `#ff6034`, +1° `#ff964a`, +3° `#ffc674`, +6° `#ffe8ac`, +12° `#fff6de`.
- Halo o promieniu 7 diod, sila 0,35 w dzien i do 0,65 nisko nad horyzontem.
- Wzgorza zaslaniaja tarcze: Slonce znika za nimi kilka minut przed zachodem astronomicznym, tak jak w prawdziwym krajobrazie.
- Przy zachmurzeniu tarcza znika, zostaje rozmyta jasna plama (halo 11 diod), ale wciaz w prawdziwym miejscu.

## 6. Ksiezyc

- Promien 4,2 diody (artystycznie powiekszony, w skali bylby ulamkiem diody). Przy wiekszym trudno bylo uniknac kolizji z zegarem.
- Faza i nachylenie z oswietlenia kuli: dla diody tarczy `(u, v, z)` oswietlona, gdy `u * Lx + v * Ly + z * Lz > 0`, gdzie `L = (a * sin(elong), -cos(elong))`, a `a` to kierunek na Slonce **wzdluz kola wielkiego**, rzutowany na ekran (nie prosta linia do Slonca). Efekt: prawdziwa "iluzja nachylenia Ksiezyca", oswietlona strona nie celuje w Slonce na plaskim ekranie.
- W rdzeniu uzyj mapy tarczy z F3 (morza, swiatlo popielate). Makieta ma tylko trzy uproszczone plamy.
- Noc: kolor `#faf4d6`, swiatlo popielate przy sierpie ponizej 45%, poswiata 9 diod przy jasnym Ksiezycu.
- Dzien: tylko oswietlona czesc, blada (`#e2eaf6` w 60% na tle nieba), bez poswiaty. Tak Ksiezyc wyglada na dziennym niebie (np. 1-7.12 rano, 12-22.12 po poludniu).
- Zachmurzenie: przy pelnym tarcza znika, zostaje lekka poswiata.

## 7. Gwiazdy i planety

- Obiekt pojawia sie, gdy Slonce zejdzie ponizej `hv = -2,6 - 1,55 * (mag + 1)`: Wenus ok. +2,7° (widoczna juz o swicie i zaraz po zachodzie), Syriusz -1,9°, gwiazdy 0 mag -4,2°, 2 mag -7,3°. Przejscie w ciagu 1,5° wysokosci Slonca.
- Granica jasnosci (miasto): `mag <= 3,3 - 1,4 * k^1,5 * wysokosc_Ksiezyca`, wiec pelnia gasi slabsze gwiazdy.
- Ponizej 1,5° nad horyzontem nie rysujemy. Do 8° jasnosc rosnie (ekstynkcja).
- Wielkosc: mag < -1 krzyzyk (srodek + 4 sasiadow, 45-55%), mag < 0,6 srodek + slabi sasiedzi (16%), reszta jedna dioda. Plejady: 3 slabe diody.
- **Migocza tylko gwiazdy** (mocniej nisko nad horyzontem). Planety swieca rowno, tak jak naprawde.
- Rano 21.12 o 7:00 widac Wenus (-4,4 mag) na SE, Jowisza i Marsa na zachodzie. Wieczorami Saturn, Wega, Kapella, a od ok. 19:00 Orion na wschodzie.

### Pierwsza gwiazdka w Wigilie

24.12 po zachodzie Slonca (azymut Slonca > 180°, h < -0,8°) pierwszy widoczny obiekt dostaje male migajace swiatelko w ksztalcie krzyzyka. W 2026 bedzie to Wega o ok. 15:55. Przez czas, w ktorym Slonce schodzi o kolejne 6°, baner zamiast `WESOLEJ WIGILII!` pokazuje `JEST GWIAZDKA!` (napis `PIERWSZA GWIAZDKA!` ma 71 diod i nie miesci sie w banerze 72). Pokaz o 16:00 to akurat zlapie.

## 8. Krajobraz i swiatlo

Krajobraz ma materialy, a swiatlo z tabeli w punkcie 4 mnozy kolory:

| Material | Co | Zasada |
|---|---|---|
| snieg | ziemia, czapy na dachu, grzbiety wzgorz | kolor * mnoznik sniegu + Ksiezyc `k^1,3 * wysokosc * (0,20 0,22 0,24)` |
| obiekt | domek, choinka, prezenty, dym | kolor * mnoznik obiektow + Ksiezyc `(0,10 0,12 0,16)` |
| daleki las | wzgorza, sosny | jak obiekt, potem 22-37% koloru horyzontu (powietrze) |
| swiatlo wlasne | lampki, gwiazda na choince, okna | bez zmian. W dzien 80% jasnosci, w ciemnosci 1 dioda poswiaty (12%) |
| szyba | zgaszone okna w dzien | odbicie nieba `#3c567c` z odrobina zenitu |

- Okna zapalaja sie, gdy h < +3° (ok. 14:50 w grudniu), razem z cieplym odblaskiem na sniegu.
- **Sanie** (punkt 8a).
- **Balwan** stoi przy domku od strony srodka ekranu (w ukladzie zamienionym x 29-39, stopy na linii sniegu, 11 x 14 diod, wzor `SNOWMAN` w `geo_scene.js`). Bialy ma material snieg, wiec swieci tym samym swiatlem co ziemia (rozowy o zachodzie, niebieski w nocy, srebrny przy pelni). Prawa strona cieniowana `#cedcee`, marchewka `#ff8a1e`, szalik `#d4141f`, kapelusz `#202028`, rece z patykow. Po zapaleniu okien u jego stop pojawia sie cieply odblask.
- Fajerwerki 31.12 i 1.01 tylko po zmroku (h < -4°).
- **Proponowany uklad: domek z lewej, choinka z prawej** (lustrzane odbicie warstwy krajobrazu, bez tekstow). Powod: wieczorem, kiedy F5 jest najciekawszy, Ksiezyc i Orion wschodza po lewej (E, NE). Przy choince z lewej pelnia w Wigilie siedzi za choinka od ok. 17:00 do 20:00, a nad nizszym domkiem wschodzi ladnie zza komina. W makiecie jest przelacznik do porownania.

## 8a. Sanie

- Przelot jak dotad (24 s cyklu, 15,5 s lotu; w dni swiateczne 14 s i 9,5 s), ale **co drugi przelot w przeciwna strone**: parzysty z lewej na prawo na wysokosci y = 17, nieparzysty z prawej na lewo na y = 13 (zeby sie nie powtarzalo). Przy "bez przerwy" kierunek zmienia sie po kazdym przelocie.
- Przy locie w lewo cala grupa (sanie, renifery, lina, iskry) jest odbita w poziomie: renifery prowadza w lewo, iskry zostaja z prawej, za saniami. Szerokosc grupy 56 diod, start i koniec poza ekranem.
- **Kolor wg swiatla**: kolory sprite'ow razy mnoznik obiektow z tabeli w punkcie 4, przeskalowany tak, zeby najjasniejszy kanal mial co najmniej 0,8 (Mikolaj zawsze czytelny, ale w odcieniu otoczenia). Przy Ksiezycu w ciemnosci dochodzi srebro: `mix(swiatlo, (0,86 0,90 0,98), 0,6 * swiatloKsiezyca * dark)`. Przyklady: dzien `1,00 1,00 1,00`, zachod `0,80 0,66 0,70`, swit `0,80 0,64 0,72`, noc bez Ksiezyca `0,47 0,51 0,80`, noc przy Ksiezycu 90% `0,68 0,73 0,90`.
- Wlasne swiatlo bez zmian: nos Rudolfa, iskry, a po zmroku takze zlota lina.

## 9. Pogoda

| Pogoda | Zachmurzenie | Co widac |
|---|---|---|
| pogodnie | 0 | wszystko |
| przejasnienia | 55%, chmury klebiaste z szumu, dryf ok. 1,5 diody na 10 s | brzegi chmur od strony Slonca biora kolor poswiaty (zachody!), gwiazdy tylko w przerwach |
| zachmurzenie | 95% | niebo szare z odrobina koloru zmierzchu, Slonce i Ksiezyc jako rozmyte plamy |
| snieg | 100% + platki | jak zachmurzenie, platki w kolorze swiatla (biale w dzien, niebieskawe w nocy) |
| deszcz | 100% + kreski | jak zachmurzenie |
| mgla | 85% + mgla na krajobrazie | wzgorza prawie znikaja, blizsze rzeczy przygaszone |

**Platki sniegu padaja zawsze**, jak w poprzedniej wersji: 62 przy pogodzie snieg, 30 przy kazdej innej, oprocz deszczu (wtedy krople). Kolor platkow wg swiatla: bialy w dzien, niebieskawy w nocy.

W rdzeniu zamiast tych 6 stanow uzyj chmur z 3 warstw, ktore ma juz F3. Przy prawdziwych danych trzeba sie liczyc, ze w grudniu przewaza zachmurzenie, wiec najczesciej zobaczysz wersje z rozmytym Sloncem. Do decyzji: czy F5 ma brac prawdziwe zachmurzenie, czy zawsze pokazywac pogodne niebo.

## 10. Teksty

- Zegar, sekundnik, data i temperatura zawsze na wierzchu.
- Gdy `day > 0,35`: cien 1 diody `#0a1a3c` w prawo i w dol, data i sekundnik na bialo / `#d8eaff` (na jasnym niebie `#bcd8ff` znikal).
- Odliczanie na dole: w dzien `#c40f1a` (ciemniejsza czerwien na bialym sniegu), w nocy `#ff3a40`. **Zmienione 3.12.2026 (decyzja właściciela):** napis jest teraz jasnobursztynowy (`#ffe9a8`) na ciemnogranatowej podkładce (`#0a1a3c`) z czerwonym obramowaniem (`#c4121c`), patrz `docs/01_ekrany.md`.
- Ksiezyc wieczorem przechodzi przez gorny lewy rog (np. 24.12 o 21:00 tuz za data). Tekst ma pierwszenstwo, Ksiezyc zostaje pod nim.

## 11. Jasnosc i prad

- Pomiar jak w symulatorze (pelna biel 17,5 A, gamma 2,2). Kalibracja: obecny F5 wychodzi w tym modelu 5,0-5,1 A, zgodnie z Twoim szacunkiem 4,6-5,3 A.
- Nowy F5 przy 100% jasnosci (z balwanem i padajacym sniegiem): noc 2,6-2,8 A, zmierzch 2,1-2,7 A, zlota godzina 3,4-4,0 A, dzien 4,3-4,9 A. Nocna scena jest wiec lzejsza niz obecna (ciemniejszy snieg bez Ksiezyca), dzien podobny.
- Przy jasnosci z planu doby (20% w dzien, 8% w nocy) to ok. 1 A i mniej, wiec limit 3,5 A sceny nie przyciemnia. Przy 100% limit przygasi dzien do ok. 72%, tak jak dotad.
- Rytm jasnosci jest juz w samej scenie (niebo i snieg). Nie dodawaj osobnego sciemniania F5, plan doby i limit wystarcza.

## 12. Wydajnosc na ESP32-S3

- Niebo zmienia sie bardzo wolno (Slonce 0,1 diody na minute). **Licz warstwe nieba i oswietlenia krajobrazu raz na 10 s** i trzymaj w buforze (128 x 64 x 3 B = 24 KB, PSRAM).
- Co klatke (20 kl./s) tylko: migotanie gwiazd, sanie, platki, lampki, dym, gwiazdka, baner.
- Tablice pomocnicze: azymut dla kazdej kolumny (128), wysokosc dla kazdego wiersza (64), `exp` przez tablice. Pozycje cial niebieskich tez wystarczy liczyc co 10 s.
- Cel: ponizej 5 ms na klatke poza przeliczeniem nieba.

## 13. Kazdy pokaz w ciagu dnia (co 30 minut)

Pogodnie, uklad zamieniony, bez sanek (sanie zmieniaja prad o ok. 0,1-0,2 A). Pozycje w diodach (x, y). Zenit, horyzont i snieg to wartosci z tabeli w punkcie 4 dla danej chwili.

### 24.12.2026 (Wigilia, pelnia)

| Godz. | Slonce h | Faza | Slonce (x, y) | Ksiezyc (x, y), oswietl. | Zenit | Horyzont | Snieg (mnoznik) | Prad 100% |
|---|---|---|---|---|---|---|---|---|
| 07:00 | -6.4° | zmierzch zeglarski | pod horyzontem | (118, 37), 100% | `#0f1b51` | `#3f3b71` | 0.43 0.46 0.70 | 2.3 A |
| 07:30 | -2.6° | zmierzch cywilny, niebieska godz. | pod horyzontem | (121, 40), 100% | `#19245f` | `#7f4a63` | 0.61 0.51 0.67 | 2.6 A |
| 08:00 | +1.0° | zlota godzina | (42, 47) | (123, 44), 100% | `#203474` | `#b07062` | 0.80 0.66 0.62 | 3.4 A |
| 08:30 | +4.2° | zlota godzina | (45, 43) | nie ma (100%) | `#1c3b7c` | `#7e778d` | 0.84 0.78 0.77 | 3.8 A |
| 09:00 | +7.1° | dzien | (47, 39) | nie ma (100%) | `#1c438e` | `#6a84ac` | 0.81 0.81 0.83 | 4.3 A |
| 09:30 | +9.5° | dzien | (50, 37) | nie ma (100%) | `#1c4897` | `#658aba` | 0.80 0.82 0.85 | 4.6 A |
| 10:00 | +11.5° | dzien | (53, 35) | nie ma (100%) | `#1d4a9a` | `#668dbe` | 0.80 0.82 0.86 | 4.7 A |
| 10:30 | +13.0° | dzien | (57, 34) | nie ma (100%) | `#1d4c9d` | `#678fc1` | 0.80 0.82 0.86 | 4.8 A |
| 11:00 | +14.0° | dzien | (60, 33) | nie ma (100%) | `#1e4d9e` | `#6791c4` | 0.80 0.82 0.86 | 4.9 A |
| 11:30 | +14.4° | dzien | (63, 33) | nie ma (100%) | `#1e4d9f` | `#6891c5` | 0.80 0.82 0.86 | 4.9 A |
| 12:00 | +14.2° | dzien | (66, 33) | nie ma (100%) | `#1e4d9f` | `#6891c4` | 0.80 0.82 0.86 | 4.9 A |
| 12:30 | +13.4° | dzien | (69, 34) | nie ma (100%) | `#1e4c9d` | `#6790c2` | 0.80 0.82 0.86 | 4.8 A |
| 13:00 | +12.1° | dzien | (73, 35) | nie ma (100%) | `#1d4b9b` | `#668ebf` | 0.80 0.82 0.86 | 4.8 A |
| 13:30 | +10.3° | dzien | (76, 36) | nie ma (100%) | `#1d4998` | `#658bbb` | 0.80 0.82 0.85 | 4.6 A |
| 14:00 | +8.1° | dzien | (79, 39) | nie ma (100%) | `#1c4694` | `#6488b6` | 0.80 0.82 0.85 | 4.5 A |
| 14:30 | +5.3° | zlota godzina | (81, 41) | nie ma (100%) | `#1c3e83` | `#777c99` | 0.83 0.79 0.79 | 4.0 A |
| 15:00 | +2.2° | zlota godzina | (84, 45) | nie ma (99%) | `#1e3676` | `#9c7272` | 0.82 0.71 0.68 | 3.5 A |
| 15:30 | -1.2° | zmierzch cywilny, niebieska godz. | pod horyzontem | nie ma (99%) | `#1d2967` | `#9b545a` | 0.69 0.55 0.63 | 2.7 A |
| 16:00 | -5.0° | zmierzch cywilny, niebieska godz. | pod horyzontem | (4, 45), 99% | `#131e55` | `#543f6d` | 0.49 0.47 0.69 | 2.2 A |
| 16:30 | -8.9° | zmierzch zeglarski | pod horyzontem | (7, 41), 99% | `#0b184c` | `#2c3674` | 0.38 0.44 0.72 | 2.1 A |
| 17:00 | -13.1° | zmierzch astronomiczny | pod horyzontem | (9, 38), 99% | `#09184f` | `#30498c` | 0.36 0.43 0.72 | 2.3 A |
| 17:30 | -17.5° | zmierzch astronomiczny | pod horyzontem | (11, 34), 99% | `#091a52` | `#37569a` | 0.36 0.43 0.72 | 2.5 A |
| 18:00 | -21.9° | noc | pod horyzontem | (14, 31), 99% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.6 A |
| 18:30 | -26.5° | noc | pod horyzontem | (16, 28), 99% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.7 A |
| 19:00 | -31.1° | noc | pod horyzontem | (19, 25), 99% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.8 A |
| 19:30 | -35.7° | noc | pod horyzontem | (21, 22), 99% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.8 A |
| 20:00 | -40.2° | noc | pod horyzontem | (24, 19), 99% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.8 A |
| 20:30 | -44.5° | noc | pod horyzontem | (26, 17), 99% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.8 A |
| 21:00 | -48.7° | noc | pod horyzontem | (29, 15), 99% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.8 A |
| 21:30 | -52.5° | noc | pod horyzontem | (32, 13), 99% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.8 A |
| 22:00 | -55.9° | noc | pod horyzontem | (36, 11), 99% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.8 A |


### 21.12.2026 (przesilenie)

| Godz. | Slonce h | Faza | Slonce (x, y) | Ksiezyc (x, y), oswietl. | Zenit | Horyzont | Snieg (mnoznik) | Prad 100% |
|---|---|---|---|---|---|---|---|---|
| 07:00 | -6.2° | zmierzch zeglarski | pod horyzontem | nie ma (88%) | `#101c52` | `#403c70` | 0.44 0.46 0.70 | 1.9 A |
| 07:30 | -2.4° | zmierzch cywilny, niebieska godz. | pod horyzontem | nie ma (89%) | `#1a2460` | `#834b62` | 0.62 0.52 0.66 | 2.4 A |
| 08:00 | +1.1° | zlota godzina | (42, 47) | nie ma (89%) | `#203474` | `#ae7064` | 0.80 0.67 0.63 | 3.3 A |
| 08:30 | +4.4° | zlota godzina | (45, 42) | nie ma (89%) | `#1c3b7c` | `#7d788e` | 0.84 0.78 0.77 | 4.0 A |
| 09:00 | +7.2° | dzien | (48, 39) | nie ma (89%) | `#1c448f` | `#6a84ad` | 0.81 0.81 0.83 | 4.5 A |
| 09:30 | +9.6° | dzien | (51, 37) | nie ma (89%) | `#1c4897` | `#658aba` | 0.80 0.82 0.85 | 4.8 A |
| 10:00 | +11.6° | dzien | (54, 35) | nie ma (89%) | `#1d4a9a` | `#668dbe` | 0.80 0.82 0.86 | 4.9 A |
| 10:30 | +13.1° | dzien | (57, 34) | nie ma (90%) | `#1d4c9d` | `#678fc2` | 0.80 0.82 0.86 | 5.0 A |
| 11:00 | +14.0° | dzien | (60, 33) | nie ma (90%) | `#1e4d9e` | `#6791c4` | 0.80 0.82 0.86 | 5.1 A |
| 11:30 | +14.3° | dzien | (63, 33) | nie ma (90%) | `#1e4d9f` | `#6891c4` | 0.80 0.82 0.86 | 5.1 A |
| 12:00 | +14.1° | dzien | (66, 33) | nie ma (90%) | `#1e4d9e` | `#6791c4` | 0.80 0.82 0.86 | 5.1 A |
| 12:30 | +13.4° | dzien | (70, 34) | nie ma (90%) | `#1e4c9d` | `#6790c2` | 0.80 0.82 0.86 | 5.0 A |
| 13:00 | +12.0° | dzien | (73, 35) | (6, 46), 90% | `#1d4b9b` | `#668ebf` | 0.80 0.82 0.86 | 5.0 A |
| 13:30 | +10.2° | dzien | (76, 36) | (9, 41), 90% | `#1d4998` | `#658bbb` | 0.80 0.82 0.85 | 4.8 A |
| 14:00 | +7.9° | dzien | (79, 39) | (11, 37), 91% | `#1c4693` | `#6588b5` | 0.80 0.82 0.85 | 4.7 A |
| 14:30 | +5.2° | zlota godzina | (82, 41) | (13, 34), 91% | `#1c3d82` | `#787b97` | 0.83 0.79 0.79 | 4.1 A |
| 15:00 | +2.0° | zlota godzina | (84, 45) | (16, 30), 91% | `#1f3676` | `#9f7270` | 0.81 0.70 0.67 | 3.6 A |
| 15:30 | -1.4° | zmierzch cywilny, niebieska godz. | pod horyzontem | (18, 27), 91% | `#1d2865` | `#97535b` | 0.67 0.55 0.63 | 3.0 A |
| 16:00 | -5.2° | zmierzch cywilny, niebieska godz. | pod horyzontem | (21, 24), 91% | `#121e55` | `#503f6d` | 0.48 0.47 0.69 | 2.7 A |
| 16:30 | -9.2° | zmierzch zeglarski | pod horyzontem | (23, 21), 91% | `#0b184c` | `#2c3775` | 0.38 0.44 0.72 | 2.6 A |
| 17:00 | -13.4° | zmierzch astronomiczny | pod horyzontem | (26, 18), 91% | `#09184f` | `#304a8d` | 0.36 0.43 0.72 | 2.7 A |
| 17:30 | -17.7° | zmierzch astronomiczny | pod horyzontem | (29, 16), 92% | `#091a52` | `#38579b` | 0.36 0.43 0.72 | 2.8 A |
| 18:00 | -22.2° | noc | pod horyzontem | (32, 14), 92% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.8 A |
| 18:30 | -26.7° | noc | pod horyzontem | (35, 12), 92% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.8 A |
| 19:00 | -31.3° | noc | pod horyzontem | (39, 10), 92% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.9 A |
| 19:30 | -35.9° | noc | pod horyzontem | (43, 9), 92% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.8 A |
| 20:00 | -40.4° | noc | pod horyzontem | (48, 8), 92% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.9 A |
| 20:30 | -44.8° | noc | pod horyzontem | (54, 8), 92% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.9 A |
| 21:00 | -48.9° | noc | pod horyzontem | (60, 7), 92% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.9 A |
| 21:30 | -52.7° | noc | pod horyzontem | (67, 7), 93% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.9 A |
| 22:00 | -56.1° | noc | pod horyzontem | (73, 7), 93% | `#091a52` | `#38589c` | 0.36 0.43 0.72 | 2.9 A |


Sezon: wschod Slonca 7:22 (1.12), 7:42 (21.12), 7:45 (1.01), 7:44 (6.01). Zachod 15:27, 15:25, 15:33, 15:39. Najwczesniejszy zachod to ok. 15:23 w dniach 11-16.12, najpozniejszy wschod ok. 7:45 na przelomie roku. Fazy Ksiezyca: now 9.12, I kwadra 17.12, pelnia 24.12, III kwadra 30.12, now 7.01.

## 14. Wzorce do testow

PNG 128 x 64 w `design/finalna/podglad_niebo/` (sanie ukryte, zegar animacji t = 21000 ms, czyli te same fazy migotania i lampek):

| Plik | Slonce h | Slonce (x, y) | Ksiezyc (x, y), oswietlenie | Napis na dole |
|---|---|---|---|---|
| `niebo_2112_0700_wenus.png` | -6.19° | - | - | DO WIGILII 3 DNI |
| `niebo_2412_0800_wschod.png` | +1.02° | (41.8, 46.8) | (123, 44.3), 100% | WESOLEJ WIGILII! |
| `niebo_2412_1130_poludnie.png` | +14.35° | (62.9, 32.8) | - | WESOLEJ WIGILII! |
| `niebo_2412_1500_zlota.png` | +2.21° | (84.2, 45) | - | WESOLEJ WIGILII! |
| `niebo_2412_1530_zachod.png` | -1.24° | (86.9, 50.1) | (1.5, 50), 99% | WESOLEJ WIGILII! |
| `niebo_2412_1600_gwiazdka.png` | -4.98° | - | (4, 45.2), 99% | JEST GWIAZDKA! |
| `niebo_2412_1800_pelnia_nad_domkiem.png` | -21.97° | - | (13.7, 30.7), 99% | WESOLEJ WIGILII! |
| `niebo_2412_2100_noc.png` | -48.73° | - | (29.2, 14.5), 99% | WESOLEJ WIGILII! |
| `niebo_1212_1600_sierp.png` | -5.49° | - | (74.3, 35.3), 11% | DO WIGILII 12 DNI |
| `niebo_0301_0800_sierp_rano.png` | +0.97° | (41.3, 46.8) | (63.3, 33.7), 18% | ND 03.01 |
| `niebo_3112_2100_fajerwerki.png` | -47.98° | - | - | SYLWESTER DZIS! |
| `niebo_0612_1100_ksiezyc_w_dzien.png` | +15.03° | (60.6, 32.3) | (74.4, 34.4), 6% | MIKOLAJKI DZIS! |
| `niebo_2412_1530_przejasnienia.png` | -1.24° | (86.9, 50.1) | (1.5, 50), 99% | WESOLEJ WIGILII! |
| `niebo_2412_1130_snieg.png` | +14.35° | (62.9, 32.8) | - | WESOLEJ WIGILII! |
| `niebo_2412_2000_zachmurzenie.png` | -40.20° | - | (23.5, 19.1), 99% | WESOLEJ WIGILII! |
| `niebo_2412_1130_mgla.png` | +14.35° | (62.9, 32.8) | - | WESOLEJ WIGILII! |

Dodatkowo: `arkusz_24-12_co_30_min.png`, `arkusz_pogoda.png`, `arkusz_sanie.png` (sanie w obie strony w 6 rodzajach swiatla), `wigilia_24-12_timelapse.mp4` (cala Wigilia od 6:40 do 22:00, klatka co 2 minuty) i `sanie_tam_i_z_powrotem.mp4` (3 przeloty w czasie rzeczywistym: poludnie, zachod, noc).

Testy sanek: kierunek kolejnych przelotow (prawo, lewo, prawo) i mnoznik swiatla z punktu 8a. Testy pozycji: wspolrzedne Slonca i Ksiezyca z tabel z tolerancja 0,5 diody, momenty pojawienia sie Wenus, Syriusza i Wegi, napis `JEST GWIAZDKA!` 24.12 o 16:00 i jego brak o 8:00.

## 15. Do decyzji wlasciciela

1. Uklad: domek z lewej (proponowany) czy choinka z lewej (jak dotad).
2. Wielkosc Ksiezyca: 4,2 diody (proponowana) czy wieksza.
3. Pogoda: prawdziwe zachmurzenie z danych czy zawsze pogodnie.
4. Napis `JEST GWIAZDKA!` w Wigilie: tak czy nie.
5. Opcjonalnie pozniej: przelot ISS (rdzen ma juz SGP4), gdy widoczny przelot wypada w czasie pokazu F5.
