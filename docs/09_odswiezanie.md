# 09. Odświeżanie danych

Automat (`.github/workflows/strona.yml`) budzi zewnętrzny serwis cron-job.org: co 5 minut wysyła do GitHuba jedno zapytanie (zmierzona mediana odstępu między budzeniami: 5,0 min). Automat buduje nowy `dane.json` tylko wtedy, gdy czas z publicznego `odswiezono.json` (sam czas ostatniego odświeżenia) ma co najmniej 25 minut, więc dane odświeżają się mniej więcej co pół godziny. Oprócz tego automat rusza po każdym wypchnięciu zmian na `main` i ręcznie. Harmonogramu GitHuba nie używamy: od 29.11.2026 nie uruchomił się ani razu, a GitHub sam wyłącza takie harmonogramy po 60 dniach bez zmian w publicznym repo.

## Tokeny i daty ważności

Datę wpisuje się tu po utworzeniu i po każdym odnowieniu (sam token nigdy). Przypomnienie w kalendarzu tydzień wcześniej.

| Token | Do czego | Repo i uprawnienie | Gdzie wpisany | Ważny do |
|---|---|---|---|---|
| `tablica-led budzik` | uruchamia automat | `tablica-led`, Actions: Read and write | cron-job.org | **29.11.2027** (przypomnieć 22.11.2027) |
| `tablica odczyt` | czyta dane | `tablica-led-dane`, Contents: Read-only, ważność 1 rok | symulator (pamięć przeglądarki), później tablica | **29.11.2027** (przypomnieć 22.11.2027) |

Klucz zapisu `automat tablicy (zapis)` (sekret `DANE_DEPLOY_KEY`) nie ma daty ważności.

## Zapytanie do wpisania w cron-job.org

| Pole | Wartość |
|---|---|
| Metoda | `POST` |
| Adres | `https://api.github.com/repos/aoszczepalski/tablica-led/actions/workflows/strona.yml/dispatches` |
| Co ile | co 5 minut |

Nagłówki (nazwa i wartość):

```
Authorization: Bearer TOKEN
Accept: application/vnd.github+json
X-GitHub-Api-Version: 2026-03-10
Content-Type: application/json
```

Treść:

```
{"ref":"main"}
```

W miejsce `TOKEN` wpisujesz swój token, zostawiając słowo `Bearer` i spację przed nim. Poprawna odpowiedź to `200` (albo `204`).

## Ustawienie (raz)

1. **Token na GitHubie:** zdjęcie profilu → Settings → Developer settings → Personal access tokens → Fine-grained tokens → Generate new token.
   - Token name: `tablica-led budzik`.
   - Expiration: np. rok. Zapisz datę w kalendarzu z przypomnieniem tydzień wcześniej.
   - Repository access: **Only select repositories** → tylko `tablica-led`.
   - Permissions → Repository permissions → **Actions: Read and write**. Nic więcej.
   - Generate token i skopiuj go (GitHub pokazuje go tylko raz).
2. **cron-job.org:** załóż konto, utwórz zadanie z adresem i godzinami jak wyżej; metodę, nagłówki i treść ustawia się w ustawieniach zaawansowanych zadania. Włącz powiadomienie e-mail o błędach. Zrób przebieg próbny.
3. **Sprawdzenie:** GitHub → Actions → `strona`: powinien pojawić się nowy przebieg opisany jako uruchomiony ręcznie.

Token trzymaj tylko w cron-job.org. Nie wklejaj go do czatu, pliku ani repo. Pozwala uruchamiać i zatrzymywać przebiegi automatu w tym jednym repo, bez dostępu do zmiany kodu. Jeśli mógł wyciec, usuń go na GitHubie i zrób nowy.

## Co zrobić, gdy dane przestają się odświeżać

Objawy: żółta kropka w rogu i napis `! DANE Z dd.mm GG:MM, BRAK POLACZENIA` (od poniedziałku do piątku, po 3 godzinach; w weekend tablica o tym nie ostrzega) albo kolejne wartości robiące się żółte.

