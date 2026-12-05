# 06. Decyzje i historia (żeby nie wracać do zamkniętych tematów)

## Ustalone

| Temat | Decyzja | Dlaczego |
|---|---|---|
| Technologia ekranu | Matryca LED HUB75, 4x P5 64x32 (2x2) | klimat tablicy odjazdów, czytelne z 3 m, 64x32 cm na ścianę; P3 dałoby tylko 38x19 cm |
| Panele | Waveshare 25848, wszystkie 4 z jednej partii | znany skan 1/16; tańsze z AliExpress mają losowe scalaki (S-PWM), których biblioteka nie obsługuje, i różnią się odcieniem między partiami |
| Sterownik | ESP32-S3-DevKitC-1-N8R8 (oryginał Espressif) + Seengreat Adapter (E) Rev 2.2 | dostępne od ręki; nakładka V2 nie koliduje z PSRAM; oryginalna płytka gwarantuje zgodność rozstawu pinów z nakładką |
| Odrzucone sterowniki | Adafruit Matrix Portal S3 (autor biblioteki odradza przy WiFi, słabe zasilanie); Waveshare ESP32-S3-RGB-Matrix 34422 (ok. 6 tygodni czekania, zasilanie paneli tylko z USB-C); klon ESP32-S3 z Allegro (niepewny rozstaw pinów); N32R16V (GPIO47/48 na 1,8 V); Waveshare ESP32-S3-DEV-KIT (inny układ pinów); Huidu HD-WF2 (wymaga przeflashowania, brak PSRAM, zgłoszenia problemów z P5) | |
| Płytki z ekranem LCD (ESP32-S3 z 1,47-5") | nie do tej tablicy | brak złącza HUB75, piny zajęte przez LCD; ewentualnie osobny projekt biurkowy |
| Zasilanie | zasilacz biurkowy 5 V 10 A (bez dotykania 230 V), panele z Wago, bezpiecznik 5 A, płytka z osobnej ładowarki USB | bezpieczeństwo, brak migotania przy WiFi, zero lutowania |
| Dane | GitHub Actions + `dane.json` na GitHub Pages | tablica nie zna kluczy API, zmiany źródeł bez zdejmowania tablicy, za darmo |
| Stopy procentowe | automat ze źródeł banków + ręczny plik korekt | zmieniają się kilka razy w roku; seria OECD/FRED dla PL martwa |
| Odświeżanie | dane co 30-60 min, zegar z NTP | oryginalnie "raz dziennie" wystarczało, ale pasek notowań i fazy sesji zyskują na częstszych danych |
| Polskie znaki | w wersji 1 bez | czcionki ESP32 ich nie mają; w planach własna czcionka |
| Lutowanie | żadnego | warunek właściciela; kondensatory filtrujące pominięte (opcjonalne) |
| Pobór prądu | priorytet: niski | tło czarne, limit jasności, nocne ściemnianie; szacunek 90-150 zł rocznie |
| Zestaw ekranów (29.11.2026) | 4 ekrany: dzień (notowania), mapa świata, Księżyc i niebo, Układ Słoneczny + plan doby | zatwierdzone na makietach `design/finalna/`; wcześniejsze wzory w archiwum |
| Ekran Notowania | zawsze PL i US + 2 kraje OECD rotowane co godzinę; kropka sesji giełdy; temperatura w górnym rzędzie; bez rzędu z zegarami NY/LON/TKY | decyzja właściciela |
| Mapa | w dzień co 30 min na 2 min, w nocy 15 min; zegary 12 miast w ramce na Pacyfiku, parami, od najwcześniejszej godziny; bez animacji startu, od razu stan bieżący | animacja przesunięcia o 3 h wyglądała jak skok czasu, właściciel nie chce widocznych przejść na żywo |
| Noc | 22:00-22:30 sam Księżyc, potem cykl 5 min Układ / 15 min mapa / 5 min Księżyc / 15 min mapa | decyzja właściciela |
| Pomysły z listy | zostały tylko ISS (na mapie) i ATH / odległość od szczytu (w pasku) | pozostałe pomysły odrzucone na teraz, nie implementować bez prośby |
| Błędy danych | kropka w rogu + żółta wartość z datą + komunikat na początku paska | właściciel ma widzieć, że coś się zepsuło |
| Opóźnione notowania | data na żółto przy notowaniu starszym niż ostatnia sesja rynku | właściciel chce widzieć, że SPX z FRED i ropa są z wcześniejszego dnia (29.11.2026) |
| Ogranicznik prądu | klatki ponad 3,5 A przyciemniane automatycznie, reszta bez zmian | mapa przy 100% brała wg szacunku do ok. 4,1 A; decyzja właściciela 29.11.2026 |
| Ekran Księżyca, góra | ikona obecnej pogody przed termometrem (moon, npart, cloud, rain, snow, fog, storm); termometr niebieski poniżej 0° | prośba właściciela 2026-11-29 |
| Księżyc, Geochron, Układ | sekundnik `:SS` (F3, ciemny niebieski `#3a7fc0`) przy zegarze na Księżycu, obok daty na Geochronie; zegar `HH:MM:SS` w prawym dolnym rogu Układu (napis `WIDAC:` skrócony); ekrany odświeżane co 1 s | |
| Ekran Notowania, notowania ciągłe | sekundy F3 przy zegarze + pasek minuty w y8 z główką (wariant C), tylko w fazie NOTOWANIA, bez milisekund cyframi | właściciel wybrał C 2026-11-29 spośród A, B, C; ms cyframi migają i męczą oko |
| Próg świeżości (zmiana 5.12.2026: biała tylko wartość z ostatniej zakończonej sesji giełdy kraju wg kalendarza; reguła 2 dni robocze tylko dla krajów bez kalendarza i jako bezpiecznik) i wcześniej (29.11.2026) | rentowność biała, gdy ma najwyżej 2 dni robocze (pon-pt, bez kalendarza świąt) | weekend nie może sam robić danych żółtymi |
| Prywatne repo z danymi (29.11.2026) | etapy 0-3 zatwierdzone; odczyt tokenem fine-grained (tylko to repo, Contents: Read-only, 1 rok); zapis kluczem wdrożeniowym z Secrets; przy braku dostępu stare dane na żółto; etap 3 po sprawdzeniu i osobnej zgodzie; historia git później | warunki licencji źródeł (`08_dzienne_10y.md`) |
| Ekran świąteczny F5 (hobby, 30.11 i 1.12.2026) | "niebo jak geochron": prawdziwe niebo i światło nad Warszawą, domek z lewej i choinka z prawej, bałwan, sanie w obie strony, `JEST GWIAZDKA!`, prawdziwa pogoda; okres 1.12-6.01 w dziennych okienkach zamiast mapy (noc bez zmian), 2-5.01 sama data na dole, 6.01 TRZECH KROLI, limit prądu jak wszędzie, ISS na razie nie (`F5_niebo_geochron.md`, zaprogramowany 1.12.2026) | dodatek właściciela |
| Ekran F7 Mandelbrot (hobby, 1.12.2026) | zoom do x100 000 w trzech miejscach, palety pod daltonizm (paleta "ogień" odpada, zlewała się), na razie poza planem doby; w ustawieniach tablicy przełącznik "tylko Mandelbrot zamiast planu" i wybór palety; liczone w float na dwóch rdzeniach | dodatek właściciela |
| Ekran F8 Warszawa z samolotami (hobby, 1.12.2026) | tylko darmowe źródła, bez własnego odbiornika; poza planem doby (ustawienie `f8Enabled` domyślnie wyłączone, w portalu przycisk "pokaż F8 przez 5 min" do prób w Etapie 6); informacje rzetelne: miasto tylko po regule EPWA, inaczej sam znak; sprzęt nie może być przeciążony, limity z punktu 7 `F8_warszawa.md` obowiązkowe | dodatek właściciela |
| Wyjątki od zasad architektury dla F8 (1.12.2026) | (1) tablica pobiera poza `dane.json` także adsb.fi i adsbdb; (2) WiFi włączone przez cały pokaz F8 | zatwierdzone razem z zadaniem |
| Pilot z telefonu (2.12.2026), **zatwierdzony warunkowo** | ręczne sterowanie z telefonu: ekran na 15 min, 1 h albo do odwołania, następny i poprzedni, jasność, wygaszenie, paleta Mandelbrota, próba F8, "odśwież dane teraz". Ustawienie "Pilot z telefonu" w portalu, domyślnie wyłączone. **Wyjątek od zasady "WiFi tylko na czas pobierania":** przy włączonym pilocie WiFi jest stale połączone (tryb oszczędny modemu) i działa serwer HTTP w sieci domowej (`http://tablica.local`). Bezpieczeństwo: tylko sieć lokalna, parowanie PIN-em pokazanym na tablicy (ważny 2 minuty, 5 prób, potem minuta przerwy), ciasteczko w telefonie (do 4 telefonów), kontrola adresu i nagłówków, nic nie wystawiamy do internetu. "Odśwież dane" idzie wspólnym łączem (nigdy dwie sesje TLS naraz) i nie wymaga tokenu z prawem zapisu. **Do potwierdzenia w Etapie 6:** czy panele nie migają przy stałym WiFi, zapas pamięci wewnętrznej, stabilność przez godzinę, prąd płytki. Jeśli wyjdzie miganie, wracamy do tematu | decyzja właściciela |
| Szara kropka braku danych na F8 (1.12.2026) | po 30 s bez udanego odczytu samolotów, lewy dolny róg | pusta mapa nie może wyglądać jak brak ruchu |
| Trasy F8 w publicznym repo (1.12.2026) | prawdziwe próbki z adsbdb zastąpione zmyślonymi (kody XT.., nazwy miast testowych) w mocku, kopii makiety i opisie; makieta z prawdziwymi trasami zostaje prywatna u właściciela; `oczekiwane.json` przeliczone z makiety w repo | warunek adsbdb |
| Voyager 1 | odległość od Ziemi w nagłówku Układu Słonecznego | prośba właściciela; 1 dzień świetlny przekroczony 18.11.2026 |

## Wcześniejsze warianty, które odpadły

- Raspberry Pi z monitorem/tabletem (większy pobór, inny klimat), e-ink (brak "dworcowego" wyglądu), prawdziwy split-flap (pół roku pracy, ok. 50 modułów), flip-dot z kasowanego autobusu (ciekawy, ale monochrom i trudno dostępny), gotowe tablice LED z Allegro (zamknięte aplikacje), WLED (narzędzie do efektów świetlnych, nie do tabel liczb).
- Gotowe tickery (Tidbyt, LaMetric): nie robią dokładnie tego, co potrzeba.

## Otwarte pytania do właściciela (zadać, gdy przyjdzie pora)

- Nasdaq 100 czy Nasdaq Composite w pasku? (domyślnie Nasdaq 100)
- Dokładny adres nowego mieszkania (pogoda, niebo, wschody i zachody).
- Czy w weekendy ekran Notowania ma być taki sam (giełdy zamknięte), czy np. dłuższe pokazy mapy.
- Jasność nocna (start: 25%) i czy kiedykolwiek wygaszać całkiem.
- Czy złoto w USD/oz czy w PLN.

## Wątki z rozmowy, które warto pamiętać

- Mapa świata: kolory klimatów z mapy NASA Blue Marble (biblioteka three.js, tekstura `earth_atmos_2048.jpg`), klasyfikacja jasności/odcienia + szerokość geograficzna, sezonowy śnieg wg "kontynentalności" (odległość od oceanu) z poprawką na Golfsztrom, góry (Tybet, Góry Skaliste, Alpy, południowe Andy) jako elipsy, lód morski z miesięczną granicą, noc ze światłami miast (`earth_lights_2048.png`). Skrypty w `tools/mapy/`. Maska lądu: pakiet Python `global-land-mask`.
- Audyt zestawu (niezależny agent) potwierdził zgodność części, wskazał ryzyka opisane w `02_sprzet.md` i zalecił zasilanie paneli bezpośrednio z zasilacza.
- Księżyc: mapa jasności z tekstury NASA (three.js `moon_1024.jpg`), rozmyta i rzutowana ortograficznie na 96x96 (`tools/ksiezyc/`). Na 31 diodach widać morza (Imbrium, Serenitatis, Tranquillitatis, Crisium) i jasny Tycho.
- Kryteria nieba zebrane z meteoblue (seeing, prąd strumieniowy), Astropolis (punkt rosy), Clear Sky Chart (przejrzystość) i zasad astrofotografów (Księżyc a obiekty mgławicowe).

## Pakiet zmian z 3.12.2026 (wdrożony w kodzie, czeka na akceptację obrazów)

- **Głębia koloru 6 bitów z ditheringiem** (domyślny tryb): gamma przed obcięciem, rozpraszanie Bayera 4x4, `-DNO_CIE1931` w firmware. Podgląd: `docs/img/glebia_koloru_8_vs_6.png`.
- **Zmiana 1M** liczona od daty wartości (kalendarzowy miesiąc wstecz, najbliższa sesja w 3 dniach; kursy schodkowe bez limitu). Przy wartościach opóźnionych zmiana nie mieszała się już z datą pobrania. Austria +0.00 to prawdziwa zmiana miesięcznej średniej EBC (wrzesień 3,6867, październik 3,6898), nie błąd.
- **Rotacja krajów losowa** (`rotationPair`): PL i USA stałe, dwa miejsca co godzinę losowane z wagą rosnącą z czasem od ostatniego pokazania, x3 dla świeżych danych dziennych, x3 przez 2 godziny dla kraju nieobecnego co najmniej 12 godzin, którego wartość właśnie dotarła (`nowe_od_utc` w `dane.json`). Ten sam kraj nigdy w obu wierszach ani w dwóch kolejnych zmianach. Ziarno z numeru godziny; bez zapamiętanego stanu, spójne dzięki epokom po 240 godzin (ostatnia godzina epoki omija parę otwierającą następną). **Uwaga:** ponieważ waga rośnie z czasem nieobecności, w długim biegu przewaga "x3" daje ok. 1,8x częstszy pokaz (pierwiastek z 3), a nie 3x. Jeśli ma być 3x, trzeba zrezygnować z wagi rosnącej albo ją spłaszczyć. Licznik n/N usunięty.
- **Pasek 20 pozycji** w kolejności z decyzji: SPX, NASDAQ, STOXX600, NIKKEI, KOSPI, WIG, WIG20, MWIG40, SWIG80, DAX, MDAX, BTC, ETH, EURUSD, EURPLN, USDPLN, GBPPLN, ZLOTO, SREBRO, ROPA. Układ A: nazwa, wartość, `M` `W` (1 miejsce po przecinku) i `D` (2 miejsca), szare litery F3, ATH dla wszystkich poza walutami. Prędkość 28 px/s. Rekord ATH to napis "ATH" z płomieniem i iskrami w wierszach y53-54, gwiazdka pulsuje; animacja wchodzi do ogranicznika prądu. **Liczby M i W oraz siedem nowych pozycji w mocku i wzorcach są przykładowe** (w makiecie ich nie było).
- **Zegary świata**: 18 miast (doszły KAP, M.AL, AUCK, B.AIR, MOSK, DELH), 9 par po 4 s, reguły czasu letniego z bazy stref, nie stałe przesunięcia.
- **Wzorce golden Dzień i Mapa to migawki rdzenia C++** (`tools/golden/migawki.py`), bo makiety nie mają paska 20 pozycji, losowej rotacji ani nowej mapy. Pozostałe rodziny dalej z makiet. Aktualizacja: najpierw `tools/testy.py` (pokaże różnice), po zatwierdzeniu wyglądu `python tools/golden/migawki.py`.
- **Mapa (punkt 5 pakietu)**: jeszcze niezrobiona. Wymaga pobrania danych (NASA Blue Marble przez three.js, `global-land-mask`, Natural Earth lodowce 1:10m lub RGI), czyli zgody właściciela na pobrania.


## Kolory dla osoby słabo rozróżniającej barwy (5.12.2026, decyzja właściciela)

- Właściciel słabo odróżnia czerwony od zielonego, a szary obok niebieskiego wygląda mu jak niebieski (audyt R6 i R7). Szary `#7a7a7a` i sekundy `#3a7fc0` mają tę samą luminancję (Y 0,195 i 0,199).
- Wdrożone w ramach decyzji (potwierdzone "ważne", beż zatwierdzony): ciepły beż `#b09a7a` (Y 0,337) zamiast szarego obok niebieskiego zegara, sekund i nazw (Notowania, Niebo, Układ), oraz kształt obok koloru dla kropki giełdy (pełny kwadrat, krzyżyk, kreska) i ocen nieba (pełny kwadrat, kreska, krzyżyk). Wykaz miejsc i liczby: `docs/01_ekrany.md`, sekcja o kolorach. Podglądy: `docs/img/kolory_*.png`.
- Domyślna paleta zmian (zielony i czerwony) zostaje: strzałki mają kierunek, liczby znak. Paleta "cyjan i pomarańcz" dostępna z pilota; domyślne jej włączenie czeka na decyzję właściciela.
- Poza zmianą: kafelki Heat (słaby wzrost i zero prawie nieodróżnialne), `kFlat` `#4a4a4a`.
- Nie sprawdzone na prawdziwych panelach (6 bitów, dithering, jasność nocna): do oceny na sprzęcie.

## Nowe ekrany SPOLKI i KALENDARZ: decyzje o zrodlach (5.12.2026)

- Spolki GPW (.WA) i M7: Yahoo, jedno pobranie EOD po sesji (GPW po 17:05, US po 22:15), bez pobierania co 5 minut. Dane po N1 tylko prywatnie, nic na publiczne Pages ani do publicznych dziennikow. Blokada 403 lub 429 wstrzymuje zrodlo (N6) i zostaja ostatnie dane z data, bez obchodzenia. Plan B przy trwalej blokadzie: EODHD platny (ok. 20 USD miesiecznie, licencja osobista), tylko po decyzji wlasciciela; adapter zrobiony tak, by zmiana zrodla byla jednym przelacznikiem.
- Seed ATH spolek GPW: jednorazowo z archiwum XLS GPW (zrodlo i date seedu zapisac w docs), potem tylko dzienne zamkniecia.
- Split NVDA 10:1 (10.6.2024): test przy wdrozeniu.
- Wagi WIG20: GPW Benchmark (ajaxPortfolio), zapasem PDF po rewizji. Maila do GPW nie wysylamy.
- "M7 21,2 BLN $": kapitalizacja M7 liczona przez nas, kurs razy liczba akcji (GOOGL i META suma klas). Liczba akcji recznie w YAML, aktualizacja raz na kwartal po 10-Q i 10-K, przypomnienie w Diagnostyce przy danych starszych niz 100 dni. SEC EDGAR odpada.
- Klucze: BLS nie (wyniki USA z FRED), KOSIS nie (Korea tylko termin), e-Stat tak (rejestruje wlasciciel; do tego czasu Japonia tylko termin, adapter gotowy).
- RPP i NBP: kontroli przegladarki nie obchodzimy. Daty i godziny RPP, EBC, BoE, BoJ, BoK recznie w YAML, lista do akceptacji wlasciciela przed wdrozeniem.
- Strefy czasowe tylko biblioteka (zoneinfo), test na tygodnie z roznica 5 h wobec USA.
- Swiezosc na ekranach SPOLKI: ta sama regula co Notowania (biale = zamkniecie ostatniej sesji, cieply szary = starsza sesja, zolte z data = 2 sesje i wiecej); dotyczy tez godziny kursow w naglowku i paska; dni bez sesji nie postarzaja danych.
- Dane nowych ekranow w osobnym pliku, nie w dane.json (budzet 28 KB).
