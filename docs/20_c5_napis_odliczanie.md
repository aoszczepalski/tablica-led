# 20. Pilot 2.0, C5: własny napis i własne odliczanie do daty (makieta do akceptacji)

Stan 6.12.2026: **tylko makieta i opis, kodu rdzenia ani firmware nie ma.** Kod dopiero po akceptacji i na osobne polecenie. Rekomendacje z końca dokumentu są wpisane do `docs/decyzje_bez_pytania.md` jako przyjęte (właściciel przegląda hurtem).

- Makieta strony: `docs/makiety/pilot_napis_odliczanie.html` (jeden plik, bez zewnętrznych zasobów, nic nie łączy się z tablicą, układ i kolory jak `docs/makiety/pilot_uklad.html`). Stan początkowy z adresu: `#s=pusto|napis-pasek|napis-ekran|translit|odl`.
- Zrzuty strony 390 px (skala 2): `docs/img/pilot_napis_pusto.png`, `pilot_napis_pasek.png`, `pilot_napis_ekran.png`, `pilot_napis_translit.png` (ogonki i znaki spoza czcionki), `pilot_napis_odliczania.png`.
- **Wygląd na panelu z prawdziwego kodu rdzenia** (czcionki F3 i F5, `drawText`, ekran Notowania z `mock/dane.json`): `tools/podglad/c5_c6_zrzuty.py` buduje `tools/podglad/c5_c6_render.cpp` kompilatorem z pakietu ziglang, jak `tools/testy.py`. To narzędzie podglądu, nie kod rdzenia: układ jest propozycją, w rdzeniu nie ma jeszcze ekranu napisu. Obrazy 128x64 (okrągłe diody, skala 6): `docs/img/c5_pasek_krotki.png`, `c5_pasek_dlugi.png`, `c5_ekran_duzy.png`, `c5_ekran_maly.png`, `c5_ekran_translit.png`, `c5_odliczanie.png`, `c5_odliczanie_jutro.png`, `c5_odliczanie_dzis.png`, `c5_odliczanie_dlugie.png`, `c5_odliczanie_pasek.png`.
- Podgląd panelu w makiecie rysuje JS (tylko w makiecie), tymi samymi mapami bitowymi czcionek co rdzeń, wyciągniętymi z `core/fonts`. Zgodność z rdzeniem sprawdza `node tools/podglad/c5_parytet.mjs` (maski diod 6 napisów: zgodne co do diody; po `python tools/podglad/c5_c6_zrzuty.py --fonty-i-parytet`). Na prawdziwej stronie JS nie rysuje ekranów: obraz idzie z tablicy (podgląd na żywo C1), zgodnie z zasadą z `CLAUDE.md`.

## Co to jest

1. **Napis do 40 znaków.** Pokazywany albo **na pasku** (zastępuje na X minut pasek notowań w wierszu y55), albo **na pełnym ekranie** (nowy ekran "NAPIS I ODLICZANIE", wybierany jak każdy inny: kafel w grupie Inne, tryby Na stałe, 15 min, 1 h, 3 h, także w edytorze planu doby z `docs/19`).
2. **Do trzech odliczań do daty** (nazwa do 16 znaków, data, kolor). Każde jest pozycją paska notowań (można wyłączyć) i stroną ekranu pełnoekranowego. Liczy dni kalendarzowe wg czasu warszawskiego; w dniu docelowym pokazuje DZIS; dzień później odliczanie samo znika (miejsce się zwalnia).

Ekran pełnoekranowy pokazuje po kolei zapisany napis i odliczania, każdą stronę 8 s (jedna strona stoi bez zmian).

## Wygląd (kolory zgodne z zasadami właściciela)

