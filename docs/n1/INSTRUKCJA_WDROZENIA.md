# N1: instrukcja wdrożenia z telefonu

Plan na czwartek 10.12.2026 rano. Wszystko w przeglądarce telefonu (nie w aplikacji GitHub), zalogowany GitHub, konto aoszczepalski.

**Kolejność jest obowiązkowa: najpierw ETAP 1, potem ETAP 2.** Gdyby etap 2 wszedł bez etapu 1, cofnięcie usunęłoby też narzędzie do przywracania stanu.

**Kiedy:** najlepiej między 9:45 a 11:45. Wtedy nie trwa okno po otwarciu Xetry (9:00), fixing NBP (12:00) ani dane CPI z USA (14:30).

Przy każdym scaleniu używaj zwykłego **Merge pull request** (nie "Squash" i nie "Rebase").

Jeśli któryś przebieg uruchomiony ręcznie pokaże się jako anulowany (szary), uruchom go jeszcze raz. GitHub trzyma w kolejce tylko jeden oczekujący przebieg, a budzik co 5 minut może wypchnąć Twój.

## Przed startem (tablica)

Wejdź na `http://tablica.local`, rozwiń **Diagnostyka** i zrób zrzut ekranu wierszy: "Pobrania danych od północy", "Przyczyna ostatniego nieudanego pobrania danych", "Pobieranie kalendarz.json", "Pobieranie spolki.json", "Pobieranie heatmapy.json" i "Wersja". To punkt odniesienia.

## ETAP 1: kopie w prywatnym repo (nic nie znika, nic się nie nadpisuje)

1. Otwórz link i kliknij zielony **Create pull request** (tytuł i opis są już wpisane):
   https://github.com/aoszczepalski/tablica-led/compare/main...n1-etap1?expand=1&title=N1%20etap%201%3A%20kopie%20w%20prywatnym%20repo&body=Dodaje%20dwa%20r%C4%99czne%20workflow%3A%20kopie-n1%20%28archiwum%20historii%20dane%20i%20pe%C5%82ne%20nagrania%20w%20prywatnym%20repo%2C%20bez%20nadpisywania%29%20i%20przywroc-dane-n1%20%28awaryjne%20cofni%C4%99cie%20stanu%20na%20ga%C5%82%C4%85%C5%BA%20dane%29%20oraz%20instrukcj%C4%99%20wdro%C5%BCenia.%20Automatu%20nie%20zmienia.
2. Poczekaj, aż na dole PR sprawdzenia `testy` będą zielone.
3. Kliknij **Merge pull request**, potem **Confirm merge**.
4. Otwórz https://github.com/aoszczepalski/tablica-led/actions/workflows/kopie-n1.yml , kliknij **Run workflow**, gałąź **main**, zielony **Run workflow**.
5. Po chwili odśwież stronę i otwórz ten przebieg.

**Dobrze:**
- Przebieg jest zielony.
- W jego podsumowaniu (Summary) są linie "1.1 stan.json zgodny", "1.3 gałąź archiwum-dane: ... commitów" i "1.4 gałąź nagrania: ... plików".
- W prywatnym repo `tablica-led-dane` pojawiły się gałęzie `archiwum-dane` i `nagrania`, a `main` jest jak był.

**Źle:** przebieg czerwony, powód w Summary. "stan.json różni się" znaczy, że automat zapisał nowe dane w trakcie sprawdzania: uruchom punkt 4 jeszcze raz. Przy tym błędzie nic nie zostało zapisane. Przebieg można powtarzać.

**Tablica po etapie 1:** nic się nie zmienia, automat działa jak dotąd. Diagnostyka jak na zrzucie.

**Cofnięcie etapu 1:** nie jest potrzebne (dodaje tylko dwa ręczne przyciski i kopie).

## ETAP 2: automat czyta i zapisuje stan w prywatnym repo

Warunek: etap 1 scalony i przebieg `kopie-n1` zielony.

