# Tablica LED z rentownościami

Domowa tablica LED 128x64 (4 panele P5 64x32, układ 2x2) na ESP32-S3. Brief: `START_TUTAJ.md`, szczegóły: `docs/`.

## Jak pracować z właścicielem

- Aleksander, Warszawa. Nie jest elektronikiem ani programistą embedded: kod piszesz Ty, on nadzoruje, testuje i montuje.
- Po polsku, krótko i konkretnie. Wykonuj, zamiast pytać o potwierdzenie. Pytaj tylko o to, czego nie da się ustalić samemu (hasło WiFi, konto GitHub, adres).
- W tekstach dla niego (dokumentacja, komentarze, podsumowania) nie używaj pauz ani podwójnych myślników. Zwykły myślnik.
- Gdy musi zrobić coś rękami, tłumacz po ludzku.

## Stan prac

- Etap 0 (rozpoznanie) zrobiony 29.11.2026: `docs/07_rozpoznanie.md`. **Przeczytaj przed pracą nad danymi, mapą i testami.** Tam, gdzie `03_dane.md` mówi inaczej, aktualne jest rozpoznanie.
- Etap 1 (repo, rdzeń, czcionki, testy, wzorce golden) zrobiony i wypchnięty 29.11.2026. Testy w GitHub Actions przechodzą (g++ z kontrolą pamięci na Linuksie, wzorce golden zgodne).
- Repo: https://github.com/aoszczepalski/tablica-led (publiczne), gałąź `main`. Commity z adresem noreply GitHuba ustawionym w tym repo.
- **Na koniec projektu:** usunąć dane osobowe z publikowanych plików i z historii git (właściciel odłożył to 29.11.2026, nie wracać wcześniej). Przy tym rozstrzygnąć publikowanie notowań objętych prawami dostawców (warunki FRED, `docs/03_dane.md`). Zdecydować też, czy nagrania samolotów F8 zostają w publicznym repo (dane adsb.fi są do użytku osobistego).
- Etap 2 (symulator, plan doby, model panelu i prądu, `mock/dane.json`) zrobiony 29.11.2026. Adres: https://aoszczepalski.github.io/tablica-led/ (publikacja: `.github/workflows/symulator.yml`). Opublikowany i sprawdzony 29.11.2026 (wersja z Emscriptena).
- Etap 3 (ekrany Dzień, Mapa, Księżyc i niebo, Układ) zrobiony 29.11.2026: czytanie `dane.json` w rdzeniu, 62 wzorce golden identyczne co do diody. Zachowania spoza makiet: koniec `docs/01_ekrany.md`. Format danych: `docs/03_dane.md`. Opublikowany i sprawdzony 29.11.2026 (commit 7062a23: przebiegi `testy` i `symulator` zielone, cztery ekrany na stronie).
- Etap 4 (automat danych) zrobiony 29.11.2026: `pipeline/`, `.github/workflows/strona.yml` (zastąpił `symulator.yml`), pamięć na gałęzi `dane`. Opis źródeł: `docs/03_dane.md`. Przyjęte rekomendacje D2, D3, D5, D6. Z GitHub Actions nie odpowiadają strona FRED i CelesTrak (`docs/03_dane.md`); FRED idzie przez API z sekretem `FRED_API_KEY` (działa od 29.11.2026).
- Dane dzienne i oznaczenia (decyzja właściciela, 29.11.2026): rentowność starsza niż 2 dni robocze żółta z datą (`kFreshYieldMaxBusinessDays`), EE LV LT LU CR z `MIES.`, świeże kraje 3 razy częściej w rotacji (`kFreshRotationWeight`). Nowe źródła w bankach centralnych: `docs/03_dane.md`. Czekają na właściciela: klucz `ECOS_API_KEY` (Korea), zgoda Banku Izraela i ÁKK, decyzja o EODHD (`docs/08_dzienne_10y.md`).
- Prywatne repo z danymi (zatwierdzone 29.11.2026, `docs/10_prywatne_repo.md`): etapy 1 i 2 w kodzie; w etapie 0 repo, klucz wdrożeniowy i sekret dodane 30.11.2026 (parę kluczy wygenerował Claude na wyraźną prośbę, pliki usunięte). Etapy 1 i 2 działają na prawdziwym repo (30.11.2026), token odczytu wygasa 29.11.2027. **Etap 3 dopiero po osobnym potwierdzeniu właściciela; etap 4 (historia git) jeszcze nie.** Kluczy ani tokenów Claude nie tworzy bez wyraźnej prośby i nie ogląda ich tajnej części.
- Ekran F5 "niebo jak geochron" zaprogramowany 1.12.2026 (`core/screens/xmas_screen`, `core/sky_view`, hobby): od 1.12 do 6.01 zamiast mapy w dziennych okienkach. Specyfikacja `docs/F5_niebo_geochron.md`, decyzje, różnice i pomiary: sekcja F5 w `docs/01_ekrany.md`. Wzorzec liczy `tools/podglad/makieta_f5.js`. Niebo co 10 s po kawałku (bufory w PSRAM): czas klatki sprawdzić na sprzęcie. "F5" to też nazwa dużej czcionki.
- Ekran F8 Warszawa z samolotami (hobby, poza planem): specyfikacja `docs/F8_warszawa.md`, etapy F8.1-F8.5 zrobione 1.12.2026, na sprzęcie nieuruchomione (opis, różnice i lista niesprawdzonych: sekcja F8 w `docs/01_ekrany.md`): miasto i rysowanie w `core/screens/f8_screen`, model ruchu w `core/f8_traffic`, czytanie danych i odtwarzanie nagrań w `core/f8_data` (`tests/f8/oczekiwane.json` liczy `node tools/f8/oczekiwane.js`), dane mapy generuje `node tools/zasoby/f8.js` (plik `core/assets/f8_gen.*`, nie edytować). Trasy w repo tylko zmyślone (`tests/f8/trasy_mock.json`); prawdziwych nie dodawać, makieta z nimi jest prywatna. Firmware: `firmware/logika/f8_siec` i `firmware/src/tablica/samoloty.cpp`, wspólne WiFi i jedna sesja TLS w `lacze.cpp`. Nowe nagrania: `tools/f8/nagraj.py`. Propozycje czekają w `docs/05_pomysly.md`.
- Pilot z telefonu zaprogramowany 2.12.2026 (zatwierdzony warunkowo, wyjątek od "WiFi tylko na czas pobierania", `docs/06_decyzje.md`): ręczne sterowanie w `core/remote` (testy, symulator), serwer i parowanie PIN-em w `firmware/src/tablica/pilot_serwer.cpp` i `firmware/logika/pilot`, strona w `firmware/pilot/` (po zmianie `python tools/zasoby/pilot.py`). Na sprzęcie nieuruchomione; test w Etapie 6: `docs/INSTRUKCJA.md` ("Pilot z telefonu").
- Odporność i wytrzymałość (2.12.2026): przegląd awarii (WiFi, dane, OTA, zapis ustawień) w `docs/11_odpornosc.md`; test 14 dób w `tests/test_wytrzymalosc.cpp`; sekcja Diagnostyka na stronie pilota; płynny ruch samolotów F8 (1,5 s) w `core/f8_traffic.cpp`. Na sprzęcie nieuruchomione.
- Jasność według Słońca (decyzja właściciela 3.12.2026, domyślnie włączona; `core/light.cpp`, `tests/test_slonce.cpp`, opis w `docs/01_ekrany.md`) i opracowanie obudowy `docs/12_obudowa_czujnik_zasilanie.md`: czujnik BH1750 odłożony (bez lutowania, kod zostaje, domyślnie wyłączony); zasilanie płytki z DC nakładki NIE (stabilizator płytki SGM2212, ale F1 0,5 A i bufory bez zapasu), polecana mała ładowarka USB w ramie na wspólnym przedłużaczu (`docs/INSTRUKCJA.md`, rozdział 12). Na sprzęcie nieuruchomione, nic nie kupione.
- Ekran F7 Mandelbrot zaprogramowany 1.12.2026 (`core/screens/mandelbrot_screen`, hobby, poza planem): przełącznik `Schedule::onlyMandelbrot` i paleta w portalu; wzorzec w float `tools/podglad/makieta_f7.js`, drugi rdzeń `firmware/src/tablica/rdzenie.cpp`. Opis i liczby: sekcja F7 w `docs/01_ekrany.md`. Czas klatki (cel 8/s), prąd i pulsowanie jasności sprawdzić na sprzęcie.
- Makiety z 29.11 (dostarczone 30.11) wdrożone: sekundnik z paskiem minuty na F1 (tylko NOTOWANIA), ikony pogody na F3 (pola `opad`, `kod` w prognozie), wzorce golden identyczne z rdzeniem (teraz 78, 33 dla F5 i 15 dla F7).
- Etap 5 (firmware) napisany 30.11.2026: `firmware/` (PlatformIO, wersje przypięte), program tablicy i test paneli kompilują się w workflow `firmware`; z `main` trafiają na gałąź `wydanie`, a `strona` publikuje je pod `/instalator/`. Logika w `firmware/logika` testowana na komputerze. **Na sprzęcie nieuruchomiony.** Instrukcja: `docs/INSTRUKCJA.md`.
- Sprzęt: ESP32 i panele 1-2.12.2026. Test sprzętu po dostawie adaptera; właściciel sprawdzi napis N8R8, rodzaj gniazda USB i Rev 2.2 na nakładce i przyśle zdjęcia. Test 4 paneli 2.12.2026 przeszedł (układ 1, RGB, FM6126A 16 MHz, pomiar 5,15 W czarny i 11,4 W szary, docs/02_sprzet.md). Następny: wgranie programu tablicy i Etap 6 (czas klatek, pamięć, poprawki).
- Ogranicznik prądu (decyzja właściciela 29.11.2026): `limitedBrightness` w `core/power_estimate`, limit `Settings::powerLimitAmps` = 3,5 A. Firmware (Etap 5) musi go wołać dla każdej klatki; w Etapie 6 sprawdzić miernikiem i czy drobne zmiany jasności na mapie nie są widoczne.
- Mapa bez animacji startowej (decyzja właściciela, 29.11.2026: "żadnych widocznych przejść na żywo"). Stan bieżący od pierwszej klatki. Nie przywracać.
- Czeka na decyzję właściciela: zmiana ekranu zwykła czy z wygaszeniem.
- Każdy etap kończy działający, wypchnięty kod i krótkie podsumowanie: co działa, co sprawdzić, link.
- Montaż w styczniu 2027; wygląd najpierw w symulatorze, potem na panelach.
- Otwarte decyzje właściciela: tabela D1-D7 w `docs/07_rozpoznanie.md` oraz sekcja na końcu `docs/06_decyzje.md`.