1. **Otwórz plik:** https://aoszczepalski.github.io/tablica-led/odswiezono.json i zobacz `wygenerowano_utc` (publiczne `dane.json` to od N1 tylko przykład, prawdziwe są w prywatnym repo; czas UTC: w Warszawie zimą godzina więcej, latem dwie). Młodszy niż ok. 45 minut: automat działa, problem jest po stronie tablicy (WiFi, zasilanie).
2. **Sprawdź budzik** w cron-job.org, historię zadania:

| Co widać | Co to znaczy | Co zrobić |
|---|---|---|
| `200` lub `204` | budzik działa | przejdź do punktu 3 |
| `401` | token wygasł albo wpisany z błędem | odnów token (niżej) |
| `403` | token nie ma uprawnienia Actions: Read and write | popraw uprawnienie |
| `404` | literówka w adresie albo token bez dostępu do repo | porównaj adres, sprawdź Repository access |
| `422` | zła treść zapytania albo automat wyłączony | treść ma być dokładnie `{"ref":"main"}`; sprawdź punkt 3 |
| brak nowych wpisów | zadanie wyłączone | włącz je w cron-job.org |

3. **Sprawdź GitHuba:** Actions → `strona`. Zielony przebieg trwający kilkanaście sekund z pominiętym zadaniem `budowa` jest normalny (dane były świeże). Czerwony: otwórz i zobacz, który krok padł. Jeśli GitHub pokazuje, że workflow jest wyłączony, naciśnij **Enable workflow**.

## Ręczne odświeżenie

Actions → `strona` → **Run workflow** → gałąź `main` → zaznacz **Odśwież teraz** → Run workflow. Nowy plik pojawia się po kilku minutach. Bez zaznaczenia przebieg odświeży dane tylko wtedy, gdy mają co najmniej 25 minut.

## Odnowienie tokenu odczytu (`tablica odczyt`)

Objawy braku dostępu: czerwona kropka, `! BRAK DOSTEPU (TOKEN), DANE Z dd.mm GG:MM`, wszystkie liczby żółte (stare dane zostają na ekranie). Bez żadnych zapisanych danych: `BRAK DANYCH: SPRAWDZ TOKEN`.

1. GitHub → Settings → Developer settings → Fine-grained tokens → `tablica odczyt` → **Regenerate token**, ważność 1 rok. Sprawdź, że zakres to nadal tylko `tablica-led-dane` i Contents: Read-only. Skopiuj do menedżera haseł.
2. Symulator → Dane → Prywatne (z tokenem) → wklej → **Zapisz token**. Znacznik ma być `DANE: prawdziwe, prywatne`.
3. Tablica: przytrzymaj BOOT 3 sekundy, na telefonie wklej token i zapisz (`INSTRUKCJA.md`, punkt 6).
4. Wpisz nową datę w tabeli na górze i w kalendarzu.

Token wygasł albo mógł wyciec: usuń go na GitHubie i zrób nowy (kroki w `10_prywatne_repo.md`). Nie wklejaj go do czatu, pliku ani adresu strony.

## Odnowienie tokenu budzika

Kiedy: przed datą ważności, po odpowiedzi `401` albo od razu, gdy token mógł wyciec.

1. GitHub → Settings → Developer settings → Fine-grained tokens → `tablica-led budzik` → **Regenerate token**, ustaw nową datę ważności, skopiuj.
2. cron-job.org → zadanie → nagłówek `Authorization` → podmień token (`Bearer ` zostaje).
3. Przebieg próbny: ma wrócić `200` lub `204`. Zapisz nową datę w kalendarzu.

Nie sprawdzone: nazwy przycisków w cron-job.org (mogą się różnić) i samo wywołanie z tokenem, bo token wpisuje tylko właściciel.

## Okna po otwarciu rynków (4.12.2026)

