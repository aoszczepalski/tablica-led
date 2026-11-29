# 03. Dane

## Architektura

```
GitHub Actions (cron, Python)
  ├─ pobiera: rynki, stopy, rentowności 38 krajów, kalendarze giełd, pogodę, TLE ISS, Voyager 1
  ├─ liczy: zmiany 1D i 1M, ATH i odległość od szczytu, fazy sesji w UTC, oceny nieba na noc
  ├─ waliduje (JSON Schema + zakresy), zapisuje ostrzeżenia
  └─ publikuje: dane.json (+ schema, + mock) na GitHub Pages
                          │
ESP32-S3 (co 30 min) ─────┘  1 plik HTTPS, zapis do pamięci, WiFi off
Symulator (przeglądarka) ─┘  ten sam plik
```

- Repo publiczne, klucze API tylko w GitHub Secrets. Żadnych danych prywatnych w `dane.json`.
- Na urządzeniu HTTPS z pakietem certyfikatów (esp_crt_bundle), ETag/If-Modified-Since.
- Tablica sama liczy tylko to, co musi się zmieniać płynnie: zegar (NTP), pozycje Słońca, Księżyca i planet, linię nocy, ISS z TLE (SGP4), odliczanie odległości Voyagera, fazy sesji z przedziałów UTC.

## Harmonogram automatu

- Co 30 min przez całą dobę (cron w UTC, filtr w skrypcie). Crony GitHub potrafią się spóźniać, tablica musi to znosić.
- Raz rano (ok. 6:30 Warszawa): pełne przeliczenie historii, ATH, zmian 1M, kalendarzy na 3 dni.
- Raz dziennie: TLE ISS, Voyager 1 z Horizons.
- Co godzinę (albo przy każdym przebiegu): prognoza pogody i oceny nieba na najbliższą noc.

## Instrumenty i źródła

**Wszystkie tickery, adresy i serie do zweryfikowania na żywo w Etapie 0.** Gdzie główne źródło nie działa, użyć zapasowego i opisać to w README.

### Rentowności 10Y (38 krajów OECD)

| Grupa | Główne | Zapasowe |
|---|---|---|
| PL, US, DE, GB, JP, FR, IT, ES i inne płynne | Stooq `10XXY.B` (np. `10PLY.B`, `10USY.B`, `10DEY.B`, `10UKY.B`, `10JPY.B`), dzienne | US: FRED `DGS10`; pozostałe: FRED OECD `IRLTLT01{KOD}M156N` (miesięczne) |
| Kraje bez tickera dziennego | FRED OECD `IRLTLT01{KOD}M156N` (miesięczne, oznaczyć datę) | banki centralne/ministerstwa finansów |
| Estonia | brak benchmarku 10Y | pokazać `B/D` (patrz ekrany) |

Zmiana 1M: wartość dziś minus wartość z ostatniej sesji sprzed co najmniej 30 dni kalendarzowych. Historia w repo (`data/historia/*.csv`, dopisywana przez automat).

### Stopy banków centralnych

- Główne: **BIS Central bank policy rates** (`WS_CBPOL`, dzienne, API SDMX `stats.bis.org`). Obejmuje praktycznie wszystkie kraje OECD, strefa euro dostaje stopę EBC (stopa depozytowa).
- Zapasowe: NBP XML, FRED (`DFEDTARU` górna granica Fed), ECB Data Portal (`FM.D.U2.EUR.4F.KR.DFR.LEV`), BoE IADB (`IUDBEDR`).
- Plik `stopy_override.json` w repo do ręcznej korekty. Seria OECD/FRED dla Polski `IRSTCB01PLM156N` jest martwa, nie używać.
- Strzałka przy stopie: zmiana w ostatnim miesiącu (ten sam horyzont co 10Y).

### Kalendarz giełd (kropki otwarte/zamknięte + faza GPW)

- Python `exchange_calendars` dla głównej giełdy każdego kraju (np. XWAR, XNYS, XTSE, XMEX, XSGO, XBOG, XLON, XDUB, XLIS, XICE, XETR, XPAR, XMIL, XMAD, XAMS, XBRU, XLUX, XWBO, XSWX, XSTO, XOSL, XCSE, XPRA, XBUD, XHEL, XTAL, XRIS, XLIT, XATH, XTAE, XIST, XTKS, XKRX, XASX, XNZE). Brakujące (np. Bratysława, Lublana, Kostaryka) z ręcznego pliku godzin.
- Do `dane.json`: dla każdego kraju przedziały sesji w UTC na 48 h (z przerwami, np. Tokio), fazy GPW (pre-open, ciągłe, przed zamknięciem, dogrywka) w UTC.
- Makieta ma godziny wpisane na sztywno i zakłada dzień roboczy, tylko do podglądu.

### Pasek notowań + ATH

| Nazwa | Główne (do weryfikacji) | Zapasowe |
|---|---|---|
| SPX | Stooq `^spx` | FRED `SP500` |
| NASDAQ | Stooq `^ndx` (Nasdaq 100, domyślnie) | |
| BTC | Stooq `btcusd` | CoinGecko, FRED `CBBTCUSD` |
| WIG | Stooq `wig` | |
| DAX | Stooq `^dax` | |
| STOXX600 | do znalezienia | |
| NIKKEI | Stooq `^nkx` | |
| EURUSD, EURPLN, USDPLN | Stooq | EBC, NBP tabela A |
| ZLOTO, SREBRO | Stooq `xauusd`, `xagusd` | NBP (złoto) |
| ROPA (Brent) | Stooq `cb.f` | FRED `DCOILBRENTEU` |