## Praca z kodem

- Nazwy: identyfikatory w kodzie po angielsku, komentarze po polsku. Stare polskie nazwy (np. w stronie pilota) poprawiaj tylko przy okazji zmian w danym miejscu, bez osobnej masowej zmiany.
- Wszystkie testy: `.\.venv\Scripts\python.exe tools\testy.py` (kompilator z pakietu `ziglang`, w CI g++).
- `core/fonts/*_gen.*` i `core/assets/symbols_gen.*` generuje `node tools/zasoby/generuj.js`, mapy i Księżyc (`maps_gen.*`, `moon_gen.*`) `tools/zasoby/mapy.py`. Nie edytować ręcznie.
- Ekrany: `core/screens/` (wejście `renderScreen` w `core/render.h`). Dane: `core/data_model` i `core/json_reader`. Liczby z makiet dla mocka i testów: `tools/mock/dane_makiet.js`.
- Porównanie ekranów z makietami: `tests/test_ekrany.cpp`, próg 0 diod, obrazki w `build/ekrany.png`.
- `tools/buduj_symulator.py` rozciąga mock na więcej dni (tylko dla strony).
- Zmiany względem makiet tylko przez `tools/podglad/odstepstwa.js` i za wiedzą właściciela. Plików w `design/` nie ruszać.
- Wzorce golden: `tools/golden/generuj.py`, lista momentów w tym pliku, dane wejściowe w `tests/golden/przypadki.json`.
- Nowe testy rdzenia: `tests/test_*.cpp`, makra `TEST` i `CHECK` z `tests/testing.h`. Rdzeń bez wyjątków i RTTI.
- Automat: `python -m pipeline`; testy `pipeline/testy` na nagraniach prawdziwych odpowiedzi (`--nagraj`, `--odtworz`). Wersje bibliotek: `pipeline/requirements.txt`. Nazwa klienta bez danych właściciela, odmów źródeł (4xx, strony antybotowe) nie obchodzić.
- Firmware: logika bez Arduino w `firmware/logika` (testy `tests/test_firmware.cpp`), sprzęt w `firmware/src`. Kompilacja tylko w GitHub Actions (gałąź `firmware` do prób, `main` publikuje). Token i hasło nigdy w dzienniku ani w .bin.
- Symulator: `tools/buduj_symulator.py` (lokalnie zig, w CI Emscripten), podgląd z `build/pages`. Układ wyników `sim/api.cpp` i `sim/web/rdzen.js` musi się zgadzać. W JS nie rysujemy ekranów ani nie liczymy planu.
- Model panelu (`core/panel_model`) i prąd (`core/power_estimate`) to przybliżenie: potwierdzić na sprzęcie w Etapie 6.
- `mock/dane.json` generuje `node tools/mock/generuj.js` z wartości makiet.