Zwykle dane budują się najwyżej co 25 minut. Tuż po otwarciu rynków z paska pierwsze ceny pojawiają się w ciągu minut, więc
w pierwszych 35 minutach po otwarciu każdego z nich (Xetra 9:00, USA 15:30, Tokio i Seul 9:00 czasu lokalnego,
kontrakty na złoto, srebro i ropę: niedziela-czwartek 18:00 czasu Nowego Jorku) dane budują się od nowa po każdym punkcie
+2, +7, +15 i +30 minut (`pipeline/okna_otwarcia.py`, godziny z kalendarzy giełd, święta i zmiana czasu wliczone;
święta CME dla kontraktów pominięte). Bieżące kursy paska biorą się wtedy ze źródeł, a nie z pamięci automatu.
Budzenie jest co 5 minut, więc każdy punkt łapie się przy najbliższym budzeniu (poza oknami nic się nie buduje, tylko
jedno szybkie sprawdzenie). GPW nie ma okna po otwarciu: WIG, WIG20, mWIG40 i sWIG80 są publikowane dopiero po sesji
(`docs/03_dane.md`). Tablica w tych
oknach pyta o plik co 5 minut, a przed otwarciem budzi się 3 minuty po nim (`minutesToNextFetchNearOpens`).
Kontrakty nie mają okna po stronie tablicy (zwykły odstęp).

Kiedy faktycznie pojawia się pierwsza cena sesji, pokaże raport przebiegu (sekcja "Pierwsza cena dnia");
pomiar zacznie się przy najbliższych otwarciach. Raport ma sekcję "Pierwsza cena dnia" (przebieg, w którym cena z dzisiejszą datą pojawiła się pierwszy raz).

## Okna po fixingach i publikacjach rentowności (5.12.2026)

Te same punkty +2, +7, +15 i +30 minut obowiązują po fixingu NBP (ok. 12:00 czasu warszawskiego, dni robocze GPW), po fixingu EBC
(ok. 16:00 czasu frankfurckiego, dni robocze Xetra) i po typowej godzinie publikacji dziennych rentowności każdego kraju
(zamknięcie sesji kraju plus opóźnienie źródła z `pipeline/opoznienia_publikacji.json`). Dla Polski (BondSpot) punkt wypada ok. 1 h po zamknięciu GPW, czyli po drugim fixingu (do 5.12.2026 wypadał rano, po wstępnym; `lag_h` +1,0, próbki z drugiego fixingu do zebrania). Okno otwarcia obejmuje też Londyn
(ropa Brent). Okna mają rodzaje: `pasek` (kursy paska od nowa, flaga `--wymus-pasek`) i `10y` (dzienne źródła rentowności
od nowa, `--wymus-10y`); `strona.yml` ustawia je z wyjść `okno_pasek` i `okno_10y`. Tablica sama pyta o plik wg własnego
harmonogramu (`minutesToNextFetchNearOpens`): oprócz otwarć rynków pyta też wokół każdej chwili z pliku (`szara_od_utc` pozycji
paska, `szara_od_utc` i `zolta_od_utc` rentowności): budzi się na `kEventLeadMinutes` (5) minut przed nią i przez
`kOpenWindowMinutes` (35) minut po niej pyta co 5 minut. Chwile z pliku zawierają już tolerancję (typowe opóźnienie źródła
plus 5 minut), więc po fixingach NBP i EBC i terminach publikacji 10Y tablica zobaczy nowe dane kilka minut po nich.

### Okna decyzji banków centralnych (5.12.2026)

