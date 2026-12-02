# Odporność na awarie: przegląd z 2.12.2026

Przegląd kodu, bez sprzętu. Co jest sprawdzone testem na komputerze, a co wymaga prób na tablicy, napisane przy każdym punkcie.

## 1. WiFi znika na dobę

- Zadanie pobierania (`fetchTask` w `firmware/src/tablica/main.cpp`) działa na osobnym rdzeniu. Brak sieci nie zatrzymuje rysowania: pętla ekranu nie czeka na WiFi.
- Próby: po błędzie za 2, 5, 10 minut, potem co zwykły odstęp (`minutesToNextFetch`, test `tests/test_firmware.cpp`). Każda próba to najwyżej 25 s na połączenie i 15 s na zegar, potem tablica wraca do rysowania. Bez czasu z sieci (po restarcie) próba co minutę, więc tablica ruszy sama, gdy router wróci po awarii prądu.
- Zegar chodzi dalej bez sieci (zegar systemowy), czas letni liczy rdzeń lokalnie. Przy samym braku sieci godzina się nie psuje.
- Dane starzeją się według istniejących reguł: żółte oznaczenia i ostrzeżenia o wieku danych (`ostrzezenia_o_wieku_danych`, `swiezosc_rentownosci_liczona_w_dniach`). Dane nie znikają. Dodatkowo test wytrzymałościowy (`tests/test_wytrzymalosc.cpp`) przepuszcza doby bez odświeżenia danych, doby bez żadnych danych i dane sprzed tygodnia, sprawdzając limit prądu w każdej klatce.
- Pilot trzyma WiFi stale. Ponowne łączenie po zaniku routera robi biblioteka WiFi (automatyczne ponowne łączenie jest domyślnie włączone w Arduino-ESP32). **Niesprawdzone na sprzęcie:** czy po dobie bez routera tablica sama wraca do sieci i czy pilot znów odpowiada. Test: wyłącz router na kilka godzin, włącz, sprawdź `tablica.local` bez restartu.
- F8 na żywo bez sieci: zadanie samolotów kończy próbę (`plan.result(-1...)`), ekran pokazuje się bez samolotów i etykiet, nic się nie wiesza (logika w `firmware/logika/f8_siec`, testy `tests/test_f8_siec.cpp`).

## 2. dane.json przestaje się aktualizować

- Przyczyny: automat na GitHubie stanął, token wygasł, GitHub niedostępny. Tablica odróżnia: token odrzucony (kropka i żółty komunikat, `accessDenied`) od chwilowego błędu (ponawianie jak wyżej).
- Ostatni dobry plik leży we flashu (`/dane.json`, zapis przez plik tymczasowy i zmianę nazwy, więc przerwany zapis nie niszczy starego pliku). Po restarcie tablica rysuje od razu ostatnie dane, nie czeka na sieć.
- Zepsuty albo pusty plik z sieci nigdy nie zastępuje dobrych danych (`parseBoardData` zwraca błąd, `uszkodzony_plik_nie_psuje_dobrych_danych`, `wytrzymalosc_zepsute_i_puste_pliki_nie_zmieniaja_danych`).
- **Znaleziona i naprawiona luka:** plik z poprawną wersją, ale z polem `stopy` o złym typie (np. napis zamiast listy) był przyjmowany jako dane i kasował wszystkie kraje. Teraz jest odrzucany (`core/data_model.cpp`, test w `tests/test_wytrzymalosc.cpp`).
- Pilot pokazuje godzinę danych, godzinę ostatniej próby i jej wynik oraz (nowa sekcja Diagnostyka) czas ostatniego błędu pobierania.

## 3. Zanik zasilania w trakcie aktualizacji (OTA)