## Wzorzec wyglądu

- Makiety `design/finalna/` (kod w `zrodla_js/`) to wzorzec piksel w piksel. Przenosimy logikę do C++, nie projektujemy od nowa. `design/archiwum/` ignorować.
- Gdy coś w makiecie jest niemożliwe albo błędne, nie poprawiaj po cichu: pokaż w symulatorze i zaproponuj zmianę.
- Makieta mapy źle rysuje noc wokół równonocy (kodowanie kolumn), rdzeń liczy każdą diodę osobno.
- Napisy bez polskich znaków. Czcionki F5 i F3, flagi i ikony w `core.js`.

## Zasady architektury (nie zmieniać bez rozmowy)

- Jeden kod rysujący dla tablicy i symulatora: rdzeń w przenośnym C++17 bez Arduino. Firmware kopiuje bufor na panele, symulator (Emscripten) rysuje na canvasie. Żadnych ekranów przepisywanych w JS.
- Czas i dane wchodzą parametrami: `render(frame, now_utc, data, settings)`.
- Tablica pobiera tylko jeden `dane.json` (liczy go GitHub Actions w Pythonie). Czyta go z PRYWATNEGO repo przez Contents API (`firmware/src/tablica/siec.cpp`); publiczne GitHub Pages służą symulatorowi i jako kopia. Nieudana kopia do prywatnego repo daje ostrzeżenie w `ostrzezenia` i czerwony przebieg (`docs/10_prywatne_repo.md`). Klucze tylko w GitHub Secrets. Sama liczy: zegar, Słońce, Księżyc, planety, linię nocy, ISS (SGP4), Voyagera, fazy sesji z przedziałów UTC.
- Wszystkie czasy w JSON w UTC.
- WiFi tylko na czas pobierania (wyjątki: konfiguracja i OTA, pokaz F8, pilot z telefonu: stałe WiFi, zatwierdzone warunkowo, `docs/06_decyzje.md`).
- Limit prądu w oprogramowaniu: cel 1-3 A, ostrzeżenie w symulatorze powyżej 3,5 A, bezpiecznik 5 A. Bez pełnoekranowej bieli na pełnej jasności.
- Bez lutowania.