Decyzja właściciela: tablica pyta o `dane.json` częściej także wokół decyzji banków centralnych, tak jak przy otwarciach i fixingach: budzi się `kEventLeadMinutes` (5) minut przed terminem i przez `kOpenWindowMinutes` (35) minut po nim pyta co 5 minut (przykład: EBC 17.12.2026, 14:15 czasu warszawskiego, to pobrania od 14:10 do 14:50, dziewięć sztuk). Terminy bierze z wczytanego `kalendarz.json`: zdarzenia `rodzaj: bank` z godziną (`utc`) i ważnością 2-3 (`kBankDecisionMinImportance`), bez nowych pól w `dane.json` (`minutesToNextFetchNearOpens`, `firmware/logika/pobieranie.cpp`, dane z `BoardData::calendar`). Zasady: bez wczytanego kalendarza nie ma okien decyzji (zachowanie jak przed zmianą); decyzja bez godziny (BoJ, RPP) nie ma okna; kilka decyzji tego samego dnia daje osobne okna; okno idzie za chwilą UTC z pliku, więc zmiana czasu i granica doby nie wymagają osobnej obsługi; okna z różnych źródeł (otwarcia, fixingi, publikacje, decyzje) się nie sumują, bo liczy się jedno najbliższe pytanie (minimum, nie krócej niż co 5 minut). Same pobranie `dane.json` nie ma zgody wg pamięci (idzie zawsze); zgoda wg pamięci dotyczy plików dodatkowych (26 KB wolnej, blok 16 KB; brak pamięci to odłożenie), kolejce połączeń (nigdy równolegle z plikami dodatkowymi i F8) i licznikowi C-07; bez zmian serwer odpowiada 304. Koszt: do 9 dodatkowych zapytań na decyzję (np. EBC, FOMC, BoE: kilka dni w roku na bank). Okno nie kończy się po pojawieniu WYN w kalendarzu, bo stopa w `dane.json` bywa później niż wynik. Testy: `tests/test_firmware.cpp` (`pobieranie_okna_decyzji_*`). Na sprzęcie niesprawdzone.

## Pliki dodatkowe: spolki.json i kalendarz.json (5.12.2026)

Tablica pobiera dwa pliki obok `dane.json`, z tego samego prywatnego repo i tym samym tokenem z portalu (nagłówek `Authorization`, nigdy w adresie ani dzienniku; adresy w `firmware/logika/pliki_dodatkowe.h`, stałe `kSpolkiUrl` i `kCalendarUrl`, adres `dane.json` w `firmware/src/tablica/siec.cpp`). Logika (kolejka, zgoda wg pamięci, harmonogram, przyjmowanie plików) jest przenośna: `firmware/logika/pliki_dodatkowe`, testy `tests/test_pliki_dodatkowe.cpp`.

