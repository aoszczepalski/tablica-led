# N1: instrukcja wdrożenia z telefonu

Wszystko w przeglądarce telefonu (zalogowany GitHub, konto aoszczepalski). Kolejność: najpierw ETAP 1, potem ETAP 2. Etap 2 w niedzielę 6.12.2026 po południu (poza oknami otwarcia giełd).

Czego nie zrobisz z telefonu: pliku `docs/08_dzienne_10y.md` (leży tylko u Ciebie na komputerze, nie ma go w git). Dojdzie osobno z komputera, nie blokuje niczego.

## ETAP 1: kopie w prywatnym repo (nic nie znika, nic się nie nadpisuje)

1. Otwórz link i kliknij zielony **Create pull request** (tytuł i opis są już wpisane):
   https://github.com/aoszczepalski/tablica-led/compare/main...n1-kopie?expand=1&title=N1%20etap%201%3A%20kopie%20w%20prywatnym%20repo&body=Dodaje%20dwa%20r%C4%99czne%20workflow%3A%20kopie-n1%20%28archiwum%20historii%20dane%20i%20pe%C5%82ne%20nagrania%20w%20prywatnym%20repo%2C%20bez%20nadpisywania%29%20oraz%20przywroc-dane-n1%20%28awaryjne%20cofni%C4%99cie%20stanu%20na%20ga%C5%82%C4%85%C5%BA%20dane%29.%20Nic%20nie%20zmienia%20w%20automacie.
2. Poczekaj, aż na dole PR przy sprawdzeniu `testy` będzie zielony znaczek (kilka minut).
3. Kliknij **Merge pull request**, potem **Confirm merge**.
4. Otwórz https://github.com/aoszczepalski/tablica-led/actions , w lewym menu wybierz **kopie-n1**, kliknij **Run workflow**, gałąź **main**, zielony **Run workflow**.
5. Po 1-2 minutach odśwież stronę i otwórz ten przebieg.

**Jak poznać, że jest dobrze:**
- Przebieg jest zielony.
- Na jego stronie (Summary) są trzy linie: "1.1 stan.json zgodny", "1.3 gałąź archiwum-dane: N commitów" i "1.4 gałąź nagrania: N plików".
- W prywatnym repo `tablica-led-dane` (lista gałęzi) są nowe gałęzie `archiwum-dane` i `nagrania`, a `main` jest jak był.

**Jak poznać, że jest źle:** przebieg jest czerwony i w Summary stoi powód. Najczęstszy: "stan.json różni się" (automat zapisał nowe dane w trakcie sprawdzania): uruchom ponownie krok 4. Czerwony przebieg niczego nie zapisał. Można go powtarzać (nic się nie duplikuje).

## ETAP 2: automat czyta i zapisuje stan w prywatnym repo

Warunek: ETAP 1 zielony. Nie zaczynaj, gdy trwa okno po otwarciu giełdy (GPW i Xetra 9:00, USA 15:30 czasu polskiego, w niedzielę po południu jest spokojnie).

1. Otwórz link i kliknij **Create pull request**:
   https://github.com/aoszczepalski/tablica-led/compare/main...n1-prywatne?expand=1&title=N1%20etap%202%3A%20stan%20automatu%20w%20prywatnym%20repo&body=Automat%20czyta%20i%20zapisuje%20stan%20w%20prywatnym%20repo%20%28ga%C5%82%C4%85%C5%BA%20stan%29%2C%20publiczny%20dane.json%20to%20mock%2C%20odswiezono.json%20to%20sam%20czas%20od%C5%9Bwie%C5%BCenia%2C%20dobowa%20kopia%20na%20ga%C5%82%C4%99zi%20kopie.%20Szczeg%C3%B3%C5%82y%20w%20docs%2Fn1%2FINSTRUKCJA_WDROZENIA.md.
2. Poczekaj na zielone `testy`.
3. Kliknij **Merge pull request**, **Confirm merge**. Od tej chwili automat jest na nowym układzie.
4. Scalenie samo uruchamia przebieg **strona** (Actions → strona, wpis z napisem o scaleniu). Poczekaj, aż skończy się na zielono (kilka minut).
5. Uruchom drugi przebieg ręcznie: Actions → **strona** → **Run workflow** → gałąź **main** → zaznacz **Odśwież teraz** (`wymus`) → zielony **Run workflow**. Poczekaj na zielony. (Pierwszy przebieg czyta jeszcze stary układ prywatnego repo i zakłada gałąź `stan`, drugi sprawdza już normalną ścieżkę.)