## Dane: pułapki

- Stooq blokuje automaty (zabezpieczenie antybotowe, `robots.txt` zabrania wszystkim poza Google i Bing; sprawdzone ponownie 29.11.2026). Nie obchodzić. Powrót tylko za pisemną zgodą Stooq z kluczem, który zadziała z GitHuba.
- Srebro i złoto to kontrakty (Yahoo `SI=F`, `GC=F`): zmiana liczona od ostatniego rozliczenia, po święcie w USA obejmuje dwa dni kalendarzowe i różni się od spotu (29.11: srebro 7,8%, spot wg CNBC 5,1%, fundusz SLV 6,2%).
- Harmonogram GitHuba (`schedule`) nie uruchomił się 29.11.2026 ani razu i został usunięty. Automat budzi cron-job.org przez `workflow_dispatch` (`docs/09_odswiezanie.md`); token i konto zakłada właściciel. Sprawdzić przed Etapem 5, czy dane odświeżają się same.
- `exchange_calendars`: `pandas<3`, Ateny to `ASEX`, `XTAE` od 2026-01-05.
- Open-Meteo: `wind_speed_unit=ms`.

## Czego nie robić

- Nie zmieniać sprzętu (kupiony). Piny i ryzyka: `docs/02_sprzet.md`.
- Nie wymyślać liczb. Mock danych wyraźnie oznaczony jako mock.
- Nie dodawać funkcji spoza `docs/01_ekrany.md` bez pytania (propozycje do `docs/05_pomysly.md`).
- Nie oznaczać niedziałającego kodu jako gotowego. Co wymaga sprzętu do sprawdzenia, napisać wprost.
