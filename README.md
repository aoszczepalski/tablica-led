# Tablica LED z rentownościami

Domowa tablica 128x64 diody (4 panele P5 64x32) na ESP32-S3: stopy procentowe i rentowności 10Y, notowania, mapa świata, Księżyc i niebo, Układ Słoneczny, w sezonie ekran świąteczny, a dla przyjemności Mandelbrot i Warszawa z samolotami. Ten sam rdzeń C++ rysuje na tablicy i w symulatorze w przeglądarce.

**Symulator:** https://aoszczepalski.github.io/tablica-led/

**Dane:** prawdziwe tylko w prywatnym repo (`docs/10_prywatne_repo.md`); na stronie `dane.json` to dane przykładowe, a https://aoszczepalski.github.io/tablica-led/odswiezono.json pokazuje czas ostatniego odświeżenia (co pół godziny)

**Stan:** ekrany działają w symulatorze na prawdziwych albo przykładowych danych. Firmware kompiluje się w GitHub Actions, ale na sprzęcie nie był jeszcze uruchamiany.

## Struktura

| Katalog | Co zawiera |
|---|---|
| `core/` | rdzeń C++17 bez Arduino: ekrany, czytanie `dane.json`, astronomia i orbita ISS, czas, plan doby, model panelu i prądu |
| `core/fonts/`, `core/assets/` | pliki generowane z makiet i z `assets/` (nie edytować) |
| `sim/` | symulator: mostek do rdzenia (`api.cpp`) i strona (`web/`) |
| `pipeline/` | automat danych (Python): źródła, składanie `dane.json`, schemat, testy na nagranych odpowiedziach |
| `mock/` | przykładowe dane z makiet (`dane.json` z `"mock": true`) |
| `tests/` | testy natywne, test symulatora i wzorce golden ekranów (`tests/golden/`) |
| `tools/` | testy, generatory, podgląd makiet, skrypty map, nagrywanie samolotów |
| `firmware/` | program tablicy i test paneli (PlatformIO, ESP32-S3) |
| `design/` | zatwierdzone makiety (`finalna/`) i archiwum |
| `assets/` | mapy świata i mapa Księżyca |
| `docs/` | opis ekranów, sprzętu, danych, symulatora i decyzji |

## Automat danych

Działa w GitHub Actions (przebieg „strona”): co pół godziny pobiera dane, sprawdza je i publikuje razem z symulatorem. Co się udało i które źródło zawiodło, widać w podsumowaniu przebiegu w zakładce „Actions”. Źródła i zasady: `docs/03_dane.md`. Automat budzi co 10 minut cron-job.org; co zrobić, gdy dane przestają się odświeżać: `docs/09_odswiezanie.md`. Prywatne repo z danymi i tokeny: `docs/10_prywatne_repo.md`. Wgrywanie programu na tablicę i pierwsze uruchomienie: `docs/INSTRUKCJA.md`.

Próba na własnym komputerze (zapisuje `build/dane.json`):

```powershell
.\.venv\Scripts\python.exe -m pipeline --stan build/stan --wyjscie build/dane.json
```

This product uses the FRED® API but is not endorsed or certified by the Federal Reserve Bank of St. Louis. Serie należące do dostawców (np. S&P 500, Nikkei) mają ich prawa autorskie.

## Warszawa z samolotami: źródła i nagrania

- Samoloty: [adsb.fi](https://adsb.fi) (użytek osobisty, niekomercyjny); zapas: airplanes.live.
- Mapa: [© OpenStreetMap](https://www.openstreetmap.org/copyright) (ODbL).
- Trasy: adsbdb, tylko w pamięci tablicy. W repo wyłącznie zmyślone trasy testowe.

Nowe nagranie ruchu (15 minut, plik w `tests/f8/`):

```powershell
.\.venv\Scripts\python.exe tools\f8\nagraj.py
```

## Symulator na komputerze

Wersja w internecie buduje się i publikuje sama po każdej zmianie na gałęzi `main` (Emscripten w GitHub Actions). Podgląd lokalny pokazuje dane przykładowe. Lokalnie, po przygotowaniu opisanym niżej:

```powershell
.\.venv\Scripts\python.exe tools\buduj_symulator.py
```

```powershell
python -m http.server 8123 --bind 127.0.0.1 --directory build\pages
```

Potem otwórz http://localhost:8123 w przeglądarce.

## Testy

Potrzebne: Python 3.12 i Node 24. Jednorazowe przygotowanie (PowerShell, w katalogu projektu):

```powershell
python -m venv .venv
```

```powershell
.\.venv\Scripts\python.exe -m pip install -r requirements-dev.txt
```

Uruchomienie wszystkich testów:

```powershell
.\.venv\Scripts\python.exe tools\testy.py
```

Na końcu powinno być `WSZYSTKO OK`. Obrazek z tym, co narysował rdzeń C++, ląduje w `build/wzornik.png`.

Co sprawdzają:

1. Czcionki, flagi, ikony, mapy i Księżyc w C++ są aktualne względem źródeł.
2. Rdzeń C++ rysuje i formatuje identycznie jak kod makiet (te same operacje, porównanie dioda po diodzie).
3. Siedem ekranów (w tym świąteczny, Mandelbrot i Warszawa) jest identycznych ze 158 wzorcami z makiet.
4. Testy jednostkowe (uszkodzone pliki danych, fazy sesji, czas w miastach, orbita ISS, ocena nieba, plan doby, prąd, ruch samolotów na nagraniu, zasady sieciowe firmware).
5. Automat danych składa poprawny plik z nagranych odpowiedzi, znosi awarie źródeł, a rdzeń ten plik czyta.
6. Symulator się buduje, czyta dane i działa w Node.
7. Wzorce golden w `tests/golden/` i `mock/dane.json` zgadzają się z makietami.

## Wzorce golden

158 obrazków ekranów z makiet. Rdzeń C++ z tymi samymi liczbami daje identyczne obrazy; po testach obie wersje obok siebie są w `build/ekrany.png`. Świadoma aktualizacja po zmianie makiety:

```powershell
.\.venv\Scripts\python.exe tools\golden\generuj.py
```

Zmiany wyglądu względem makiet są zapisane w `tools/podglad/odstepstwa.js` (nawiasy w dużej czcionce, opóźnione i miesięczne rentowności z rotacją, sekundniki), a dla F5 i F8 w `makieta_f5.js` i `odstepstwa_f8.js`. Zachowania w sytuacjach, których makiety nie pokazują, opisuje koniec `docs/01_ekrany.md`.