- **Jedno połączenie naraz.** Zadanie pobierania robi po kolei: `dane.json`, potem `spolki.json`, potem `kalendarz.json`, każdy osobnym połączeniem TLS w tej samej sesji WiFi (`FetchQueue`: `begin()` odmawia, gdy coś trwa). F8 i pilot dzielą z nimi blokadę TLS z `lacze.cpp`: pobieranie zamyka trzymane połączenie F8 przed otwarciem własnego, więc nigdy nie ma dwóch sesji naraz.
- **Zgoda wg pamięci z realnego kosztu połączenia (6.12.2026).** Po zajęciu blokady, tuż przed połączeniem, liczy się BIEŻĄCA wolna pamięć wewnętrzna i największy blok: co najmniej 26 KB i 16 KB (`extraMemoryAllowsConnect`). Liczby wynikają z pomiaru, nie z progu F8 (36 KB i 20 KB, które były za ostre: po kilku godzinach tablica ma ok. 31 KB wolnej i blok 21-22 KB, kalendarz był odkładany 15 razy, a `dane.json` pobierał się poprawnie przy tych samych wartościach). Zmierzony koszt jednego połączenia to 11 KB, a największy blok w jego trakcie spada do 9 KB. Wolne 26 KB to koszt 11 KB plus 15 KB zapasu dla reszty programu (pilot, rysowanie, WiFi); blok 16 KB to ok. 1,8 razy blok w trakcie połączenia i zapas na rozdrobnienie sterty (duże bufory TLS są w PSRAM, połączenie nie potrzebuje jednego dużego bloku). Brak pamięci to odłożenie bez łączenia: ponowienie za 2, 5, potem co 10 minut, bez restartu, bez liczenia jako błąd pobierania; stary plik zostaje. Diagnostyka pokazuje wolną pamięć i blok z chwili ostatniego odłożenia. F8 zostaje przy 36 KB i 20 KB (`f8_siec.h`). Test: `tests/test_pliki_dodatkowe.cpp` (`pliki_dodatkowe_zgoda_wedlug_realnego_kosztu_polaczenia`, `..._przy_realnym_stanie_pamieci_nie_ma_odkladania`).
- **`spolki.json`: dwa razy na dobę** w dni robocze (czasu warszawskiego, z `fromWarsaw`): pierwsze pytanie 30 minut po zamknięciu GPW (17:05, czyli 17:35) i 30 minut po zamknięciu USA (22:00, czyli 22:30); stałe `kSpolkiCloseMinutes`, `kSpolkiFirstTryAfterCloseMin`. Termin jest zaspokojony, gdy plik na tablicy ma `wygenerowano_utc` nie wcześniejszy niż zamknięcie. Jeśli nie (304 albo plik jeszcze stary): ponowienie co 20 minut, najwyżej 6 odpowiedzi na termin (potem czekamy do następnego terminu, więc najwyżej 12 zapytań na dobę). Błąd sieci: 2, 5, 10 minut. 404 (pliku jeszcze nie ma): za godzinę. Po starcie z plikiem z pamięci nieulotnej termin, którego plik nie zaspokaja, jest nadrabiany od razu. W tygodniach, gdy USA mają już czas letni, a Europa jeszcze nie (8-29.03, 26-31.10), giełda w USA zamyka się o 21:00 w Warszawie, a termin zaspokaja dopiero plik wygenerowany po 22:00: automat generujący plik wcześniej niż o 22:00 dostanie ponowienia bez efektu (6 pytań, potem koniec terminu); do zmiany, gdy automat będzie gotowy.
- **`kalendarz.json`: co 45 minut** (`kCalendarRegularMin`). Uzasadnienie: daty zdarzeń i godziny zmieniają się rzadko, a wynik (WYN) w chwili publikacji łapią okna niżej, więc 45 minut to tylko siatka bezpieczeństwa (ok. 32 połączenia na dobę, każde to 18 KB chwilowego zajęcia pamięci wewnętrznej przez TLS; 30 minut dałoby 48). Okna publikacji z samego pliku: wokół każdego zdarzenia ważności 2 i 3 z godziną i jeszcze bez WYN, od 2 minut przed do 35 minut po (`kCalendarLeadMin`, `kCalendarWindowMin`), pytanie co 5 minut; wcześniej tablica budzi się na początek okna. Okna kończą się same, gdy plik zawiera już WYN. To jedyna część, która zależy od automatu: dopóki automat nie wpisuje WYN w minutach publikacji (jeszcze nie jest zrobiony), okno trwa pełne 37 minut i kosztuje do 8 zapytań na zdarzenie.
- **304.** Oba pliki idą z `If-None-Match` (ETag z ostatniego przyjętego 200), jak `dane.json`. Etag jest w pamięci RAM, więc po restarcie pierwsze pobranie jest pełne (do 8 KB).
- **Przyjmowanie plików.** Nowa treść jest wczytywana do nowego obiektu poza blokadą rysowania. Zły format (`kBadFile`) albo plik z `wygenerowano_utc` wcześniejszym niż ten, który tablica ma (`kStale`), niczego nie zmienia, ETag jest czyszczony (następne pytanie pobiera plik od nowa). Dobry plik zastępuje wskaźnik pod blokadą, poprzedni obiekt jest zwalniany po jej oddaniu, a treść trafia do pamięci nieulotnej (`/spolki.json`, `/kalendarz.json`, przez plik tymczasowy jak `dane.json`) i wraca po restarcie. Nowy `dane.json` nie gubi wskaźników na te pliki.
- **Co tablica robi bez pliku.** Przyciski WIG20, MAG 7 i KALENDARZ w pilocie są nieaktywne ("brak danych") do wczytania pliku, a do pierwszej odpowiedzi serwera o danym pliku "czekam" (`choiceAvailability` z osobnym rozstrzygnięciem dla każdego pliku; odmowa dostępu rozstrzyga od razu). Świeżość na ekranach liczy rdzeń z pól `szara_od_utc` i `zolta_od_utc`: stary plik zostaje i szarzeje, potem żółknie.
- **Licznik C-07 (pobrania na dobę) liczy tylko `dane.json`.** Pliki dodatkowe mają własne liczniki od startu (200, 304, błąd, odłożone) w Diagnostyce.