**Jak poznać, że jest dobrze** (po drugim przebiegu):
- Oba przebiegi są zielone; w kroku "Pamięć automatu (prywatne repo)" jest zielony znaczek. W pierwszym przebiegu w adnotacji stoi "gałąź main", w drugim "gałąź stan".
- https://aoszczepalski.github.io/tablica-led/dane.json ma na początku `"mock":true` (dane przykładowe, to ma tak być).
- https://aoszczepalski.github.io/tablica-led/odswiezono.json ma `wygenerowano_utc` sprzed kilku minut (czas UTC: w Warszawie zimą godzina później).
- W prywatnym repo `tablica-led-dane` są gałęzie `stan`, `kopie`, `main`, `archiwum-dane`, `nagrania`. Gałąź `stan` ma commit sprzed kilku minut, `main` ma tylko `dane.json` i `README.md`.
- Po godzinie (3-6 budzeń) na liście przebiegów `strona` widać krótkie zielone przebiegi z szarym (pominiętym) zadaniem `budowa`: automat nie buduje co 5-10 minut, tylko mniej więcej co 30.

**Jak poznać, że jest źle:** czerwony przebieg. Otwórz go i zobacz, który krok jest czerwony. Czerwony krok "Pamięć automatu" znaczy, że nie udało się odczytać prywatnego repo (zły klucz, brak sekretu `DANE_DEPLOY_KEY`): nic nie zostało zapisane, publiczna strona zostaje z poprzednią wersją. Wtedy napisz do mnie, nic nie musisz cofać.

## COFNIĘCIE (kilka minut, wszystko z telefonu)

Kiedy: po scaleniu ETAPU 2 coś nie działa i nie da się szybko naprawić. Cofnięcie przywraca stary układ: stan na publicznej gałęzi `dane`, prawdziwy `dane.json` na stronie. Kolejność ma znaczenie: najpierw stan, potem cofnięcie PR.

1. **Skopiuj stan z prywatnego repo z powrotem na `dane`:** Actions → **przywroc-dane-n1** → **Run workflow** → w polu wpisz `TAK` → zielony **Run workflow**. Poczekaj na zielony (1-2 minuty). To zwykły dodatkowy commit na gałęzi `dane` (nic nie jest kasowane). Bez tego stary automat ruszyłby ze stanem z chwili wdrożenia i zgubiłby historię i szczyty z czasu pracy nowego układu. Gdyby krok się nie udał, a zależy Ci na czasie, przejdź dalej: stracisz tylko dane z godzin pracy nowego układu.
2. **Cofnij PR:** https://github.com/aoszczepalski/tablica-led/pulls?q=is%3Apr+is%3Amerged → wejdź w scalony PR "N1 etap 2..." → przycisk **Revert** → **Create pull request** → poczekaj na zielone `testy` → **Merge pull request**, **Confirm merge**. To przywraca stary `strona.yml` (czyta i zapisuje gałąź `dane`), stary `tools/prywatne_repo.py` i usuwa `odswiezono.json` z automatu. Nie rusza etapu 1 (workflow `kopie-n1`, `przywroc-dane-n1`) ani prywatnego repo.
3. Scalenie cofnięcia uruchamia przebieg **strona**. Gdy skończy, uruchom jeszcze raz ręcznie z zaznaczonym **Odśwież teraz**. https://aoszczepalski.github.io/tablica-led/dane.json ma znowu prawdziwe dane (bez `"mock":true`).

Czego cofnięcie nie robi: gałęzie `stan`, `kopie`, `archiwum-dane`, `nagrania` zostają w prywatnym repo (nic nie szkodzą); `main` prywatnego repo stary automat znowu nadpisze pełną kopią, więc tablica dalej ma skąd czytać. Między krokiem 1 a 2 nowy układ może jeszcze zapisać kilka odświeżeń tylko w prywatnym repo: to najwyżej kilka minut historii, nie szczyty.

Nie sprawdzone z kluczem: wszystkie te przebiegi (klucz ma tylko GitHub Actions), w tym `przywroc-dane-n1`. Logika jest przetestowana na lokalnych repo, ale pierwszy przebieg na prawdziwym prywatnym repo jest pierwszym sprawdzeniem. Czas "kilka minut" zależy od testów w kroku 2 (jeśli GitHub wymaga zielonych).

## Później (nie teraz)

- Skasowanie gałęzi `dane` i wiersza `dane` w `testy.yml`: dopiero po 48 godzinach zielonych przebiegów (etap 4 planu N1).
- Fixtury w publicznym repo (etap 3 planu N1) i przepisanie historii (etap 5): osobne decyzje, tu nie wchodzą.
