# 10. Prywatne repo z danymi

Plan zatwierdzony przez właściciela 29.11.2026 (etapy 0-3; etap 4 osobno, jeszcze nie).

| Etap | Co | Stan |
|---|---|---|
| 0 | prywatne repo `tablica-led-dane`, klucz zapisu, token odczytu | repo, klucz wdrożeniowy (Read/write) i sekret dodane 30.11.2026; pliki klucza usunięte z komputera; token wygasa 29.11.2027 |
| 1 | automat zapisuje tam równolegle: `dane.json` i pamięć, jeden nadpisywany commit | działa od 30.11.2026 |
| 2 | symulator czyta z prywatnego repo tokenem | działa na prawdziwym repo, sprawdzone przez właściciela 30.11.2026 |
| 3 | dane znikają z publicznego repo i strony | N1 etap 2 (gałąź `n1-etap2`), decyzja właściciela z 5-6.12.2026; wdrożenie wg `docs/n1/INSTRUKCJA_WDROZENIA.md`, działa od scalenia PR |
| 4 | czyszczenie historii git | osobno, później |

## Etap 0: kroki

Dwie rzeczy są tajne: **prywatny klucz** i **token**. Wpisuje je tylko właściciel. Claude in Chrome ma ich nie widzieć, nie kopiować i nie robić zrzutów ekranu, gdy są na ekranie.

### A. Na komputerze (PowerShell, wykonujesz osobiście)

Utworzenie pary kluczy; na dwa pytania o hasło naciśnij Enter (klucz bez hasła, bo używa go automat):

```powershell
ssh-keygen -t ed25519 -C "automat tablicy" -f "$env:USERPROFILE\tablica_klucz"
```

### B. Polecenie dla Claude in Chrome

Wklej całość:

```text
Pomóż mi ustawić GitHuba dla projektu tablica-led (konto aoszczepalski). Zasady: nie wpisujesz, nie kopiujesz
i nie odczytujesz żadnych kluczy ani tokenów. W krokach oznaczonych STOP przygotuj formularz, napisz mi, co
mam zrobić, i czekaj bez zrzutów ekranu i bez czytania strony, aż napiszę "gotowe". Jeśli GitHub poprosi
o hasło albo kod, ja je wpiszę. Nie zmieniaj niczego poza tym, co niżej.

1. https://github.com/new : Owner aoszczepalski, Repository name tablica-led-dane, widoczność Private,
   zaznacz "Add a README file". Pokaż mi ustawienia i po mojej zgodzie kliknij "Create repository".

2. STOP. https://github.com/aoszczepalski/tablica-led-dane/settings/keys/new : Title "automat tablicy (zapis)",
   zaznacz "Allow write access". Ja wklejam klucz publiczny do pola "Key" i klikam "Add key".

3. STOP. https://github.com/aoszczepalski/tablica-led/settings/secrets/actions/new : Name DANE_DEPLOY_KEY.
   Ja wklejam klucz prywatny do pola "Secret" i klikam "Add secret". Uwaga: to repo to tablica-led (publiczne),
   a nie tablica-led-dane.

4. STOP. https://github.com/settings/personal-access-tokens/new : Token name "tablica odczyt";
   Resource owner aoszczepalski; Expiration: Custom, dokładnie rok od dzisiaj; Repository access:
   "Only select repositories" i wybrane tylko tablica-led-dane; Permissions, Repository permissions:
   "Contents" ustaw na "Read-only". Żadnych innych uprawnień (Metadata: Read-only dodaje się samo) i żadnych
   uprawnień konta. Wypisz mi ustawienia. Klikam "Generate token"
   i kopiuję token ja, nie ty.

5. Po moim "gotowe" sprawdź i zgłoś, niczego nie zmieniając:
   - tablica-led-dane jest Private,
   - w jego Deploy keys jest "automat tablicy (zapis)" z dostępem Read/write,
   - w tablica-led, Settings, Secrets and variables, Actions jest sekret DANE_DEPLOY_KEY,
   - na https://github.com/settings/personal-access-tokens jest "tablica odczyt": podaj datę ważności
     i zakres. Nie otwieraj niczego, co pokazywałoby wartość tokenu.
```

### Co robisz w krokach STOP

Przed krokiem 2, klucz publiczny do schowka:

```powershell
Get-Content "$env:USERPROFILE\tablica_klucz.pub" | Set-Clipboard
```