## Kalendarz (5.12.2026)

Plik `kalendarz.json` liczy ten sam przebieg co `dane.json`, a wymuszone budowanie w minutach publikacji wyników (punkty +2, +7, +15 i +30 minut po terminie z `pipeline/kalendarz_terminy.yaml` plus szacowane opóźnienie źródła, `kalendarz_min` w `pipeline/opoznienia_publikacji.json`) daje `okno_kalendarz` w `strona.yml`. Przez 12 godzin po terminie publikacji źródła pozycji są pobierane od nowa przy każdym przebiegu. Opóźnienia źródeł (FRED, Eurostat, ONS) są szacunkiem bez pomiaru. Opis: `docs/03_dane.md`, "Automat kalendarza".

### Decyzje banków centralnych (5.12.2026)

Okna `kalendarz` dla pozycji `rodzaj: bank` z godziną (EBC, FOMC, BoE) wypadają w punktach +2, +7, +15 i +30 minut po terminie decyzji (opóźnienie `stopy` w `kalendarz_min` = 0), a wszystkie źródła stop kraju decyzji są w ciągu 12 godzin po terminie brane od nowa przy każdym przebiegu (przed złożeniem `stopy` w `dane.json`, `kalendarz_auto.zrodla_stop_w_oknie`). Dzięki temu stopa w `dane.json` i WYN w `kalendarz.json` powstają z tego samego odczytu. Wcześniej stopy nie miały własnych okien (tylko odstęp 1 h dla źródeł bezpośrednich, 6 h dla BIS, NY Fed i FRED). Kiedy źródło faktycznie ma nową stopę: `docs/03_dane.md`, "Decyzje banków w kalendarzu". Pozycje bez godziny (BoJ, RPP) nie mają okna. Nie sprawdzone na żywo: opóźnienia źródeł stop po decyzji.

#### Komunikaty prasowe banków (5.12.2026)

WYN decyzji Fed, EBC i BoE pojawia się w minucie decyzji z komunikatu prasowego banku (`docs/03_dane.md`, "Komunikaty prasowe banków jako źródło WYN"), a nie ze stop tablicy. Dla pozycji `rodzaj: bank` z godziną okna budowania to: punkty +2, +7, +15 i +30 minut po terminie oraz dodatkowo cyklicznie co 5 minut od 5 minut przed terminem do 30 minut po nim (`okna_otwarcia.cykl_bankow`, `PUNKTY_BANKOW_MIN`; budzik jest co 5 minut, więc każde budzenie w tym czasie buduje dane od nowa, ok. 8 przebiegów na decyzję). Od terminu do 12 godzin po nim źródło komunikatu (kanał RSS i strona komunikatu, razem 2 zapytania) jest brane od nowa przy każdym przebiegu, dopóki komunikat nie zostanie przyjęty; po odmowie (403, 429) wstrzymane na 6 godzin w Pobieraczu, wtedy WYN idzie dotychczasowym mechanizmem. Nie sprawdzone na żywo: opóźnienie kanałów RSS względem godziny komunikatu i to, czy serwery banków odpowiadają automatom z GitHub Actions.