1. Otwórz link i kliknij **Create pull request**:
   https://github.com/aoszczepalski/tablica-led/compare/main...n1-etap2?expand=1&title=N1%20etap%202%3A%20stan%20automatu%20w%20prywatnym%20repo&body=Scala%C4%87%20dopiero%20po%20etapie%201.%20Automat%20czyta%20i%20zapisuje%20stan%20w%20prywatnym%20repo%20%28ga%C5%82%C4%85%C5%BA%20stan%29%2C%20na%20prywatnym%20main%20zostaj%C4%85%20dane.json%20i%20kalendarz.json%20dla%20tablicy%2C%20publicznie%20tylko%20przyk%C5%82ady%20i%20czas%20od%C5%9Bwie%C5%BCenia.%20Kroki%20i%20cofni%C4%99cie%3A%20docs%2Fn1%2FINSTRUKCJA_WDROZENIA.md.
2. Poczekaj na zielone `testy`.
3. Kliknij **Merge pull request**, **Confirm merge**. Od tej chwili działa nowy układ.
4. Scalenie samo uruchamia przebieg **strona**: https://github.com/aoszczepalski/tablica-led/actions/workflows/strona.yml . Poczekaj, aż będzie zielony.
5. Uruchom drugi przebieg ręcznie: na tej samej stronie **Run workflow**, gałąź **main**, zaznacz **Odśwież teraz**, **Run workflow**. Poczekaj na zielony. Pierwszy przebieg czyta jeszcze stary układ i zakłada gałąź `stan`, drugi sprawdza już zwykłą ścieżkę.