Przed krokiem 3, klucz prywatny do schowka:

```powershell
Get-Content -Raw "$env:USERPROFILE\tablica_klucz" | Set-Clipboard
```

Zaraz po kroku 3 usuń pliki z kluczami i wyczyść schowek (jeśli masz włączoną historię schowka, Win+V, wyczyść ją też):

```powershell
Remove-Item "$env:USERPROFILE\tablica_klucz", "$env:USERPROFILE\tablica_klucz.pub"
```

```powershell
Set-Clipboard -Value " "
```

W kroku 4 skopiuj token do menedżera haseł. Wpiszesz go w symulatorze (niżej). Datę ważności wpisz w `09_odswiezanie.md` albo podaj, a zostanie dopisana.

## Sprawdzenie etapów 1 i 2

1. GitHub → `tablica-led` → Actions → `strona` → Run workflow → zaznacz **Odśwież teraz**. W zadaniu `budowa` na stronie przebiegu (Annotations) ma być `Zapisane w prywatnym repo: ...`. `Brak sekretu` znaczy, że krok 3 się nie udał. Żółte ostrzeżenie znaczy, że zapis padł (zwykle klucz bez "Allow write access").
2. W `tablica-led-dane` jest `dane.json` i dokładnie jeden commit.
3. Symulator (https://aoszczepalski.github.io/tablica-led/) → Dane → **Prywatne (z tokenem)** → wklej token → **Zapisz token**. Znacznik u góry: `DANE: prawdziwe, prywatne`.
4. Odświeżanie: przy działającym budziku (`09_odswiezanie.md`) po ok. 40 minutach **Pobierz teraz** pokazuje nowszą godzinę w "Wygenerowane".
5. Brak dostępu: **Usuń token** → liczby zostają, robią się żółte, w pasku `! BRAK DOSTEPU (TOKEN)`. Potem wklej token z powrotem.

Dopiero po punktach 1-4 pytanie o zgodę na etap 3.

## Etap 3 (jeszcze nie)

Usunięcie `dane.json` z publicznej strony, skasowanie gałęzi `dane` (pamięć automatu przechodzi do prywatnego repo), zastąpienie nagrań testowych sztucznymi, brak liczb w podsumowaniach przebiegów, kontrola świeżości czytająca prywatny plik, symulator domyślnie na danych przykładowych. Stare liczby zostaną w historii git do etapu 4.

## Ryzyka

- Pamięć przeglądarki jest wspólna dla wszystkich stron pod `aoszczepalski.github.io`: inna strona z tego konta mogłaby odczytać token. Teraz jest tam tylko symulator. Na cudzym komputerze nie wklejać.
- Klucz zapisu leży w sekretach publicznego repo. Dostają go tylko przebiegi z gałęzi `main` tego repo, nie dostają go cudze pull requesty. Można go w każdej chwili usunąć w Deploy keys.
- Prywatne miejsce rozwiązuje tylko zakazy publikowania (`08_dzienne_10y.md`), nie zakaz automatycznego pobierania ani wymóg zgody na kopiowanie.

## Wymagania dla firmware (Etap 5)

- Pobieranie `https://api.github.com/repos/aoszczepalski/tablica-led-dane/contents/dane.json` wyłącznie przez HTTPS z weryfikacją certyfikatu serwera GitHuba (np. `esp_crt_bundle`). Nigdy trybu bez weryfikacji.
- Nagłówki: `Authorization: Bearer <token>`, `Accept: application/vnd.github.raw+json`, `X-GitHub-Api-Version: 2026-03-10`, `User-Agent` (GitHub go wymaga), przy kolejnych pobraniach `If-None-Match` z ostatnim `ETag`.
- Token w pamięci nieulotnej (NVS), wpisywany w panelu ustawień. Nie w kodzie, nie w repo, nie w gotowym obrazie programu, nie w dzienniku na porcie szeregowym, nie w adresie. Panel pokazuje tylko, czy token jest zapisany.
- Ostatni dobry `dane.json` w pamięci nieulotnej; po restarcie wczytywany przed pierwszym pobraniem.
- Brak tokenu, `401`, `404` albo `403` (poza wyczerpanym limitem: `x-ratelimit-remaining: 0`): ustawić `BoardData::accessDenied` i zostawić dane. Błędy sieci, `429` i `5xx` tej flagi nie ustawiają. Udane pobranie ją kasuje.
- Ten sam podział przypadków ma `sim/web/prywatne.js` z testem `tests/sim/prywatne.mjs`.
- Wykonane w Etapie 5 (30.11.2026, `firmware/`), do sprawdzenia na sprzęcie. Szyfrowanie pamięci NVS nie jest włączone: kto ma płytkę w ręku, może odczytać token (tylko do odczytu jednego repo; w razie utraty płytki usuń token na GitHubie).

## Nieudana kopia nie jest cicha (audyt 12.2026, B11)

Tablica czyta `dane.json` z tego prywatnego repo (Contents API), a publiczne Pages służą symulatorowi i jako kopia. Gdy krok "Kopia danych w prywatnym repo" zawiedzie (np. wygasł klucz zapisu), strona publiczna nadal się publikuje, ale:

- krok zapisuje znacznik `kopia_prywatna` w pamięci automatu (`pipeline/kopia_znacznik.py`), a następny przebieg dopisuje do `ostrzezenia` w `dane.json` komunikat `BRAK: KOPIA PRYWATNA (GITHUB)`; udana kopia kasuje znacznik (komunikat widać więc na tablicy dopiero po powrocie kopii, bo do tego czasu tablica dostaje stary plik),
- po publikacji strony zadanie `kopia_kontrola` kończy cały przebieg na czerwono.

Niesprawdzone w prawdziwym przebiegu Actions (lokalnie testowane: znacznik, ostrzeżenie, schemat, składnia workflow).

## N1 etap 2: stan automatu w prywatnym repo

Po wdrożeniu `strona.yml` czyta i zapisuje stan tylko w prywatnym repo (`tools/prywatne_repo.py`).

| Gałąź prywatnego repo | Co | Jak zapisywana |
|---|---|---|
| `stan` | pamięć automatu: `stan.json`, `historia/`, `dane.json`, `kalendarz.json` | zwykłe commity, nic ich nie nadpisuje |
| `main` | `dane.json`, `kalendarz.json`, README: to czyta tablica | jeden nadpisywany commit |
| `kopie` | raz na dobę (data UTC) cały stan | zwykłe commity |
| `spolki`, `heatmapy` | osobne automaty (`spolki.yml`, `heatmapy.yml`) | bez zmian, N1 ich nie dotyka |
| `archiwum-dane`, `nagrania` | jednorazowe kopie z etapu 1 (`kopie-n1`) | zwykłe commity |

Skąd czyta program tablicy (sprawdza to `pipeline/testy/test_n1_firmware.py`):

| Adres | Gałąź i plik | Po etapie 2 |
|---|---|---|
| `contents/dane.json` (`siec.cpp`) | domyślna (`main`), `dane.json` | zapisuje krok "Pliki dla tablicy" |
| `contents/kalendarz.json` (`pliki_dodatkowe.h`) | domyślna (`main`), `kalendarz.json` | zapisuje krok "Pliki dla tablicy"; gdy w stanie go brak, zostaje poprzedni |
| `contents/spolki.json?ref=spolki` | `spolki` | bez zmian |
| `contents/heatmapy.json?ref=heatmapy` | `heatmapy` | bez zmian |
| `aoszczepalski.github.io/tablica-led/instalator/` (`portal.cpp`) | publiczne Pages z gałęzi `wydanie` | bez zmian |

- Źródłem stanu jest ta z gałęzi `stan` i `main`, która ma `stan.json` i nowszy commit (pierwsze wdrożenie i powrót po cofnięciu czytają `main`).
- Błąd klonu albo odczytu stanu to czerwony przebieg i żaden zapis. Uszkodzony najnowszy `stan.json`: automat bierze poprzedni commit (B3). Bez czytelnej poprzedniej wersji przebieg się zatrzymuje, nie zaczyna od pustego stanu.
- Nieudany zapis plików dla tablicy: znacznik w pamięci, ostrzeżenie w następnym `dane.json` i czerwone `kopia_kontrola` (B11).
- Publiczne `dane.json` i `kalendarz.json` to przykłady z paczki symulatora, `odswiezono.json` ma sam czas (`tools/odswiezono.py`).
- Gałąź `dane` w publicznym repo przestaje być zapisywana (zostaje z liczbami z chwili wdrożenia); jej skasowanie i historia git osobno.
- Cofnięcie: `docs/n1/INSTRUKCJA_WDROZENIA.md`.
