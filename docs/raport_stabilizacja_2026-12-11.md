# Raport stabilizacji (11.12.2026), tylko lista, bez poprawek

Przegląd całości po kolejce z 11.12.2026. Poprawki dopiero po akceptacji. Kolejność od najważniejszych.

| Nr | Problem | Gdzie | Propozycja |
|---|---|---|---|
| 1 | `docs/00_stan.md` jest z 5.12.2026: ostatnie wydanie PR #1, a main ma PR #3 (7.12); brak kolejki z 11.12 | docs/00_stan.md | uzupełnić po zatwierdzeniu N1 i wydaniu |
| 2 | Dwa paski przewijane: `StripMotion` (Notowania, WIG20, MAG 7) i własna implementacja `drawStripText` | core/screens/text_screen.cpp | przenieść napis użytkownika na `StripMotion` (kroki co diodę, wspólny test 60 s) |
| 3 | Księżyc i niebo (759 ms) i Układ Słoneczny (686 ms) nadal liczą się w pierwszej klatce | core/screens/sky_screen.cpp, solar_screen.cpp | etapy albo zadanie w tle; wymaga pomiaru na tablicy |
| 4 | Ekrany z paskiem nie przygotowują nic (brak luzu w klatce) | main.cpp, `prewarmCaches` | zadanie w tle z drugim buforem, jeśli pomiar pokaże, że po Notowaniach mapa wciąż się wiesza |
| 5 | Pliki duże: `pilot_serwer.cpp` 1323 wierszy, `xmas_screen.cpp` 1203, `main.cpp` 1051 (pętla klatki ma kilkaset wierszy) | firmware/src/tablica | wydzielić: obsługę klatki (`klatka.cpp`), trasy pilota; bez zmiany zachowania |
| 6 | Statystyki ekranów i diagnostyka dopisywane po jednym polu w trzech miejscach (main, pilot.h, pilot.cpp) i w JS po indeksach tablicy | `ScreenTiming` i `klatkiEkranow` | obiekty zamiast tablic liczb; limit odpowiedzi stanu (20 KB) ma zapas tylko 2 KB w teście największego stanu |
| 7 | Testy ścieżek krytycznych: pobieranie, OTA, plan dnia mają testy, ale mDNS i zerwania WiFi tylko na modelu nadzoru; pamięć realna tylko z tablicy | tests/ | test sprzętowy "Test po wgraniu" rozszerzyć o zerwanie WiFi 2 s (krok ręczny) |
| 8 | Martwy kod do sprawdzenia: stare pola `closedNet`/`closedCount` usunięte w tej kolejce; reszty nie szukałem narzędziem (brak analizy użyć) | cały rdzeń | jedno przejście `-Wunused` i `cppcheck` w CI |
| 9 | Nazwy i styl: mieszanka polskich i angielskich nazw w C++ (`prewarm*`, `pasek`), komentarze po polsku | cały kod | zasada w CLAUDE.md: identyfikatory po angielsku, komentarze po polsku (obecny stan jest w większości taki) |
| 10 | `docs/INSTRUKCJA.md` opisuje Diagnostykę ręcznie; nowe wiersze (stos per ekran, mDNS) dopisane jednym zdaniem | docs/INSTRUKCJA.md | wygenerować listę wierszy Diagnostyki z kodu strony |

Czego nie sprawdziłem: faktycznego zużycia pamięci i czasu na tablicy, iOS Safari na żywo, logów Actions.