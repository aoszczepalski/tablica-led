# Lista zmian do następnego wydania

Po wydaniu 7.12.2026 (które jest na main bez tych zmian). Na sprzęcie nieuruchomione.

## Aktualizacja programu z pilota (C2, 7.12.2026, na sprzęcie nieuruchomione)

**Zmiany:**
- Sekcja **Aktualizacja programu** na stronie pilota (przed Diagnostyką): **Sprawdź aktualizacje**, karta nowego wydania (wersja, numer, data, rozmiar, skrócona suma SHA-256, opis), **Zainstaluj**, czterocyfrowy kod z panelu, postęp i **Przerwij**.
- Tablica pobiera tylko z naszych wydań (ten sam adres co portal). Telefon nie wysyła pliku ani adresu.
- Przed przełączeniem: zgodny rozmiar, suma SHA-256 i sprawdzenie obrazu, numer wydania większy od obecnego, bieżąca wersja potwierdzona, największy wolny blok pamięci wewnętrznej co najmniej 21 KB.
- Zerwane pobieranie, 3 kolejne przekroczenia czasu odczytu, zła suma, zły rozmiar, **Przerwij** albo ponad 5 minut: zapis porzucony, działająca wersja zostaje aktywna, nic się nie zmienia. Wznawiania w połowie nie ma, nową próbę można zacząć po 2 minutach.
- Panele są czarne od rozpoczęcia zapisu do restartu.
- `wersja.json` w wydaniu ma nowe pola: `rozmiar`, `sha256`, `czas`, `opis` (opis pisany ręcznie w `firmware/opis_wydania.txt`, pierwszy wiersz, do 80 bajtów; **przed każdym wydaniem warto go zmienić**). Instalator przez kabel i portal działają jak dotąd, workflow bez zmian.
- Bez podpisu Ed25519: zaufanie opiera się na TLS i koncie GitHub (`docs/22`).
- Tablica partycji, bezpieczniki układu i instalator przez kabel bez zmian: cofnięcie wersji kablem działa jak dotąd.

**Pierwsze wydanie z C2 trzeba wgrać portalem (BOOT 3 s) albo kablem.** Z pilota da się instalować dopiero następne. Wydania bez pól `rozmiar` i `sha256` tablica odrzuca jako niepełne.

**Ryzyko do sprawdzenia:** próg 21 KB. Diagnostyka po 4,5 h pracy pokazywała największy blok ok. 20-22 KB, więc instalacja może być odmawiana, dopóki tablica nie zostanie uruchomiona ponownie (strona pokazuje wtedy zmierzoną wartość). Progu nie obniżać bez pomiaru.

**Co odczytać w Diagnostyce:** przed instalacją największy wolny blok pamięci wewnętrznej i wolny stos pobierania; po restarcie nową wersję, partycję (zmienioną na drugą), stan "do potwierdzenia" przez 5 minut, potem "potwierdzona", i wpis "aktualizacja z pilota: ..." w dzienniku. Po nieudanej próbie: wpis z nazwą błędu i procentem, wersja bez zmian.

**Co przetestować na iPhonie (Safari):**
1. Rozwiń **Aktualizacja programu**, **Sprawdź aktualizacje**: przy braku nowego wydania "Masz najnowszą wersję".
2. Po opublikowaniu nowszego wydania: karta z opisem, **Zainstaluj**, na panelu kod, wpisanie kodu (klawiatura numeryczna). Panele gasną, po restarcie strona pisze o nowej wersji i potwierdzeniu.
3. Zły kod trzy razy: blokada na minutę.
4. W trakcie pobierania wyłącz router albo naciśnij **Przerwij**: komunikat, a po restarcie tablicy wersja bez zmian.
5. Próba w ciągu 5 minut po aktualizacji: odmowa z licznikiem do potwierdzenia.
6. Zgaś ekran telefonu w trakcie: instalacja trwa dalej, po powrocie strona pokazuje stan.

**Niekompilowane lokalnie:** `aktualizacja_sprzet.cpp`, zmiany w `main.cpp`, `pilot_serwer.cpp` i `portal.cpp` (pełną kompilację robi tylko workflow `firmware`; nowy plik sprzętowy sprawdzony lokalnie tylko na zaślepkach nagłówków).

## Pilot w symulatorze (/pilot/, 7.12.2026)

