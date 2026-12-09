# Żywe sprawdziany decyzji banków centralnych

Cel: sprawdzić na prawdziwych zdarzeniach, czy WYN decyzji pojawia się w kalendarzu w minucie decyzji (komunikaty prasowe banków, `docs/03_dane.md`, "Komunikaty prasowe banków jako źródło WYN"). Pierwsze zdarzenia: FOMC 9.12.2026, EBC i BoE 17.12.2026.

**Do wypełnienia po zdarzeniu. FOMC 9.12.2026 wypełniony z odczytu 9.12.2026 (ok. 19:45Z); EBC i BoE NIESPRAWDZONE: komórki bez wyniku.** Niczego nie wpisujemy z pamięci ani z założenia.

| Zdarzenie | Minuta decyzji (UTC, z YAML) | Minuta pojawienia się w RSS (UTC, +min) | Minuta WYN w kalendarz.json (UTC, +min) | Czy Actions dostał odpowiedź bez blokady | Uwagi |
|---|---|---|---|---|---|
| FOMC 9.12.2026 (`fomc_12`) | 19:00 (14:00 ET, 20:00 w Polsce), godzina zwyczajowa | 19:01:55Z (+2 min) | 19:01:55Z (+2 min); w `kalendarz.json` na gałęzi `dane` od commitu 19:02:18Z (wyn 4.25, pop 4.00) | tak (proby: ok 1, blokada 0, blad 0) | Źródło WYN: `komunikat`. Przebieg `strona` z 19:00:58Z (workflow_dispatch) zakończony sukcesem o 19:02:45Z; poprzedni przebieg 18:55:17Z nie miał jeszcze WYN. Brak ostrzeżenia `BRAK WYN po 30 min` w adnotacjach przebiegu, bbez ostrzeżenia o odrzuceniu komunikatu. Odczyt: 9.12.2026 ok. 19:45Z (+45 min). Niesprawdzone: czas publikacji w samym komunikacie banku, wiersz Diagnostyki na tablicy, pełny dziennik przebiegu (wymaga logowania). |
| EBC 17.12.2026 (`ebc_12`) | 13:15 (14:15 CET), godzina zwyczajowa | | | | |
| BoE 17.12.2026 (`boe_12`) | 12:00, godzina zwyczajowa | | | | |

Minuta decyzji w tabeli to godzina z listy terminów (`pipeline/kalendarz_terminy.yaml`), nie potwierdzony czas publikacji. Jeśli bank opublikował o innej porze, wpisz to w uwagach.

## Skąd brać dane

1. **Dziennik przebiegu** (workflow `strona`, strona przebiegu w GitHub Actions oraz podsumowanie przebiegu): w przebiegu, który przyjął WYN, jest sekcja "Decyzje banków" z linią w formie

   `DECYZJA ebc_12: decyzja 13:15Z, RSS hh:mmZ (+n min), WYN hh:mmZ (+n min), zrodlo OK`

   (to tylko wzór formatu, liczby w nim nie są wynikiem). "RSS" to pierwszy przebieg automatu, który zobaczył komunikat w kanale: górna granica z rozdzielczością okna (przebiegi co kilka minut, punkty +2, +7, +15, +30 min). "WYN" to przebieg, który wpisał WYN. "zrodlo": `OK` (serwer odpowiadał), `BLOKADA` (403, 429, timeout w oknie po decyzji), `BLAD` (inny błąd sieci) albo `bez prob`.
2. **Ostrzeżenie `BRAK WYN po 30 min`** (`::warning` w przebiegu, tytuł "Kalendarz"): pojawia się, gdy 30 minut po decyzji nadal nie ma WYN; zawiera te same minuty (RSS, źródło). Jeśli było, wpisz w uwagach.
3. **`stan.json`** na gałęzi `dane` (publiczny stan automatu, bez wartości stop): `kalendarz.dziennik.<id>` z polami `decyzja`, `rss`, `wyn`, `wyn_zrodlo` (`komunikat` albo `stopy`) i `proby` (liczniki `ok`, `blokada`, `blad`). Zostaje 60 dni.
4. **`kalendarz.json`**: czy pole `wyn` pozycji jest wpisane i o której godzinie zmienił się plik (historia commitów gałęzi `dane`).
5. **Tablica**: po pobraniu pliku Diagnostyka pilota ma wiersz "Decyzje banków bez WYN po terminie"; ostrzeżenie pojawia się, gdy decyzja minęła o ponad 30 minut bez WYN, i znika po pojawieniu się WYN albo po 14 dniach. Pozycje bez godziny (BoJ, RPP) go nie dają.

## Jak wypełnić

- Minuta decyzji: pole `decyzja` z dziennika.
- RSS: pole `rss` (brak pola oznacza, że przebieg nie zobaczył komunikatu z dnia decyzji w kanale).
- WYN: pole `wyn` i `wyn_zrodlo`. Gdy źródłem są `stopy`, komunikat nie zadziałał (sprawdź `proby` i uwagi przebiegu).
- Odpowiedź bez blokady: `proby.blokada` równe 0 i `proby.ok` większe od 0 daje "tak"; w przeciwnym razie "nie" z liczbami w uwagach.
- Uwagi: opóźnienie kanału względem godziny w komunikacie (czas z samego komunikatu banku), odrzucenie komunikatu (ostrzeżenie "komunikat banku odrzucony"), zmiana układu zdania.

Wnioski (czy punkty +2, +7, +15, +30 minut wystarczają, czy trzeba gęstszych okien, czy układ zdań z grudnia zgadza się z parserem) wpisać dopiero po wypełnieniu tabeli.