- Zegar HH:MM F5 niebieski w rogu (jak na innych ekranach), po prawej F3 beżowy `#b09a7a` "WRACA ZA N MIN" przy trybie na czas (beż zamiast szarości obok niebieskiego). Napis: F5, kolor do wyboru z czterech: bursztyn `#ffb000` (domyślny), biały `#e6e6e6`, błękit `#5ab4ff`, żółty `#ffc400`. Zielonego i czerwonego nie ma w wyborze, więc nie ma pary tych barw jako jedynej różnicy.
- **Pasek:** napis do 21 znaków (126 diod) stoi wyśrodkowany; dłuższy przewija się od prawej krawędzi z prędkością paska (28 diod/s). Zastępuje pasek notowań na czas X (15 min, 1 h, 3 h, 24 h), potem wraca pasek. Obraz: `c5_pasek_krotki.png`, `c5_pasek_dlugi.png`.
- **Pełny ekran:** algorytm wybiera największy rozmiar: F5 w skali 2 (10 znaków w wierszu, do 3 wierszy, zawijanie po słowach), a gdy się nie mieści, F5 w skali 1 (21 znaków w wierszu, do 5 wierszy; zbyt długie słowo jest łamane). Tekst wyśrodkowany w pionie od y12. Obrazy: `c5_ekran_duzy.png` ("WITAJ W DOMU"), `c5_ekran_maly.png` (40 znaków w 2 wierszach).
- **Odliczanie, pełny ekran:** nazwa F5 (skala 1) wyśrodkowana, liczba dni F5 w skali 3 biała (powyżej 999 dni skala 2), "DNI" albo "DZIEN" F5 w skali 2 w kolorze odliczania, pod spodem `DO dd.mm.rrrr` F3 beżowy. W dniu docelowym DZIS w skali 4. Obrazy: `c5_odliczanie.png`, `c5_odliczanie_jutro.png` (1 DZIEN), `c5_odliczanie_dzis.png`, `c5_odliczanie_dlugie.png` (3 tys. dni).
- **Odliczanie jako pozycja paska:** `URLOP 23 DNI` (nazwa w kolorze odliczania, liczba biała, "DNI" F3 beżowe) na początku obiegu paska, potem zwykłe pozycje (`c5_odliczanie_pasek.png`, tu pokazane z przesuniętym prawdziwym paskiem).
- Pobór prądu: ekran pełnoekranowy zapala kilkaset diod, mniej niż Notowania; ogranicznik prądu i sufit 4,0 A działają jak zawsze (bez zmian).

## Czcionka bez polskich znaków: jak wejście jest sprawdzane

Czcionki F3 i F5 (`core/fonts/fonts_gen.cpp`) mają tylko `A-Z`, cyfry i znaki. Wspólny zbiór obu czcionek, który dopuszczam: `A-Z 0-9`, spacja i `! $ % & ' ( ) + , - . / :`. Znak spoza zbioru rysuje się jako spacja (jak `core/text.h`), więc wejście trzeba oczyścić, zanim trafi na ekran. Zasady normalizacji (jedna tabela, ta sama w telefonie i w rdzeniu):

1. **Transliteracja:** `ą ć ę ł ń ó ś ź ż` (i wielkie) na `A C E L N O S Z Z`, także `ä ö ü ß é è à ç ñ š č ž ě ů æ` itd. (pełna lista w `c5_c6_render.cpp`, funkcja `appendCodepoint`, i w `GRUPY` makiety). Cudzysłowy typograficzne na `'`, długie myślniki i znak minus (U+2013, U+2014, U+2212) na zwykły `-`, wielokropek na `...`, twarda spacja i tabulator na spację.
2. **Małe litery na duże.** 3. **Pominięcie** znaków spoza zbioru (np. `? = # @ _ * " ; < > [ ] { }` i emoji). Pominięcie jest głośne: strona pokazuje "Tych znaków tablica nie ma i je pomijam: ? #" i podgląd "Na tablicy: ...". `?` jest w F3, ale nie w F5, dlatego go nie ma; dodanie glifu do F5 to zmiana czcionki (poza zakresem).
4. **Białe znaki:** ciągi spacji zwinięte w jedną, brzegi obcięte. 5. **Limit 40 znaków liczony po normalizacji** (nie przed): ogonki nie zjadają limitu. Nadmiar jest obcinany z komunikatem "Za długo: tablica pokaże pierwsze 40 znaków".
6. **Kto normalizuje.** Telefon normalizuje przy wpisywaniu (żeby pokazać "Na tablicy: ..."), ale **źródłem prawdy jest tablica**: polecenie niesie już tekst ASCII (adres polecenia ma bufor 200 B, a ogonek w adresie to 6 B, więc surowe UTF-8 by się nie zmieściło), rdzeń normalizuje go jeszcze raz (operacja idempotentna) i odrzuca (400) wszystko, co po normalizacji różni się od przysłanego albo ma więcej niż 40 znaków. Wspólne wektory testowe (plik `tests/vectors/napis_translit.tsv`: wejście, oczekiwane wyjście) czytają test C++ i test JS, więc tabele nie rozjadą się (tak samo jak tabela wyboru ekranów w `tests/pilot_js`).
Przykład: wejście `Zażółć gęślą jaźń: ŁÓDŹ? #1 „cytat”` daje `ZAZOLC GESLA JAZN: LODZ 1 'CYTAT'` (`pilot_napis_translit.png`).

## Czy da się użyć istniejącego renderera do zrzutu prawdziwym kodem