**Zmiany:**
- Naprawiony edytor **Plan doby**: strona nie dostawała pliku `plan.js` (błąd 404) i symulator nie znał adresów `/api/plan`. Lista skryptów bierze się teraz z `index.html` pilota, więc nowy skrypt trafia do symulatora sam.
- Plan doby liczy ten sam kod co na tablicy; zapis ginie po odświeżeniu strony.
- **Aktualizacja programu** jest udawana: czerwony opis SYMULACJA na stronie, wydanie "udawana", kod na udawanej tablicy, czarny ekran w trakcie, potwierdzenie skrócone do 30 s. Nic nie jest pobierane ani instalowane.
- Diagnostyka pokazuje dwie sieci o udawanych nazwach SYMULACJA-DOM i SYMULACJA-TELEFON.
- Nowy test `tests/sim/pilot_strona.mjs`: każdy skrypt strony istnieje w zbudowanym symulatorze i jest taki sam jak na tablicy, każdy adres `/api/...` ma odpowiedź; przechodzi plan doby, rysowanie, sieci, C3, C5, C6 i C2. Biegnie w `tools/testy.py` na komputerze, w workflow `proby` (blokuje podgląd) i w workflow `strona` (tylko ostrzega, nie wstrzymuje publikacji). Przed scaleniem do main warto wypchnąć gałąź `firmware`: `proby` zbuduje wtedy symulator Emscriptenem, czego lokalnie nie da się sprawdzić.

**Co odczytać w Diagnostyce:** nic nowego na tablicy (zmiana tylko w symulatorze).

**Co przetestować na iPhonie (Safari), po publikacji strony:**
1. `/pilot/`: rozwiń **Plan doby**, wybierz przykład, **Zapisz na tablicy**.
2. **Aktualizacja programu**: Sprawdź, Zainstaluj, przepisz kod widoczny na udawanej tablicy u góry strony.
3. Rysowanie, napis z odliczaniem, alarmy cen (alarm zapala dopiero nowy plik danych).

## Test po wgraniu (Diagnostyka pilota, 7.12.2026, na sprzęcie nieuruchomione)

**Zmiany:**
- W sekcji **Diagnostyka** przycisk **Uruchom test po wgraniu**: cisza 130 s, pomiar, 500 zapytań o stan co 3 s (tempo zwykłego odświeżania), cisza 130 s, pomiar. Przewidywany czas **29 min 32 s** (liczony na stronie z tempa w `pilot.js`).
- Wynik: **ZALICZONY**, gdy wolna pamięć wewnętrzna zmieniła się najwyżej o 1024 B (w obie strony), a największy wolny blok nie zmalał. Do tego bufor stanu, gniazda, zamknięcia połączeń, czas od startu, wersja i **Kopiuj wynik** (bez PIN-u, tokenów, nazw sieci i adresów).
- **NIEZALICZONY** zawsze przy: anulowaniu, zniknięciu strony z ekranu, uśpieniu telefonu, braku łączności przez 90 s, restarcie tablicy.
- W czasie testu strona nie wysyła nic poza zapytaniami testu (stoi też podgląd i odświeżanie), więc tablica ma mniej pracy niż przy zwykłym używaniu pilota.
- Nowe adresy `/samotest.js` i `/api/samotest` (tras 33 z limitu 40). `/api/stan` bez zmian. Odpowiedź testu powstaje w buforze na stosie, bez alokacji; dwie nowe trasy zajmują trochę pamięci wewnętrznej w serwerze HTTP (niezmierzone).
- W symulatorze (`/pilot/`) test działa skrócony, z udawanymi liczbami i czerwonym opisem SYMULACJA.

**Co przetestować na iPhonie (Safari), po wgraniu:**
1. Ustawienia, Ekran i jasność, Autoblokada: Nigdy. Wyłączony tryb niskiego zużycia energii. Pilot tylko na jednym telefonie.
2. **Diagnostyka**, **Uruchom test po wgraniu**, poczekać ok. 30 minut z włączonym ekranem.
3. **Kopiuj wynik** i wkleić do wiadomości. Telefon po http nie ma zwykłego schowka przeglądarki, więc działa sposób zapasowy: sprawdzić, czy wkleja się cały tekst. Gdy strona napisze, że się nie udało, przytrzymać zaznaczony tekst i wybrać Kopiuj.
4. Osobno: uruchomić i po minucie zgasić ekran: po powrocie ma być NIEZALICZONY z powodem. To samo **Anuluj test**.
5. Przed testem warto, żeby tablica popracowała kilka minut po wgraniu. Pobieranie danych w trakcie może zmienić wynik: przy NIEZALICZONY powtórzyć raz i przesłać oba.

