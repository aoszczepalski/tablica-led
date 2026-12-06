# Lista zmian do wydania na main (stan 5.12.2026, gałąź firmware)

Do scalenia: gałąź `firmware` względem `main` (stan 5.12.2026, commit 52ca760). Nic z N1 (prywatne repo): to osobne PR-y, wdrażane po sprzęcie. Testy lokalne: 247 testów rdzenia, 164 wzorce golden, testy pipeline i strony pilota; kompilacja firmware (5e10c03) i przebiegi `testy` i `proby` w Actions zielone (pierwszy przebieg `testy` padł na kompilacji g++ w teście wyboru, poprawione w 52ca760, przebieg zielony).

## Co się zmienia

**Tablica (firmware i rdzeń), wymaga wgrania:**
- Nadzór pętli rysowania: po 30 s bez obiegu pętli tablica sama się restartuje i zapisuje ślad (C-03).
- Ekran F8 na żywo: zgoda na nowe połączenie według bieżącej pamięci (36 KB wolnej i 20 KB największego bloku), bez trwałego wyłączenia (C-01).
- Rozmiary stosów z pomiaru: pętla główna 16384, pilot 5120, serwer pilota 7168 (M10).
- Licznik pobrań na dobę w Diagnostyce (200, 304, błąd), tylko w RAM (C-07).
- **Pilot: sekcja Ekrany.** Przyciski grup NOTOWANIA, HEAT MAPY, OMOWIENIA, KALENDARZ i widoków (heat: S&P 500, WIG, STOXX 600, KRYPTO; omówienia: WIG20, MAG 7; kalendarz: dzień, tydzień, miesiąc). Wybrany ekran zostaje na tablicy do zmiany, bez rotacji i wygasania, pamiętany po restarcie (klucz `wybor` w NVS). Aktywny przycisk ma ramkę i napis AKTYWNY. Ekrany SPÓŁKI (WIG20, MAG 7) i KALENDARZ to na razie tylko makiety: przyciski nieaktywne z dopiskiem "w budowie". Heat mapy wyłączone domyślnie: przyciski nieaktywne z dopiskiem "wyłączone w ustawieniach" (tablica nie pobiera jeszcze heatmapy.json). Przycisk "Wróć do NOTOWAŃ" zawsze widoczny. NOTOWANIA to brak wyboru, czyli plan doby (domyślnie sam ekran Notowania).
- Polecenie `heat` z pilota odrzucane, gdy heat mapy są wyłączone (N7).
- Heat mapy: 4 plansze w rdzeniu i symulatorze, wybór planszy w pilocie. Domyślnie WYŁĄCZONE (`heatEnabled` false), tablica ich nie pokazuje i nie pobiera.
- Słońce na mapie z równaniem czasu (błąd do 0,0053 st. zamiast do 4,1 st.), zmieniło się 12 migawek golden mapy. Voyager zakotwiczony do pomiaru z `dane.json` (po dobie błąd do 367 km, licznik nigdy nie cofa się). Księżyc bez zmian, znane ograniczenie do 3,4 min opisane w docs.
- Kolory: beż `#b09a7a` zamiast szarego obok niebieskiego, kształty obok kolorów (kropki giełd, oceny nieba). Zmieniło się 72 plików golden.
- Tolerancja świeżości: tablica budzi się wokół terminów szarzenia i żółknięcia.

**Automat danych (działa po scaleniu na main, bez wgrywania):**
- Kwarantanna podejrzanych wartości (N2): skok powyżej progu nie trafia na tablicę, ostatnia dobra zostaje. Progi: stopa 10 pp, 10Y 1,5 pp, indeks 25%, krypto 40%, waluta 10%, kontrakt 30%. Koniec kwarantanny po 24 h, a dla stóp po 3 takich samych odczytach co najmniej 30 min od siebie.
- ATH bez świec odstających, odrzucanie tylko wadliwej pozycji, nie całego pliku.
- Reset szczytu jednej pozycji: ręczny workflow `reset-szczytu`. W publicznym dzienniku tylko "zmieniony" lub "bez zmiany", wartości w pamięci automatu.
- N3: nieudana kopia do prywatnego repo daje ostrzeżenie w danych i czerwony przebieg. N4: PL 10Y tylko z drugiego fixingu BondSpot, opóźnienie szarzenia +1,0 h. N5: starsza data nie zastępuje nowszej. N6: źródło po 403 lub 429 wstrzymane na 6 h, po timeoucie na 1 h. N8: uszkodzony `stan.json` nie wywala przebiegu. N10: GPW bez okien po otwarciu. N11: limit 15 minut i cache w `testy.yml`. M6: M i W złota, srebra i ropy ukryte na 7 dni po rolowaniu kontraktu. M7: budżet `dane.json` 28 KB.

**Symulator i dokumenty:** raport audytu i astronomii w `docs/audyt/`, opis zmian w `docs/01_ekrany.md`, `docs/03_dane.md`, `docs/09_odswiezanie.md`, `docs/11_odpornosc.md`.

## Czego nie sprawdzono

- Nic z firmware nie było uruchomione na sprzęcie. Kompiluje się (RAM statyczny 85 036 B z 327 680 (26,0%), flash 1 785 021 B z 3 342 336 (53,4%)).
- Workflowy `reset-szczytu`, kopia (N3) i `testy.yml` z limitem nie były uruchamiane w Actions, tylko składnia i testy tekstowe.
- Wiersz kwarantanny w Diagnostyce sprawdzony składniowo i testem, nie na żywej stronie pilota.

## Co odczytać w pilocie po wgraniu (Diagnostyka)