- Partycje: dwa sloty programu (`app0`, `app1`) i `otadata` (`firmware/partycje.csv`). Nowy program trafia do nieaktywnego slotu. Przełączenie na niego następuje dopiero po zakończeniu pobierania i sprawdzeniu obrazu (`Update.end(true)` i `esp_https_ota` robią to w tej kolejności). Zanik prądu w środku pobierania zostawia działający stary program. To wynika z dokumentacji ESP-IDF, **nie było sprawdzone na sprzęcie**.
- Ustawienia (partycja `nvs`) i dane (`spiffs` z LittleFS) leżą poza slotami programu, więc aktualizacja ich nie dotyka.
- **Samoczynny powrót do poprzedniej wersji (dodany 2.12.2026, decyzja właściciela):** po aktualizacji OTA bootloader uruchamia nową wersję w stanie "do sprawdzenia". Jeśli program zrestartuje się (awaria, watchdog, zanik prądu) zanim sam się potwierdzi, bootloader wraca do poprzedniej wersji.
  - Domyślnie Arduino-ESP32 potwierdza nową wersję od razu przy starcie (`esp32-hal-misc.c`, `verifyRollbackLater()` zwraca `false`), więc powrót praktycznie nie działał. Teraz `verifyRollbackLater()` zwraca `true` (`firmware/src/tablica/main.cpp`), a potwierdzenie (`esp_ota_mark_app_valid_cancel_rollback`) robi pętla programu dopiero po spełnieniu wszystkich warunków z `firmware/logika/potwierdzenie` (testy `tests/test_potwierdzenie.cpp`): 5 minut pracy, sterownik paneli wystartował, narysowano co najmniej 1000 klatek (pętla ekranu żyje) i od startu połączył się WiFi i serwer danych odpowiedział (także odpowiedzią o tokenie, bo to dowodzi, że WiFi działa).
  - **Czy włączone w bibliotekach:** źródła przypiętego Arduino-ESP32 3.3.13 mają ten mechanizm pod `CONFIG_APP_ROLLBACK_ENABLE`, a konfiguracja wspólna bibliotek (`esp32-arduino-lib-builder`, gałąź release/v5.5, `configs/defconfig.common`) ma `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`. W `main.cpp` jest `#error`, gdy `CONFIG_APP_ROLLBACK_ENABLE` nie jest zdefiniowane, a kompilacja w GitHub Actions (2.12.2026, commit 8abc03d) przeszła, czyli **po stronie programu rollback w bibliotekach pioarduino 55.03.313 jest włączony**. Strony bootloadera nie da się sprawdzić z kompilacji programu (bootloader jest gotowym plikiem z tych samych bibliotek i dostaje tę samą opcję, ale tego nie oglądałem). Bootloader jest wgrywany instalatorem z kabla (przy aktualizacji przez WiFi się nie zmienia), więc tablica musi mieć bootloader z tej samej serii bibliotek: wgrany pierwszy raz z instalatora spełnia to. **Czy bootloader na płytce naprawdę wraca, sprawdza dopiero test na sprzęcie** (`docs/INSTRUKCJA.md`, rozdział 8).
  - Skutek uboczny (zamierzony): przez 5 minut po aktualizacji każdy restart, także ręczny (BOOT 3 s, wyciągnięcie wtyczki), cofa wersję. Bez WiFi w ogóle (router wyłączony) wersja nie potwierdza się i po restarcie wróci stara. Odliczanie i stan widać w Diagnostyce pilota.
  - Aktualizacja kablem z instalatora wgrywa program bez stanu "do sprawdzenia", więc ta ochrona jej nie dotyczy.

## 4. Zanik zasilania w trakcie zapisu ustawień

- Pamięć ustawień (NVS) zapisuje każdy klucz osobno, każdy klucz jest zabezpieczony sumą. Przerwany zapis nie daje śmieci w pojedynczej wartości.
- **Znaleziona i naprawiona luka:** nazwa sieci, hasło i token zapisywały się trzema osobnymi kluczami. Zanik prądu między nimi dawał np. nową sieć ze starym hasłem i tablica nie łączyła się z WiFi, a naprawić to można tylko portalem. Teraz zapisują się jednym kluczem `siec` z sumą kontrolną (`packCredentials` w `firmware/logika/konfiguracja.cpp`). Wpis ucięty albo uszkodzony jest odrzucany i program używa poprzedniej wersji (starych kluczy albo poprzedniego wpisu). Test: `siec_i_token_w_jednym_wpisie_odporne_na_przerwany_zapis` obcina wpis w każdym miejscu i zmienia każdy znak.
- Pozostałe ustawienia (jasność, limit prądu, okno dnia, F8, pilot, układ paneli) przy przerwanym zapisie mogą być częściowo nowe, częściowo stare. Każda wartość jest sama poprawna i przechodzi przez `sanitized()`, więc mieszanka nie psuje działania (najwyżej trzeba zapisać ustawienia jeszcze raz). Nie robiłem jednego bloku na wszystko, bo to większa zmiana formatu bez potrzeby.
- Sparowane telefony pilota (`pilotsp`) to jeden klucz, więc zapis jest atomowy.
- Zapis danych (`/dane.json`) opisany w punkcie 2.

## Co wymaga sprzętu

1. Powrót WiFi po dłuższym zaniku routera (punkt 1).
2. Przerwanie aktualizacji przez wyciągnięcie wtyczki (punkt 3). Test: zacznij aktualizację z portalu, w trakcie odłącz zasilanie, włącz. Tablica ma wstać na starym programie.
2a. Powrót po restarcie w ciągu 5 minut od aktualizacji i potwierdzenie po 5 minutach (punkt 3, test w `docs/INSTRUKCJA.md`, rozdział 8).
3. Przerwanie zapisu ustawień. Test jest trudny do wykonania ręcznie (okno zapisu to ułamki sekundy), więc opieramy się na teście logiki i dokumentacji NVS.