**Niekompilowane lokalnie:** zmiany w `pilot_serwer.cpp` (kompiluje je tylko workflow `firmware`).


## 10Y LT i próg dla serii miesięcznych (8.12.2026)

Wartość 4,57 jest prawdziwa (EBC i Eurostat, szacunek, rewizja czerwca-października). Dla rentowności miesięcznych próg kwarantanny wynika teraz z historii serii (`docs/03_dane.md`). Zmiana tylko w automacie: zacznie działać po scaleniu do `main`.

## Pomiar ciszy pilota (8.12.2026)

Odczyt z 9c569bc: "po 130 s ciszy: -4620 B" przy 4 otwartych gniazdach, a cała pamięć stała, więc to nie wyciek. Od 11.12.2026 wiersz "pamięć pilota" podaje netto po ciszy tylko przy wszystkich zamkniętych gniazdach; przy otwartych pisze "pomiar niemożliwy: N gniazd otwartych" i nie podaje liczby. Telefon bywa, że trzyma połączenia długo: zamknij kartę pilota i poczekaj ok. 3 minuty, potem otwórz i odczytaj.

## Kolejka z 11.12.2026 (na sprzęcie nieuruchomione, nic na main)

Do wgrania po wdrożeniu N1 (okno do uzgodnienia, patrz raport). Szczegóły i powody: `docs/decyzje_bez_pytania.md`, sekcja "Kolejka z 11.12.2026".

**Zmiany:**
1. **Pasek (Notowania, WIG20, MAG 7):** jeden wspólny komponent ruchu; WIG20 i MAG 7 rysują klatkę na każdej granicy diody (45/46 ms zamiast 100 ms), więc przesuwają się o dokładnie jedną diodę, bez skoków o 2-3. Test 60 s dla trzech ekranów w `tests/test_pasek_ruch.cpp`.
2. **Rysowanie z telefonu:** kreska pojawia się pod palcem od razu, niezależnie od sieci; sesja otwiera się w tle, paczki do tablicy co 60 ms. Test z udawanym dotykiem: `tests/pilot_js/rysuj_dotyk.test.js`.
3. **Pierwsza klatka ekranu:** mapa na następną minutę i niebo F5 (w sezonie) składają się z wyprzedzeniem po jednym wierszu w wolnych chwilach klatek; wejście na ekran to kopiowanie. Nie dotyczy Księżyca i nieba oraz Układu Słonecznego (nadal liczą się w pierwszej klatce).
4. **Stos loopTask:** Diagnostyka, wiersz "Stos rysowania (loopTask) per ekran" wskazuje ekran, który obniżył zapas (poniżej 4 KB: poprawka).
5. **Pamięć po zerwaniu WiFi:** mDNS nie restartuje się po zerwaniu krótszym niż 10 s; nowy wiersz "mDNS: ponowne uruchomienia zmierzone N, razem wolna pamięć ... B".
6. **Pomiar ciszy pilota:** liczba tylko przy zamkniętych gniazdach, inaczej "pomiar niemożliwy: N gniazd otwartych".
7. **Błąd pobrania:** historia pisze "wynik: bez zmian (norma) (HTTP 304)" zamiast liczby; przyczyna ostatniego nieudanego pobrania zostaje w Diagnostyce po późniejszych sukcesach.

**Czego nie sprawdzono na sprzęcie:** czas pierwszej klatki (pkt 3, cel poniżej 100 ms przy przełączeniu), gładkość paska na panelach (pkt 1), rysowanie na iPhonie z Safari (pkt 2), zachowanie mDNS po krótkim zerwaniu: czy `tablica.local` odpowiada po zerwaniu 2 s (pkt 5), liczby stosu (pkt 4).

**Co odczytać po wgraniu:** Diagnostyka: czas klatki per ekran (pierwsze klatki F5, Mapa), stos per ekran, wiersz mDNS po zerwaniu WiFi, wiersz "pamięć pilota". Na iPhonie: narysować kreskę palcem w pełnym ekranie, także po obrocie.

## Stabilizacja i poprawki z 12-15.12.2026 (na sprzęcie nieuruchomione, nic na main)

Lista dla PR firmware -> main (zakres 9c569bc..firmware, 30 commitów plus poniższe). **PR otworzyć dopiero, gdy N1 będzie zielone, nie scalać bez zgody.** Powody i alternatywy: `docs/decyzje_bez_pytania.md`, raporty `docs/raport_stabilizacja_2026-12-11.md` i `docs/raport_stabilizacja_2026-12-12.md`.