**Dobrze (po drugim przebiegu):**
- Zadania `sprawdz`, `budowa`, `publikacja` zielone. Szare (pominięte) `kopia_kontrola` to dobrze.
- Adnotacje przebiegu: "Stan pobrany z prywatnego repo (gałąź stan)" (w pierwszym przebiegu: "gałąź main"), "Zapisane w prywatnym repo (gałąź stan)" i "Dla tablicy na main prywatnego repo: README.md, dane.json, kalendarz.json". **Musi tam być kalendarz.json.**
- Prywatne repo, gałąź `main`: dokładnie `README.md`, `dane.json`, `kalendarz.json`. Są też gałęzie `stan`, `kopie`, `archiwum-dane`, `nagrania`. Gałęzie `spolki` i `heatmapy` (jeśli były) zostają bez zmian.
- https://aoszczepalski.github.io/tablica-led/dane.json zawiera `"mock":true` (dane przykładowe, tak ma być).
- https://aoszczepalski.github.io/tablica-led/kalendarz.json zawiera `"mock":true` i napis "MOCK".
- https://aoszczepalski.github.io/tablica-led/odswiezono.json ma `wygenerowano_utc` sprzed kilku minut (czas UTC: w Warszawie zimą godzina więcej).
- Symulator (https://aoszczepalski.github.io/tablica-led/): Dane, **Prywatne (z tokenem)** pokazuje `DANE: prawdziwe, prywatne`, a pod spodem "Kalendarz: prawdziwe, z prywatnego repo". Bez tokenu symulator pokazuje `MOCK`, to teraz normalne.
- Po godzinie na liście przebiegów `strona` są krótkie zielone przebiegi z pominiętym zadaniem `budowa`: automat nie buduje przy każdym budzeniu.

**Tablica po etapie 2** (sprawdź po drugim przebiegu i jeszcze raz po godzinie):
- Żeby tablica od razu pobrała wszystkie pliki od nowa, wyłącz ją i włącz. Zrób to tylko, gdy w Diagnostyce wiersz "Wersja" mówi "potwierdzona".
- "Przyczyna ostatniego nieudanego pobrania danych": brak.
- "Pobieranie kalendarz.json": wynik "nowy plik (200)" albo "bez zmian (304)". **"pliku nie ma w repo (404)" to powód do cofnięcia.** Bez restartu tablica pyta o kalendarz co 45 minut.
- "Pobieranie spolki.json" i "heatmapy.json": tak samo jak na zrzucie sprzed wdrożenia.
- Liczby błędów w "Pobrania danych od północy" nie rosną, a godzina danych na tablicy się przesuwa.

**Źle:** czerwony przebieg `strona`.
- Czerwony krok "Pamięć automatu (prywatne repo)" albo "Zapis stanu": nic nie zostało nadpisane, ale tablica dostaje stary plik, a budzik będzie dawał czerwone przebiegi co 5 minut. Napisz do mnie, a jeśli nie da się tego szybko naprawić, cofnij (niżej).
- Zielone `budowa` i `publikacja`, czerwone `kopia_kontrola`: stan się zapisał, ale plik dla tablicy nie. Uruchom `strona` jeszcze raz z **Odśwież teraz**.

## COFNIĘCIE etapu 2

Przywraca stary układ: stan na publicznej gałęzi `dane`, prawdziwe `dane.json` i `kalendarz.json` na stronie. Najpierw stan, potem cofnięcie PR.

1. **Stan z powrotem na `dane`:** https://github.com/aoszczepalski/tablica-led/actions/workflows/przywroc-dane-n1.yml , **Run workflow**, w polu wpisz `TAK`, **Run workflow**. Poczekaj na zielony. W Summary: "Przywrócono stan na gałąź dane ... z kalendarzem". Wraca `stan.json` (razem z pamięcią kalendarza i szczytami), `historia`, `dane.json` i `kalendarz.json`. To zwykły dodatkowy commit, nic nie jest kasowane z historii. Gdyby ten krok się nie udał, a zależy Ci na czasie, przejdź dalej: stary automat ruszy ze stanu z chwili wdrożenia, a nowsza historia zostanie tylko w prywatnym repo.
2. **Cofnij PR:** https://github.com/aoszczepalski/tablica-led/pulls?q=is%3Apr+is%3Amerged , wejdź w "N1 etap 2...", przycisk **Revert**, **Create pull request**, poczekaj na zielone `testy`, **Merge pull request**, **Confirm merge**. **Nie cofaj etapu 1.**
3. Scalenie cofnięcia samo uruchamia `strona`. Gdy skończy, uruchom ją jeszcze raz ręcznie z **Odśwież teraz**.

**Dobrze po cofnięciu:** oba przebiegi zielone; publiczne `dane.json` i `kalendarz.json` nie mają `"mock":true`; w Diagnostyce tablicy "Pobieranie kalendarz.json" to 200 albo 304.

Gałęzie `stan` i `kopie` zostają w prywatnym repo i niczemu nie szkodzą. Ponowne wdrożenie (Revert na PR cofnięcia) samo weźmie nowszy stan.

Przycisk **Revert** może się nie udać, jeśli po etapie 2 do `main` weszły inne zmiany w tych samych plikach. Wtedy napisz do mnie.

## Czego nikt jeszcze nie sprawdził

- Żaden z tych przebiegów nie działał z prawdziwym kluczem i prawdziwym prywatnym repo (klucz ma tylko GitHub Actions). Logika jest sprawdzona testami na lokalnych repozytoriach; pierwszy przebieg w czwartek jest pierwszym prawdziwym sprawdzeniem.
- Zachowania tablicy po zmianie nie sprawdzono na sprzęcie. Sprawdzono testem, że wszystkie adresy z programu tablicy wskazują istniejące pliki.

## Co zostaje publiczne po etapie 2 (osobne decyzje, nie teraz)

- Gałąź `dane` (zamrożona w chwili wdrożenia) z prawdziwymi liczbami i cała historia git. Skasowanie `dane` najwcześniej po 48 godzinach zielonych przebiegów.
- Nagrania testowe w `pipeline/testy/nagrania` i `tests/f8`.
- `docs/08_dzienne_10y.md` leży tylko na Twoim komputerze i nie jest objęty kopią.