Punkt odniesienia z poprzedniego odczytu (9ed7016, 18 min): pamięć przed pobraniem 49-50 KB, największy blok 30 KB, minimum 27-28 KB, wolny stos pobierania 6,2 KB. Progi oznaczone "propozycja" to moje kryteria, nie wynik pomiaru.

| Co | Gdzie w Diagnostyce | Dobrze | Problem |
|---|---|---|---|
| Pamięć wewnętrzna po godzinie | "Najmniejsza wolna pamięć wewnętrzna od startu" i tabela "co 10 minut" | co najmniej 40 KB (cel z `docs/11_odpornosc.md`); wolne i blok stabilne | poniżej 36 KB F8 na żywo czeka na pamięć (próg F8); rosnące "bloki zajęte" to wyciek, rosnące "bloki wolne" to fragmentacja. Poprzednio minimum było 27-28 KB, więc F8 może być czasem wstrzymany: to ma zostać, nie błąd |
| Największy wolny blok | "Największy wolny blok pamięci wewnętrznej" | co najmniej 20 KB (próg F8) | poniżej 20 KB F8 nie otwiera nowego połączenia (po pobraniu danych pamięć wraca) |
| Ekran F8 przy braku pamięci | podgląd tablicy na ekranie F8 oraz dziennik szeregowy | plan idzie normalnie | brak osobnego wiersza w pilocie: komunikat "za malo pamieci wewnetrznej" jest tylko w dzienniku szeregowym. Jeśli F8 nie pokazuje samolotów, przepisz "Samoloty, ostatni błąd" i wolną pamięć |
| Nadzór pętli | "Dziennik awarii" i "Powód ostatniego restartu" | dziennik pusty, restart tylko po Twoim wyłączeniu | wpis "restart nadzoru: petla rysowania stala N s" oznacza zawieszenie pętli (próg 30 s); jeśli dopisek "bootloader wrocil do poprzedniej", wersja nie była potwierdzona. Każdy taki wpis zgłoś mi z godziną |
| Stosy | "Zadania (rozmiar stosu, najmniejszy wolny zapas od startu...)" | zapas dodatni i stały; propozycja: powyżej 1 KB | propozycja: poniżej 1 KB albo zapas malejący w kolejnych odczytach znaczy, że stos jest za mały (pętla 16384, pilot 5120, httpd 7168). Sam błąd stosu kończy się restartem z powodem "panic" |
| Licznik pobrań | "Pobrania danych od północy" i "Wczoraj" | przeważają odpowiedzi 304 (bez zmian), błędów kilka | wiele błędów lub dziesiątki pobrań 200 oznacza nadmierne zapytania. Nie mam wartości wzorcowej: przepisz mi po dobie, ustalimy norme |
| Kwarantanna automatu | "Kwarantanna automatu danych" | "brak" | wpis (pozycja, wartość odrzucona, od kiedy) znaczy, że automat odrzucił podejrzany skok i tablica pokazuje ostatnią dobrą wartość. Prawdziwa zmiana (np. decyzja banku powyżej 10 pp) wyjdzie sama po 3 odczytach. Wpis dłuższy niż doba zgłoś |
| Wybór ekranu w pilocie | sekcja Ekrany na górze pilota | każdy przycisk działa, wybrany widok zostaje i wraca po wyłączeniu i włączeniu tablicy | wybór znika po restarcie (zapis NVS), ramka aktywnego przycisku niewidoczna na telefonie, przycisk heat "wyłączone w ustawieniach" jest oczekiwany, a OMOWIENIA i KALENDARZ mają "w budowie" |

Do przepisania razem: czas klatki, wersja i partycja (czy "potwierdzona"), powód ostatniego restartu, ostatni błąd pobierania, etykiety stosów.

## Jak wydać i jak cofnąć

1. Wydanie: w GitHubie otwórz PR `firmware` do `main` i scal (na telefonie: strona repozytorium, Pull requests, New pull request, base `main`, compare `firmware`, Create, Merge). Powstaną przebiegi `testy`, `firmware`, `strona`; instalator pojawi się pod `/instalator/` po przebiegu `strona`.
2. Sprawdzenie: wszystkie przebiegi zielone, `https://aoszczepalski.github.io/tablica-led/dane.json` odświeża się, strona symulatora się otwiera.
3. Cofnięcie automatu: w PR scalającym użyj przycisku Revert (tworzy PR cofający). Firmware na tablicy cofa się wgraniem poprzedniej wersji z instalatora.

## Kroki po następnym wydaniu (SPÓŁKI i KALENDARZ na main, po Twojej zgodzie)

1. Workflow `spolki` ręcznie z zaznaczonym "seed" (jednorazowo, ATH i historia). Sekretów nowych nie trzeba (`DANE_DEPLOY_KEY`).
2. Workflow `kalendarz-fred` ręcznie (sprawdza serie FRED i robi jeden przebieg kalendarza do katalogu tymczasowego; w logu tylko "seria, ostatnia data, OK lub błąd"). Uruchamiany razem z seedem spółek.
3. Poniedziałek 7.12, 17:05-18:30: automatyczny pomiar godziny archiwum GPW (próbki co 5 min); wynik wpisać ręcznie do `pipeline/opoznienia_publikacji.json` (`spolki.gpw_publikacja_po_zamknieciu_min`) i usunąć słowo TODO w `_spolki`.
4. NVDA: po złożeniu 10-Q (spodziewane do 9.12) wpisać okładkę i `stan_na` w `pipeline/dane_ref/m7_akcje.yaml`, pozycję `nvda_10q` w kalendarzu oznaczyć jako opublikowaną.
5. RPP 2027: terminy wpisać ręcznie, gdy NBP je opublikuje (strona NBP blokuje automaty).
