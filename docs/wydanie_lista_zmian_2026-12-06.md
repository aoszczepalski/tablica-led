# Lista zmian do wydania (6.12.2026)

## Poprawka OTA w portalu

**Co:** trzy zmiany w portalu ustawień (`/aktualizuj` i `/wgraj`), cała logika decyzji w `firmware/logika/ota_zasady` z testami `tests/test_ota_zasady.cpp`, `portal.cpp` tylko ją woła:
- Odmowa zapisu, gdy działająca wersja czeka na potwierdzenie (`ESP_OTA_IMG_PENDING_VERIFY`): komunikat "Bieżąca wersja jeszcze nie została potwierdzona. Zapis nadpisałby jedyną znaną dobrą kopię. Poczekaj kilka minut po starcie albo uruchom ponownie." Do drugiego slotu nie trafia żaden bajt (przy `/wgraj` decyzja przed `Update.begin`, przy `/aktualizuj` przed połączeniem z WiFi).
- `/aktualizuj` instaluje tylko wersję nowszą. Skrót commitu nie ma kolejności, więc doszedł numer wydania: numer przebiegu workflow `firmware` (`GITHUB_RUN_NUMBER`) jako `NUMER_WERSJI` w programie (`firmware/wersja.py`) i `numer` w `wersja.json` (`firmware/wydanie.py`). Ten sam skrót lub ten sam numer: "Masz najnowszą wersję". Starszy lub brak numeru w opisie: odmowa, bez zmian. Program zbudowany lokalnie ma numer 0 i uznaje każde wydanie za nowsze.
- Powrót do starszej wersji tylko osobnym przyciskiem **Zainstaluj starszą wersję** z ostrzeżeniem i polem potwierdzenia (puste, wymagane). **Wgraj plik** wymaga zaznaczenia potwierdzenia, bo wersji pliku nie znamy.

**Dlaczego:** znalezisko z `docs/22_c2_aktualizacja_z_pilota.md`: zapis tuż po aktualizacji (BOOT 3 s) nadpisywał jedyną znaną dobrą kopię, a równość skrótu pozwalała zainstalować starszą wersję.

**Co sprawdzić w portalu (sprzęt, niesprawdzone):**
1. Zaraz po aktualizacji przez WiFi, przed upływem 5 minut: BOOT 3 s, **Pobierz i zainstaluj nowszą** oraz **Wgraj plik** (z zaznaczonym potwierdzeniem) dają komunikat o niepotwierdzonej wersji, wersja po restarcie bez zmian.
2. Po potwierdzeniu (Diagnostyka: "potwierdzona"): przy tej samej wersji "Masz najnowszą wersję"; po opublikowaniu nowszego wydania instalacja przebiega.
3. Przycisk **Zainstaluj starszą wersję** bez zaznaczonego pola nie wysyła formularza; z polem instaluje opublikowane wydanie (do próby trzeba mieć w internecie wydanie o niższym numerze niż w tablicy).
4. Pierwsze wydanie z tą poprawką musi być wgrane kablem albo starym mechanizmem (stary program nie zna numeru); `wersja.json` ma od teraz pole `numer`.

**Niekompilowane lokalnie:** `portal.cpp` i skrypty PlatformIO (kompiluje je tylko workflow `firmware`). Logika i strona ustawień są w testach na komputerze.
