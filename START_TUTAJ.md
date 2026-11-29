# Tablica LED z rentownościami: brief dla Claude Code

> Wiadomość startowa. Wklej ten plik do Claude Code albo powiedz: "przeczytaj START_TUTAJ.md i docs/". Pierwszy krok: skopiuj najważniejsze ustalenia do `CLAUDE.md` w repozytorium, żeby każda kolejna sesja je znała.

## Kim jestem i jak ze mną pracować

- Aleksander, Warszawa. Korepetytor matematyki (matninja.pl), student ekonomii, inwestor, piszę o rynkach na X jako @oleusiek. Nie jestem elektronikiem ani programistą embedded: kod piszesz Ty, ja nadzoruję, testuję i montuję.
- Po polsku, krótko i konkretnie. Wykonuj, zamiast pytać o potwierdzenie. Pytaj tylko o to, czego nie da się ustalić samemu (hasło WiFi, konto GitHub, adres).
- W tekstach dla mnie (dokumentacja, komentarze, podsumowania) nie używaj pauz (—) ani podwójnych myślników. Zwykły myślnik.
- Tłumacz po ludzku, gdy coś muszę zrobić rękami.

## Co budujemy

Domową tablicę LED na ścianę w stylu dworcowej tablicy odjazdów, **128x64 diody** (4 panele P5 64x32 w układzie 2x2, 64x32 cm). Wygląd jest **zatwierdzony** na makietach w `design/finalna/` (stan z 29.11.2026). Cztery ekrany i plan doby:

| Ekran | Kiedy | Co pokazuje |
|---|---|---|
| **Dzień** | 07:00-22:00 | zegar, faza sesji GPW, temperatura na dworze; stopy procentowe i rentowności 10Y: zawsze PL i USA + 2 kraje OECD zmieniane co godzinę, kropka "giełda otwarta/zamknięta"; przewijany pasek 13 notowań z ATH i odległością od szczytu; sygnalizacja awarii danych |
| **Mapa świata** | w dzień co :00 i :30 na 2 min, w nocy po 15 min | mapa klimatów na dany miesiąc, dzień/zmierzch/noc ze światłami miast, Słońce w zenicie, ISS ze śladem, zegary 12 miast w ramce na Pacyfiku, bez animacji na start (stan bieżący od pierwszej klatki) |
| **Księżyc i niebo** | 22:00-22:30, potem po 5 min | tarcza Księżyca z prawdziwej mapy (faza, przechylenie, światło Ziemi), wschód/zachód Księżyca, chmury w 3 warstwach, wilgotność, punkt rosy, seeing, przejrzystość, werdykt, noc astronomiczna, okno ciemnego nieba, wschód i zachód Słońca |
| **Układ Słoneczny** | po 5 min w nocy | planety na dzisiejszych pozycjach (elementy Keplera JPL), odległość Voyagera 1 od Ziemi w km na żywo, planety widoczne tej nocy |

Nocny cykl po 22:30: Układ 5 min, mapa 15 min, Księżyc 5 min, mapa 15 min, i tak do 7:00. Szczegóły co do diody: `docs/01_ekrany.md`.

- **Sprzęt** (kupiony): ESP32-S3-DevKitC-1-N8R8 + nakładka Seengreat Adapter (E) Rev 2.2 + 4x Waveshare P5 64x32, zasilacz 5 V 10 A, bezpiecznik 5 A. Piny, zasilanie, ryzyka: `docs/02_sprzet.md`.
- **Dane**: automat w GitHub Actions (Python) publikuje jeden `dane.json` na GitHub Pages, tablica pobiera tylko ten plik. Źródła i format: `docs/03_dane.md`.
- **Podgląd**: symulator w przeglądarce z tego samego kodu C++ co firmware (`docs/04_symulator.md`).

Montaż po przeprowadzce w styczniu 2027. **Sprzęt przyjdzie później niż kod, więc wszystko ma najpierw działać w symulatorze.**