Tak i tak zrobiono: `drawText`, `textWidth`, `kF3`, `kF5` i cały ekran Notowania (`renderScreen`) z rdzenia, kompilowane tym samym kompilatorem co testy. Obrazy w `docs/img/c5_*.png` są więc prawdziwym wyglądem czcionek i tła, a układ napisu (wyśrodkowanie, zawijanie, skale) to kod narzędzia `c5_c6_render.cpp`, który po akceptacji przenosi się do rdzenia (`core/screens/text_screen.{h,cpp}`) bez zmian wyglądu. Test złoty (golden) powstanie przy kodzie, z tych samych funkcji.

## Architektura i pamięć

| Element | Gdzie | Rozmiar |
|---|---|---|
| Napis | RAM: stały obiekt w `Remote`/ustawieniach (tekst 41 B z zerem, kolor 1 B, długość) | ok. 45 B |
| Odliczania x3 | RAM: nazwa 17 B, data (dni od 1.01.1970, `uint16`) 2 B, kolor, flaga "w pasku" | ok. 3 x 22 = 66 B |
| Stan pokazywania (pasek na X min, koniec) | RAM, jak inne nadpisania pilota | kilkanaście bajtów |
| Zapis trwały | NVS: klucz `napis` (wersja, kolor, długość, tekst, CRC16: ok. 46 B) i klucz `odlicz` (wersja, 3 wpisy, CRC16: ok. 70 B) | 116 B, razem ok. 6 wpisów NVS po 32 B |
| **Nowe bufory w PSRAM** | **żadne.** Ekran rysuje wprost do bufora klatki; linie zawinięte liczy na stosie (najwyżej 5 wskaźników i długości) | 0 |
| **Koszt pamięci wewnętrznej** | stały stan ok. 110 B, bez alokacji w pętli i w poleceniach | **ok. 0** |

Reguła Pilota 2.0 zostaje: **pokazywanie napisu na pasku i pełnego ekranu jest nadpisaniem w RAM** (po restarcie wraca plan, automatyczny powrót po X; pełny ekran zachowuje się jak każdy wybór z `docs/17`). Trwałe są tylko dane (tekst i odliczania), żeby po restarcie nie trzeba było ich wpisywać. Tablica działa w pełni sama: odliczania w pasku nie wymagają telefonu, a po dniu docelowym znikają bez udziału strony.

Rdzeń: nowy ekran `Screen::kText` w `core/scheduler.h` (poza planem domyślnym, jak Rysowanie), nowy wiersz tabeli `core/screen_choice` na końcu (`inne.napis`, `ChoiceNeed::kNothing`, `programmed=true`; numery starych wierszy bez zmian), `core/screens/text_screen.*`, normalizacja w `core/text_input.*`, odliczanie dni w `core/countdown.*` (używa `daysFromCivil` i `toWarsaw` z `core/civil_time`, więc zmiana czasu nie przesuwa dni). Pozycja paska: mała zmiana w `core/screens/day_screen.cpp` (wstawienie odliczań przed pierwszą pozycją obiegu i tryb "napis zamiast paska").

## Protokół (małe polecenia, bez treści zapytania)

Jak dziś `POST /api/polecenie?c=...` (parametry w adresie, bufor 200 B). Nowy parametr tekstowy `t` (zakodowany adres, najwyżej 120 B po zakodowaniu).

| Polecenie | Parametry | Skutek |
|---|---|---|
| `napis` | `t` tekst ASCII, `kol` 0-3 | zapis napisu (NVS), nic nie pokazuje; 400 przy znaku spoza zbioru lub ponad 40 |
| `napispasek` | `min` 15, 60, 180, 1440 | napis zastępuje pasek na czas, potem wraca pasek |
| `napiskasuj` | | kasuje napis (NVS) i kończy pokazywanie |
| `odlicz` | `n` 0-2, `t` nazwa, `d` data RRRRMMDD, `kol`, `pasek` 0/1 | zapis odliczania; 400 gdy data w przeszłości, dalej niż 9999 dni albo nazwa pusta po normalizacji |
| `odliczkasuj` | `n` | usuwa odliczanie |
| `wybor` (istniejące) | wiersz `inne.napis`, `min` | pełny ekran na stałe albo na czas |

Odpowiedź jak dziś (`{"ok":true}` albo kod błędu z tekstem po polsku). Parsowanie bez wyjątków i bez alokacji (bufory na stosie).

## Wpływ na `/api/stan` (limit 20 KB, zapas co najmniej 2 KB)

