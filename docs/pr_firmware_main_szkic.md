# PR firmware -> main (szkic, nie otwarty)

Tytuł: Wydanie: kolejka 11.12, stabilizacja, Diagnostyka po rozwinięciu, sanie z ogonem iskier

Otworzyć dopiero po "kalendarz OK" właściciela. Nie scalać bez zgody.

## Co zawiera
Pełna lista, powody i czego nie sprawdzono na sprzęcie: `docs/wydanie_lista_zmian_nastepne.md`. W skrócie:
- Aktualizacja programu z pilota (C2), Test po wgraniu, pilot w symulatorze.
- Pasek WIG20 i MAG 7 na wspólnym ruchu, napis użytkownika na tym samym komponencie, rysowanie pod palcem, przygotowanie mapy i F5 z wyprzedzeniem, stos per ekran, mDNS po krótkim zerwaniu, pomiar ciszy, przyczyna błędu pobrania.
- Stabilizacja: podział `pilot_serwer.cpp`, ekranu świątecznego i `main.cpp`, `-Wunused` i cppcheck w CI, martwy kod usunięty, Diagnostyka pod `/api/diagnostyka`.
- Sanie z ogonem iskier (przelot dłuższy, okres bez zmian), jedno wzorzec golden zmieniony przez odstępstwo od makiety.
- Automat: próg rentowności miesięcznych (10Y LT), adnotacje kalendarza (bez nowych dat).

## Stan
- Scalone z `main` po N1 (6cd59ab): konflikt tylko w `docs/03_dane.md`. Pliki N1 poza `strona.yml` (jeden dodatkowy krok, tylko ostrzega) nietknięte.
- Testy lokalne (`tools/testy.py`): WSZYSTKO OK. CI na gałęzi: testy, firmware, proby zielone.
- Na sprzęcie nieuruchomione. Po wgraniu odczytać: Diagnostyka (czas klatki per ekran, stos, pamięć pilota), sanie, rysowanie na iPhonie.

🤖 Generated with [Claude Code](https://claude.com/claude-code)