**Zmiany widoczne na tablicy:**
1. **Sanie na ekranie świątecznym:** przelot trwa dłużej o ogon iskier (38 diod drogi, ta sama prędkość), więc ostatnia iskra zjeżdża za brzeg ekranu zamiast znikać razem z saniami. Okres przelotów bez zmian (24 s, w święta 14 s), przerwa między przelotami krótsza o ok. 3 s (w święta o ok. 2 s). Test: w ostatniej klatce przelotu i w pierwszej po nim ekran jest taki sam jak bez sań, w obu kierunkach. Tryb makiety (przelot za przelotem) bez zmian. Odstępstwo od makiety zapisane w `tools/podglad/makieta_f5.js` (czwarte).
2. **Napis użytkownika na pasku** idzie tym samym komponentem ruchu co paski (po jednej diodzie, test 60 s).
3. Pozostałe zmiany ekranów i pilota z kolejki 11.12 (pasek WIG20 i MAG 7, rysowanie pod palcem, przygotowanie mapy i F5 z wyprzedzeniem): sekcja wyżej.

**Zmiany tylko na stronie pilota:**
4. **Diagnostyka:** długie listy (czasy per ekran, pamięć co 10 min, stosy, zacięcia, dziennik awarii) są pod osobnym adresem `/api/diagnostyka` i pobierają się po rozwinięciu sekcji, od razu i jednym zapytaniem naraz, potem w zwykłym cyklu. `/api/stan` ma zapas 13 KB w teście największego stanu (cel był 4 KB).
5. Lista wierszy Diagnostyki w `docs/INSTRUKCJA.md` jest generowana ze strony i sprawdzana testem.

**Bez zmian zachowania (podział kodu):** `pilot_serwer.cpp` (stan, trasy, serwer), ekran świąteczny (niebo, krajobraz, ekran), `main.cpp` (start, pobieranie, klatka, stan dla pilota). Golden i testy identyczne. **Kompilację i działanie tych plików potwierdza tylko CI i sprzęt.**

**CI i narzędzia:** `-Wunused` w kompilacji firmware i cppcheck (martwy kod) w workflow `testy`, usunięty martwy kod; podgląd `/proby/` buduje się też po zmianie samej strony pilota; zasada nazw w `CLAUDE.md`.

**Dane (automat):** adnotacje 8 pozycji kalendarza bez daty (źródło i kiedy sprawdzić ponownie), bez nowych dat: oficjalne strony nie podają ich na 15.12.2026 (`pipeline/kalendarz_terminy.yaml`).

**Czego nie sprawdzono na sprzęcie:** sanie z ogonem na panelach, kompilacja po podziale plików działa w CI, ale zachowanie pętli rysowania i pilota po podziale trzeba zobaczyć na tablicy (czas klatki per ekran, stos, pilot po wgraniu: Test po wgraniu).

**Co odczytać po wgraniu:** Diagnostyka rozwinięta: czy wszystkie listy się wypełniają; czas klatki per ekran bez pogorszenia względem 9c569bc; ekran świąteczny przez kilka przelotów sań (iskry znikają za brzegiem).

## N1 na main (15.12.2026) i scalenie do firmware

`main` ma od 15.12.2026 N1 (PR #4 i #5, 6d6abdb): kopie w prywatnym repo (`kopie-n1`, `przywroc-dane-n1`), stan automatu w prywatnym repo (publicznie tylko przykłady), nowy `strona.yml`, `tools/prywatne_repo.py`, `tools/kopie_n1.py`, `tools/odswiezono.py`, instrukcja `docs/n1/INSTRUKCJA_WDROZENIA.md`. Gałąź `firmware` ma to scalone (6cd59ab, jedyny konflikt: wiersz o resecie szczytu w `docs/03_dane.md`, zostało sformułowanie z `main` plus wiersz o rentownościach miesięcznych z `firmware`). **Zachowanie bez zmian**: PR firmware -> main zmienia z plików N1 tylko `strona.yml` (jeden dodatkowy krok: test pilota w symulatorze, `continue-on-error`, tylko ostrzega) i dokumentację.

**Przed PR:** właściciel potwierdza "kalendarz OK" (`kalendarz.json` z prywatnego main po próbie 07:51 i po godzinie). Dopiero wtedy otworzyć PR, nie scalać bez zgody.