## Makiety są wzorcem piksel w piksel

Makiety nie są obrazkami, tylko działającym kodem rysującym (JS) z tymi samymi czcionkami bitmapowymi, flagami, ikonami i wzorami astronomicznymi, które mają trafić do rdzenia. Kod jest też rozbity na pliki w `design/finalna/zrodla_js/`. Twoja praca przy ekranach to **przeniesienie tej logiki do C++**, a nie projektowanie od nowa.

- `tools/podglad/render_png.py` renderuje każdą makietę do PNG 128x64 z zamrożonym czasem. To są wzorce golden: rdzeń C++ z tymi samymi danymi przykładowymi ma dać identyczny obraz.
- Jeśli coś w makiecie jest niemożliwe albo złe na prawdziwym sprzęcie, nie poprawiaj po cichu: pokaż mi w symulatorze i zaproponuj zmianę.
- Liczby rynkowe i pogoda w makietach są przykładowe. Godziny sesji w makiecie są wpisane na sztywno, docelowo pochodzą z kalendarzy giełd w `dane.json`.

## Efekt końcowy (definicja "gotowe")

1. Repozytorium na moim GitHubie z czytelną strukturą i `CLAUDE.md`.
2. **Symulator** pod stałym adresem (GitHub Pages), działający na telefonie: tablica 128x64 z efektem diod, przewijanie czasu, wybór ekranu i podgląd planu doby, jasność (w tym podgląd "noc 25%"), szacowany pobór prądu.
3. **Automat danych** w GitHub Actions, który sam odświeża `dane.json` i przeżywa awarię jednego źródła (a tablica to pokazuje).
4. **Firmware** na ESP32-S3: WiFi przez portal na telefonie, NTP ze strefą Warszawy, pobieranie i cache, plan doby, jasność dzień/noc, OTA, ostatnie dane po zaniku prądu, prosty panel ustawień (lokalizacja, godziny planu, jasność).
5. **Instrukcja dla mnie** (`docs/INSTRUKCJA.md`): pierwsze wgranie, kable, ustawienia, co robić gdy coś nie działa. Po ludzku, krok po kroku.

## Zasady architektury (nie zmieniać bez rozmowy ze mną)

- **Jeden kod rysujący dla tablicy i symulatora.** Rdzeń (ekrany, czcionki, plan doby, sesje, astronomia, model danych) w przenośnym C++17 bez Arduino. Firmware kopiuje bufor ramki na panele, symulator (Emscripten) rysuje go na canvasie. Żadnego przepisywania ekranów w JS.
- **Czas i dane wchodzą parametrami**: `render(frame, now_utc, data, settings)`. Dzięki temu symulator przewija czas, a testy są powtarzalne.
- **Tablica jest "głupia" wobec rynków**: nie rozmawia z wieloma API, pobiera jeden `dane.json`. Klucze tylko w GitHub Secrets. Sama liczy tylko to, co musi płynąć: zegar, Słońce, Księżyc, planety, linię nocy, ISS (SGP4), licznik Voyagera, fazy sesji z przedziałów UTC.
- **Wszystkie czasy w JSON w UTC.**
- **WiFi tylko na czas pobierania** (DMA paneli potrafi zakłócać WiFi). Wyjątek: konfiguracja i OTA.
- **Limit prądu w oprogramowaniu**: cel 1-3 A, ostrzeżenie w symulatorze powyżej 3,5 A, bezpiecznik 5 A.
- **Bez lutowania po mojej stronie.**

## Plan pracy

Każdy etap kończ działającym, wypchniętym kodem i krótkim podsumowaniem: co działa, co mam sprawdzić, link.

**Etap 0. Rozpoznanie.** Przeczytaj `docs/` i makiety. Uruchom `tools/podglad` i wygeneruj kilka PNG, żeby zobaczyć ekrany. Zweryfikuj na żywo rzeczy "do sprawdzenia" w `03_dane.md` (tickery Stooq, BIS, Open-Meteo, Horizons, CelesTrak, `exchange_calendars`) i harmonogram faz GPW. Wypisz rozbieżności.

