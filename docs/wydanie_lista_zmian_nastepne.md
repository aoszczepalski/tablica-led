# Lista zmian do następnego wydania

Po wydaniu 7.12.2026 (które jest na main bez tych zmian). Na sprzęcie nieuruchomione.

## Aktualizacja programu z pilota (C2, 7.12.2026, na sprzęcie nieuruchomione)

**Zmiany:**
- Sekcja **Aktualizacja programu** na stronie pilota (przed Diagnostyką): **Sprawdź aktualizacje**, karta nowego wydania (wersja, numer, data, rozmiar, skrócona suma SHA-256, opis), **Zainstaluj**, czterocyfrowy kod z panelu, postęp i **Przerwij**.
- Tablica pobiera tylko z naszych wydań (ten sam adres co portal). Telefon nie wysyła pliku ani adresu.
- Przed przełączeniem: zgodny rozmiar, suma SHA-256 i sprawdzenie obrazu, numer wydania większy od obecnego, bieżąca wersja potwierdzona, największy wolny blok pamięci wewnętrznej co najmniej 21 KB.
- Zerwane pobieranie, 3 kolejne przekroczenia czasu odczytu, zła suma, zły rozmiar, **Przerwij** albo ponad 5 minut: zapis porzucony, działająca wersja zostaje aktywna, nic się nie zmienia. Wznawiania w połowie nie ma, nową próbę można zacząć po 2 minutach.
- Panele są czarne od rozpoczęcia zapisu do restartu.
- `wersja.json` w wydaniu ma nowe pola: `rozmiar`, `sha256`, `czas`, `opis` (opis pisany ręcznie w `firmware/opis_wydania.txt`, pierwszy wiersz, do 80 bajtów; **przed każdym wydaniem warto go zmienić**). Instalator przez kabel i portal działają jak dotąd, workflow bez zmian.
- Bez podpisu Ed25519: zaufanie opiera się na TLS i koncie GitHub (`docs/22`).
- Tablica partycji, bezpieczniki układu i instalator przez kabel bez zmian: cofnięcie wersji kablem działa jak dotąd.

**Pierwsze wydanie z C2 trzeba wgrać portalem (BOOT 3 s) albo kablem.** Z pilota da się instalować dopiero następne. Wydania bez pól `rozmiar` i `sha256` tablica odrzuca jako niepełne.

**Ryzyko do sprawdzenia:** próg 21 KB. Diagnostyka po 4,5 h pracy pokazywała największy blok ok. 20-22 KB, więc instalacja może być odmawiana, dopóki tablica nie zostanie uruchomiona ponownie (strona pokazuje wtedy zmierzoną wartość). Progu nie obniżać bez pomiaru.

**Co odczytać w Diagnostyce:** przed instalacją największy wolny blok pamięci wewnętrznej i wolny stos pobierania; po restarcie nową wersję, partycję (zmienioną na drugą), stan "do potwierdzenia" przez 5 minut, potem "potwierdzona", i wpis "aktualizacja z pilota: ..." w dzienniku. Po nieudanej próbie: wpis z nazwą błędu i procentem, wersja bez zmian.

**Co przetestować na iPhonie (Safari):**
1. Rozwiń **Aktualizacja programu**, **Sprawdź aktualizacje**: przy braku nowego wydania "Masz najnowszą wersję".
2. Po opublikowaniu nowszego wydania: karta z opisem, **Zainstaluj**, na panelu kod, wpisanie kodu (klawiatura numeryczna). Panele gasną, po restarcie strona pisze o nowej wersji i potwierdzeniu.
3. Zły kod trzy razy: blokada na minutę.
4. W trakcie pobierania wyłącz router albo naciśnij **Przerwij**: komunikat, a po restarcie tablicy wersja bez zmian.
5. Próba w ciągu 5 minut po aktualizacji: odmowa z licznikiem do potwierdzenia.
6. Zgaś ekran telefonu w trakcie: instalacja trwa dalej, po powrocie strona pokazuje stan.

**Niekompilowane lokalnie:** `aktualizacja_sprzet.cpp`, zmiany w `main.cpp`, `pilot_serwer.cpp` i `portal.cpp` (pełną kompilację robi tylko workflow `firmware`; nowy plik sprzętowy sprawdzony lokalnie tylko na zaślepkach nagłówków).

## Pilot w symulatorze (/pilot/, 7.12.2026)

**Zmiany:**
- Naprawiony edytor **Plan doby**: strona nie dostawała pliku `plan.js` (błąd 404) i symulator nie znał adresów `/api/plan`. Lista skryptów bierze się teraz z `index.html` pilota, więc nowy skrypt trafia do symulatora sam.
- Plan doby liczy ten sam kod co na tablicy; zapis ginie po odświeżeniu strony.
- **Aktualizacja programu** jest udawana: czerwony opis SYMULACJA na stronie, wydanie "udawana", kod na udawanej tablicy, czarny ekran w trakcie, potwierdzenie skrócone do 30 s. Nic nie jest pobierane ani instalowane.
- Diagnostyka pokazuje dwie sieci o udawanych nazwach SYMULACJA-DOM i SYMULACJA-TELEFON.
- Nowy test `tests/sim/pilot_strona.mjs`: każdy skrypt strony istnieje w zbudowanym symulatorze i jest taki sam jak na tablicy, każdy adres `/api/...` ma odpowiedź; przechodzi plan doby, rysowanie, sieci, C3, C5, C6 i C2. Biegnie w `tools/testy.py` na komputerze, w workflow `proby` (blokuje podgląd) i w workflow `strona` (tylko ostrzega, nie wstrzymuje publikacji). Przed scaleniem do main warto wypchnąć gałąź `firmware`: `proby` zbuduje wtedy symulator Emscriptenem, czego lokalnie nie da się sprawdzić.

**Co odczytać w Diagnostyce:** nic nowego na tablicy (zmiana tylko w symulatorze).

**Co przetestować na iPhonie (Safari), po publikacji strony:**
1. `/pilot/`: rozwiń **Plan doby**, wybierz przykład, **Zapisz na tablicy**.
2. **Aktualizacja programu**: Sprawdź, Zainstaluj, przepisz kod widoczny na udawanej tablicy u góry strony.
3. Rysowanie, napis z odliczaniem, alarmy cen (alarm zapala dopiero nowy plik danych).
