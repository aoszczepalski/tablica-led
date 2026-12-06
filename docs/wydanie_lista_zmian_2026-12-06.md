# Lista zmian do wydania, stan 6.12.2026: sekcje z gałęzi rysowania

Ten plik ma w gałęzi `firmware` inne sekcje (Pilot 2.0 i poprawki). Przy scalaniu zachować tamte i dopisać poniższą.

## Rysowanie (C11)

**Co to jest.** Rysowanie palcem z telefonu na tablicy: sekcja "Rysowanie" na stronie pilota i kafel RYSOWANIE (grupa Inne). Płótno 128 x 64, 14 kolorów i własny, grubość 1-3, gumka, cofnij i ponów (50 kroków), wyczyść (dwa dotknięcia), pełny ekran z obrotem. Do 16 zapisanych rysunków (nazwa do 16 znaków) plus "Szkic", który zapisuje się sam po 10 minutach bez rysowania. Na czas (15 min, 1 h, 3 h) tablica pokazuje bieżące płótno, na stałe tylko zapisany rysunek (wraca po restarcie). Rysuje jeden telefon naraz, drugi widzi "Rysuje inny telefon". Rysunek jest poza pokazem wszystkich ekranów i poza planem doby. Ogranicznik prądu działa bez wyjątku, telefon pokazuje tylko ostrzeżenie z miernikiem.

**Wymaga wgrania** (firmware: `rysowanie.cpp`, `pilot_serwer.cpp`, `main.cpp`, `pamiec.cpp`; rdzeń: ekran `kDrawing`, wiersz `inne.rysowanie` zaprogramowany; strona pilota jest we flashu). Nowe pliki w pamięci plików: `/r/NN.rys` (do 24 624 B każdy, razem najwyżej ok. 400 KB). Klucz NVS `rysnr`.

**Co sprawdzić w Diagnostyce** (po wgraniu, przed pierwszym rysowaniem i po)
1. Pamięć wewnętrzna: "najmniejsza wolna" i "największy blok" zapisać przed. Wykonać 100 pociągnięć palcem (paczka co ok. 80 ms), zapisać po: różnica ma być 0 KB. Linie "pamięć pilota": netto po serii zapytań (`settledNet`) bez trendu w dół.
2. Stan pilota: `/api/stan` ma pola `rysS`, `rysN`, `rysP`, `rysK`; rozmiar stanu najwyżej 15,6 KB z 20 KB (zapas ponad 4 KB).
3. Czas klatki ekranu RYSOWANIE w Diagnostyce (`Rysowanie: ... ms`): ekran bez animacji, powinien być jak inne ekrany statyczne. Zapis rysunku (24 KB we flashu) może raz pominąć klatkę.
4. Brak restartów nadzorcy i brak wpisów o awarii po godzinie rysowania.

**Co sprawdzić na iPhonie (Safari, strona dodana do ekranu początkowego i w karcie)**
1. Dotyk: rysowanie nie przewija i nie powiększa strony, gest "wstecz" od krawędzi nie przeszkadza w pełnym ekranie.
2. Pełny ekran w pionie z obrotem płótna: kreska idzie tam, gdzie palec; obrót wyłączony przyciskiem "Obróć" też działa. Pasek adresu nie zasłania narzędzi (100dvh).
3. Paleta w pełnym ekranie przewija się palcem w bok; własny kolor (wybierak systemowy) działa.
4. Cofnij i Ponów po kilku pociągnięciach, "Wyczyść" wymaga dwóch dotknięć.
5. Zapis rysunku, zamknięcie karty, otwarcie z listy, usunięcie (dwa dotknięcia); restart tablicy: rysunek "na stałe" wraca.
6. Dwa telefony: drugi ma widzieć "Rysuje inny telefon" i nie psuć rysunku; po 10 minutach bez rysowania drugi może zacząć, a pierwszy rysunek jest w Szkicu.
7. Bardzo jasny rysunek (biała plama): ostrzeżenie z miernikiem, tablica przyciemnia całość, prąd nie przekracza limitu 3,5 A.

**Test pamięci 500 poleceń** (`tests/test_wytrzymalosc.cpp`, test `rysowanie_500_polecen_i_cykle_sesji_netto_zero_pamiec_wewnetrzna_bez_zmian`, uruchamia go `tools/testy.py`): 500 poleceń `/api/rysuj`, zapis i wczytanie rysunku, 50 cykli sesji. Wynik 6.12.2026: netto 0 B, 0 alokacji w pętli, pamięć wewnętrzna +0 B, sesja 294 912 B w PSRAM (płótno 24 576 + cofanie 262 144 + bufor roboczy 8 192), rysunek na stałe 24 576 B. To wynik na komputerze (licznik `operator new`, bloki od 2048 B jako PSRAM), na tablicy sprawdza go punkt 1 powyżej.

**Zmiany wspólne**: `/api/stan` ma cztery nowe pola (39 B). Strona pilota ma nowy skrypt `/rysuj.js` (osobna trasa, bo polityka treści pozwala tylko na skrypty z własnego adresu). Nowe zapytania: `/api/rysuj`, `/api/rysuj/sesja`, `/api/plotno`, `/api/rysunki` i `/api/rysunki/zapisz`, `otworz`, `usun`, `stale`. Test 14 dób i wzorce golden bez zmian. Symulator `/pilot/` też rysuje (bez trwałości).

**Niesprawdzone**: wszystko na sprzęcie; kompilacja `rysowanie.cpp`, `pilot_serwer.cpp`, `main.cpp`, `pamiec.cpp` dopiero w CI; dotyk na iPhonie; czas `GET /api/plotno` przez WiFi; trwałość flasha przy częstym zapisie Szkicu (zapis tylko po 10 minutach bezczynności i po "Zakończ rysowanie").