Dochodzi pole `napis`: tekst (do 40 B), kolor, czy pokazywany i do kiedy, oraz `odl`: lista do 3 wpisów (nazwa, dni, kolor, pasek): razem najwyżej **ok. 250 B** w najgorszym przypadku (40 + 3 x 45 B z cudzysłowami). Wraz z C6 i C2 (`docs/21`, `docs/22`) najgorszy przypadek rośnie łącznie o ok. 1 KB. **Test (przy kodzie):** `tests/test_wybor.cpp` buduje najgorszy możliwy stan i ma pilnować zapasu co najmniej **2048 B** w buforze 20 480 B (dziś pilnuje 1 KB); do tego asercja, że pola C5 zajmują najwyżej 300 B. Aktualnego rozmiaru najgorszego stanu w tej pracy **nie mierzyłem** (testów nie uruchamiałem).

## Testy (do napisania przy kodzie)

1. `tests/test_napis.cpp`: normalizacja (wektory z `napis_translit.tsv`: ogonki, wielkie i małe litery, znaki pomijane, spacje, limit 40, idempotencja, brak wyjścia poza zbiór), zawijanie (skala 2 i 1, długie słowo, 40 znaków, brak wyjścia poza 128 diod), odliczanie (granice miesięcy i lat, zmiana czasu 29.03 i 25.10, dzień docelowy DZIS, dzień po: odliczanie znika, 1 DZIEN, powyżej 999), polecenia (poprawne i błędne, zapis i odczyt NVS z CRC, uszkodzony blob daje brak napisu), ekran nie rysuje poza buforem.
2. **Test 500 poleceń netto 0** (jak `docs/18`, ten sam licznik `operator new`, próg PSRAM 2 KB): mieszanka `napis`, `napispasek`, `napiskasuj`, `odlicz`, `odliczkasuj`, błędnych wejść. Wymagane: netto 0 B, 0 alokacji małych (pamięć wewnętrzna) w pętli, żywe alokacje bez zmian.
3. Golden: nowe wzorce ekranu napisu (stałe czasy, 6 przypadków jak w `c5_parytet.mjs`) i odliczania; istniejące wzorce bez zmian poza paskiem z odliczaniem (pasek bez odliczań identyczny co do diody: osobny test).
4. `tests/pilot_js`: ta sama tabela transliteracji (wektory), budowa polecenia, 40 znaków, limit trzech odliczań, wykrycie daty w przeszłości.
5. Sprzęt (nie komputer): przewijany napis 40 znaków przez 10 minut bez migotania i bez wzrostu czasu klatki (Diagnostyka), pamięć wewnętrzna przed i po 100 poleceniach: różnica 0 KB.

## Pytania do właściciela (z REKOMENDACJĄ, przyjęte w `docs/decyzje_bez_pytania.md`)

1. Jeden napis i trzy odliczania? **Rekomendacja: tak** (trzy mieszczą się w 66 B i dają urlop, urodziny, termin).
2. Pasek na czas: 15 min, 1 h, 3 h, 24 h, potem wraca pasek? **Tak.** Ekran pełnoekranowy: Na stałe, 15 min, 1 h, 3 h (jak kafle).
3. Cztery kolory (bursztyn domyślny, biały, błękit, żółty)? **Tak**, bez zielonego i czerwonego.
4. Limit 40 znaków liczony po zamianie ogonków? **Tak.**
5. Znaki spoza czcionki (`? = # @`) pomijane z komunikatem, a nie dopisywane do czcionki? **Tak** (zmiana czcionki poza zakresem).
6. Odliczanie z dokładnością do dnia, w dniu docelowym DZIS, dzień później samo znika? **Tak.**
7. Odliczania domyślnie także w pasku notowań? **Tak** (do wyłączenia przy każdym).
8. Pokazywanie napisu nadpisaniem w RAM (po restarcie plan), dane trwałe w NVS? **Tak**, zgodnie z regułą Pilota 2.0.

## Niesprawdzone

- Wszystko po stronie tablicy: nic nie zaprogramowano ani nie uruchomiono. Wygląd na prawdziwym panelu P5 (kontrast beżu `#b09a7a` obok bursztynu i błękitu, czytelność F5 w skali 2 z odległości, przewijanie 28 diod/s) nie oceniony; zrzuty to podgląd rdzenia na ekranie komputera.
- Czas klatki ekranu napisu i pasek z dodaną pozycją (pasek liczony od nowa co klatkę): nie mierzony.
- Makieta oglądana w Edge (headless, ramka 390 px); iPhone z Safari (dotyk, `type=date`, klawiatura, `autocapitalize`) niesprawdzony.
- Rozmiar najgorszego stanu `/api/stan` po dodaniu pól: tylko ocena (powyżej).
- Zbiór transliteracji jest rozsądny, nie wyczerpujący (np. `ý ÿ Ř ř Đ` są pomijane); lista do uzupełnienia przy kodzie według potrzeb.