- **ATH**: najwyższe zamknięcie w całej dostępnej historii (raz pobrać pełną historię, potem aktualizować). W `dane.json`: `ath`, `ath_data`, `od_szczytu_proc` (np. -4,2). Gdy bieżąca wartość przebije ATH w ciągu dnia, tablica pokazuje gwiazdkę od razu.
- Waluty bez ATH.

### Pogoda i niebo (Warszawa, potem adres nowego mieszkania)

- **Open-Meteo** (bez klucza) godzinowo: `temperature_2m`, `dew_point_2m`, `relative_humidity_2m`, `cloud_cover_low/mid/high`, `precipitation`, `wind_speed_10m`, `wind_gusts_10m`, `wind_speed_250hPa`, `weather_code` (ikona), `visibility`.
- **Open-Meteo Air Quality**: `aerosol_optical_depth` (przejrzystość).
- Automat liczy dla każdej godziny od 18:00 do 07:00: zachmurzenie efektywne, przejrzystość, seeing, mgłę, punkty i werdykt wg tabeli w `01_ekrany.md` i zapisuje je razem z surowymi wartościami. Tablica interpoluje do bieżącej minuty i sama liczy okno `CIEMNE NIEBO` (bo zależy od Księżyca, który liczy lokalnie).
- Temperatura na ekranie dziennym: bieżąca godzina z tej samej prognozy (albo `current` z Open-Meteo).

### ISS

- TLE z CelesTrak (`https://celestrak.org/NORAD/elements/gp.php?CATNR=25544&FORMAT=TLE`), raz na dobę. Rdzeń propaguje SGP4 (biblioteka C++ bez zależności, ta sama w symulatorze). TLE starsze niż 3 dni = ISS ukryta albo szara.

### Voyager 1

- JPL Horizons API (`ssd.jpl.nasa.gov/api/horizons.api`, `COMMAND='-31'`, obserwator geocentryczny, zasięg `delta` i prędkość radialna `deldot`), raz na dobę. W `dane.json`: czas UTC, odległość km, prędkość radialna km/s. Tablica: `odległość + deldot · (teraz - czas)`.
- Gdy brak danych: model z makiety (`uklad.js`).

## Format `dane.json` (szkic, Claude Code ustala finalny + JSON Schema)

```json
{
  "wersja": 2,
  "mock": false,
  "wygenerowano_utc": "2026-12-01T06:31:12Z",
  "stopy": [{"kod": "PL", "wartosc": 4.00, "zmiana_1m": 0.00, "data": "2026-11-05", "zrodlo": "bis"}],
  "rentownosci_10y": [{"kod": "PL", "wartosc": 5.21, "zmiana_1m": -0.18, "data": "2026-11-30", "zrodlo": "stooq"},
                      {"kod": "EE", "wartosc": null}],
  "pasek": [{"nazwa": "SPX", "wartosc": 6812.4, "zmiana_proc_1d": 0.31, "ath": 6812.4, "ath_data": "2026-11-30", "od_szczytu_proc": 0.0, "czas_utc": "2026-11-30T21:00:00Z"}],
  "gieldy": [{"kod": "JP", "sesje_utc": [["2026-12-01T00:00:00Z", "2026-12-01T02:30:00Z"], ["2026-12-01T03:30:00Z", "2026-12-01T06:30:00Z"]]}],
  "gpw_fazy_utc": [{"od": "2026-12-01T07:30:00Z", "do": "2026-12-01T08:00:00Z", "faza": "PRZED OTW."}],
  "pogoda": {"teraz": {"temp": -3.2, "ikona": "part"},
             "noc": [{"czas_utc": "2026-12-01T17:00:00Z", "T": -1.0, "Td": -6.0, "rh": 70, "chm_n": 0, "chm_s": 10, "chm_w": 40,
                      "eff": 0.18, "przejrz": 4, "seeing": 3, "mgla": false, "pkt": 7.1}]},
  "iss_tle": ["1 25544U ...", "2 25544 ..."],
  "voyager1": {"czas_utc": "2026-12-01T00:00:00Z", "km": 25961234567, "kms": 21.4},
  "ostrzezenia": [{"poziom": "awaria", "tekst": "BRAK: 10Y PL (STOOQ), POKAZUJE 27.11", "kod": "10Y_PL"}]
}
```

Zasady:
- Liczby jako liczby. Formatowanie (miejsca po przecinku, separator tysięcy) robi rdzeń.
- Każda wartość ma datę i źródło. Tablica pokazuje stan danych: kropka w rogu + komunikat w pasku (patrz `01_ekrany.md`).
- Rozmiar: mały (cel poniżej 16 KB przy 38 krajach), parsowanie strumieniowe ArduinoJson w PSRAM.
- `mock/dane.json` z przykładowymi danymi do symulatora (wartości z makiet), `"mock": true`, symulator wyraźnie to pokazuje.

## Walidacja

- Odrzucać wartości spoza zakresów (rentowność < -2% albo > 40% dla TR, skok dzienny indeksu > 15%, temperatura poza -40..45) i dopisywać ostrzeżenie zamiast publikować bzdury.
- Źródło padło: zapasowe, a gdy i to padło, ostatnia dobra wartość z datą i ostrzeżeniem `awaria`.
- Test w CI: walidacja JSON Schema przed publikacją.
