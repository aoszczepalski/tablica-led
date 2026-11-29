# Tablica LED z rentownościami

Domowa tablica 128x64 diody (4 panele P5 64x32) na ESP32-S3: stopy procentowe i rentowności 10Y, notowania, mapa świata, Księżyc i niebo, Układ Słoneczny. Ten sam rdzeń C++ rysuje na tablicy i w symulatorze w przeglądarce.

**Stan:** Etap 1 z 7 (repozytorium i rdzeń). Symulator, ekrany, automat danych i firmware jeszcze nie istnieją.

## Struktura

| Katalog | Co zawiera |
|---|---|
| `core/` | rdzeń C++17 bez Arduino: bufor 128x64, prymitywy, napisy, formatowanie, flagi, ikony |
| `core/fonts/`, `core/assets/` | pliki generowane z makiet (nie edytować) |
| `tests/` | testy natywne i wzorce golden ekranów (`tests/golden/`) |
| `tools/` | testy, generatory, podgląd makiet, skrypty map |
| `design/` | zatwierdzone makiety (`finalna/`) i archiwum |
| `assets/` | mapy świata i mapa Księżyca |
| `docs/` | opis ekranów, sprzętu, danych, symulatora i decyzji |

Dojdą: `sim/` (Etap 2), `mock/` (Etap 2), `pipeline/` (Etap 4), `firmware/` (Etap 5).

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

1. Czcionki, flagi i ikony w C++ są aktualne względem `core.js`.
2. Rdzeń C++ rysuje i formatuje identycznie jak kod makiet (te same operacje, porównanie dioda po diodzie).
3. Testy jednostkowe (brzegi ekranu, błędne dane).
4. Wzorce golden w `tests/golden/` zgadzają się z makietami.

## Wzorce golden

62 obrazki ekranów z makiet. Rdzeń jeszcze nie rysuje ekranów, porównanie z nimi dojdzie w Etapie 3. Świadoma aktualizacja po zmianie makiety:

```powershell
.\.venv\Scripts\python.exe tools\golden\generuj.py
```

Różnice względem makiet są zapisane w jednym miejscu: `tools/podglad/odstepstwa.js` (teraz tylko nawiasy w dużej czcionce).