**Etap 1. Repo i rdzeń.** Struktura repo, `CLAUDE.md`, bufor 128x64, prymitywy, czcionki F5/F3, flagi, ikony przeniesione z `core.js`, testy natywne, wzorce golden z makiet.

**Etap 2. Symulator na GitHub Pages.** WebAssembly, efekt diod, sterowanie czasem i ekranami, plan doby, jasność, prąd, `mock/dane.json` z wartościami z makiet.

**Etap 3. Ekrany w kolejności: Dzień, Mapa, Księżyc i niebo, Układ Słoneczny.** Każdy zgodny z wzorcami golden. Animacje: pasek, migające miasta, licznik Voyagera.

**Etap 4. Automat danych.** Python w Actions: rynki, stopy i 10Y dla 38 krajów, ATH, kalendarze giełd, pogoda i oceny nieba, TLE ISS, Voyager z Horizons, ostrzeżenia, JSON Schema, testy na prawdziwych danych.

**Etap 5. Firmware.** PlatformIO, biblioteka ESP32-HUB75-MatrixPanel-DMA z mapą pinów Seengreat V2, podwójne buforowanie, portal WiFi, NTP, pobieranie i cache, plan doby, jasność z korekcją gamma, OTA, panel ustawień. Do czasu sprzętu: kompiluje się i ma testy logiki.

**Etap 6. Uruchomienie na sprzęcie (razem ze mną).** Najpierw 1 panel, potem 4, sterownik scalaka (FM6126A, zapas SHIFTREG), kolejność paneli 2x2, wygląd przy jasności nocnej, pomiar temperatury po godzinie.

**Etap 7. Instrukcja** `docs/INSTRUKCJA.md` i poprawki po tygodniu używania.

## Pliki w pakiecie

| Plik | Co zawiera |
|---|---|
| `docs/01_ekrany.md` | Zatwierdzone ekrany i plan doby: układ w pikselach, kolory, reguły (sesje, rotacja krajów, ATH, awarie, mapa, Księżyc, ocena nieba, Układ, Voyager) |
| `docs/02_sprzet.md` | Części, piny, zasilanie, bezpieczeństwo, ryzyka, budżet pamięci i obliczeń |
| `docs/03_dane.md` | Źródła danych, format `dane.json`, harmonogram, walidacja |
| `docs/04_symulator.md` | Symulator, struktura repo, testy golden |
| `docs/05_pomysly.md` | Co zostało z listy pomysłów (tylko ISS i ATH, już w ekranach) |
| `docs/06_decyzje.md` | Co ustalone i dlaczego, czego nie ruszać, otwarte pytania |
| `design/finalna/` | **Zatwierdzone makiety** (`F0`-`F4`), kod rysujący w `zrodla_js/` |
| `design/archiwum/` | Stare wzory, nie implementować |
| `assets/mapy/` | Mapy świata 12 miesięcy + noc (128x64 i podgląd 8x) |
| `assets/ksiezyc/` | Mapa jasności Księżyca 96x96 (`moon96.gray8.bin`) |
| `tools/podglad/` | Render makiet do PNG (wzorce golden) |
| `tools/mapy/`, `tools/ksiezyc/` | Skrypty, którymi powstały mapy |

Podgląd makiet na żywo (moje konto Claude): https://claude.ai/artifact/G1YcwFw7X7jDapVJ1cVd72

## Czego nie chcę

- Zmian sprzętu bez rozmowy (części kupione).
- Wymyślonych liczb. Mock danych wyraźnie oznaczony jako mock.
- Nowych funkcji spoza `01_ekrany.md` bez pytania (propozycje do `05_pomysly.md`).
- Niedziałającego kodu oznaczonego jako "gotowy". Czego nie da się sprawdzić bez sprzętu, napisz wprost.

Zacznij od Etapu 0.
