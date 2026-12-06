# Heat mapy (nowy ekran, po Pilocie 2.0)

**Stan 5.12.2026: ekran heat map jest w rdzeniu (`Screen::kHeat`, `core/screens/heat_screen`) i w symulatorze, na prawdziwych danych zebranych jednorazowo (`mock/heatmapy.json`). Podgląd w /proby/ do akceptacji właściciela. Automat produkcyjny heatmapy.json i pobieranie przez tablicę jeszcze nie istnieją.**

## Format heatmapy.json (wersja 1)

Osobny plik, żeby `dane.json` został poniżej 20 KB. Układ kafelków (prostokąty w diodach ekranu) liczy automat
(`pipeline/heat.py: plansza_do_pliku`), tablica rysuje prostokąty, kolory zmian i podpisy.
`{"wersja":1,"wygenerowano_utc":"...","plansze":[{"nazwa":"S&P500","dom":"M7 32%","kursy_utc":"...","szara_od_utc":"...","k":[[x,y,w,h,zmiana_w_dziesiatych_procenta,"ALIAS"],...]}]}`
`kursy_utc`: czas najstarszego kursu narysowanych kafelków (napis "KURSY Z PT 04.12 22:00", czas warszawski). `szara_od_utc`: od tej chwili
napis kursów jest ciepły szary zamiast białego (reguła świeżości, `pipeline/swiezosc.py`); brak pola: zawsze biały. Rotacja plansz co
`kHeatBoardMs` = 15 s (moja propozycja, do zmiany); w symulatorze plansza do wyboru. Ekran jest na liście pilota tylko przy `Settings::heatEnabled`
(domyślnie wyłączone) i poza planem doby. Rozmiar `mock/heatmapy.json`: 9,4 KB (4 plansze, 410 kafelków). Wzorzec klatek: `docs/img/heat_rdzen_N.png`
(`tests/test_heat.cpp` zapisuje `build/heat_N.ppm`, `tools/podglad/ppm_na_png.py` robi obraz z diodami, `tools/podglad/heat_plik.py` buduje plik z `build/heat_dane.json`).

Specyfikacja właściciela (5.12.2026, makieta `heatmapy4.png`): cztery plansze w rotacji (S&P 500 z "M7 xx%", WIG z "WIG20 xx%", STOXX 600 bez dominującej grupy, KRYPTO z "BTC xx%"), układ: nazwa F5 #5ab4ff, dominacja F3 #ffb000, zegar HH:MM F5 #5ab4ff z :SS F3 #3a7fc0 (y 0), linia "KURSY Z PT 04.12 22:00" i data "SO 05.12" w beżu #b09a7a (y 8), treemap x 0-110, y 14-63 z czarną linią 1 diody między kafelkami, skala x 124-127 z opisami +10, 0, -10 (F3). Skala kolorów symetryczna do +-10%: dokładnie 0,0 ciemny fiolet #3c3048, do +-0,3% przygaszony granat #34465e albo bordo #763e3e, ok. +-1,5% pastelowy błękit albo róż, ok. +-4% nasycony niebieski albo czerwony, +-10% i więcej ciemny granat albo ciemna czerwień. Etykiety: czarne na pastelach, białe na ciemnych; dwie linie (nazwa F5 i zmiana F3) gdy kafelek mieści tekst z 1 diodą marginesu i ma co najmniej 13 wierszy, jedna linia od 7 wierszy, krótszy alias, mniejsze bez napisu.

## Automat heatmapy.json (6.12.2026, etap A: pipeline i makiety, na GitHubie nieuruchomiony)

`pipeline/heatmapy.py` (`python -m pipeline.heatmapy --stan build/heatmapy`, też `python -m pipeline --heatmapy`), testy na zmyślonym świecie
`pipeline/testy/test_heatmapy.py` (bez sieci). Jedno pobranie na dobę po sesji USA (cykl od 22:30 czasu warszawskiego, ponowienia co 30 minut,
najwyżej 8 prób na cykl, ponowienie pobiera tylko plansze, których jeszcze nie ma). Plik i pamięć (`heatmapy_stan.json`: numer cyklu, próby) leżą
TYLKO w prywatnym repo, gałąź `heatmapy` (`tools/prywatne_heat.py`, wzór `prywatne_spolki.py`); workflow `.github/workflows/heatmapy.yml` ma na razie
tylko ręczny start (bez budzika) i nie był uruchamiany. Publicznie wolno tylko przykład zmyślony: `pipeline/testy/heatmapy/przyklad_zmyslony.json`
(`"mock":true`, odświeża go `python -m pipeline.testy.swiat_heat PLIK`) i `docs/img/heat_przyklad_*.png`.

Źródła: S&P 500 i STOXX 600: Yahoo chart v8 (jedno zapytanie na spółkę, `range=5d`, odstęp 0,3 s, odmowa 403/429 przerywa pobieranie i niczego nie
obchodzi); WIG: archiwum notowań GPW (jedno zapytanie, po ISIN, zmiana z kolumny GPW) tam, gdzie skład ma ISIN (dziś WIG20), reszta Yahoo `.WA`; krypto:
CoinGecko `/coins/markets` i `/global` (publiczne, bez klucza). Czas kursu jest prawdziwy (`regularMarketTime` Yahoo, zamknięcie sesji GPW z
kalendarza, `last_updated` CoinGecko); `kursy_utc` to czas najstarszego narysowanego kafelka, `szara_od_utc` z `swiezosc.pasek` (akcje) albo
`kursy_utc` + 26 h (krypto, moja propozycja). Pozycja z kursem starszym o ponad 4 dni od najnowszego na planszy, ze zmianą ponad 60% (split) albo bez
ceny nie jest rysowana; plansza z mniej niż 80% wycenionych pozycji nie jest zapisywana (zostaje poprzednia z pliku, dziennik to widzi).

Kapitalizacje (rozmiar kafelka): `pipeline/dane_ref/heat_sklad.json` (skład i kapitalizacje odniesienia z 4.12.2026, odświeżane ręcznie raz na kwartal
`tools/podglad/zbuduj_sklad_heat.py`); żywa kapitalizacja = `kap_ref * kurs / kurs_ref`, MAG 7 z liczby akcji w `m7_akcje.yaml`. Bez kursów walut: dla spółek
STOXX spoza strefy euro to przybliżenie. Udział grupy ("M7 32%") liczony względem żywych kapitalizacji planszy i odniesienia reszty listy.

Format: bez zmian względem wersji 1, rdzeń (`parseHeatBoards`) czyta plik bez poprawek (test `heat_czyta_przyklad_z_automatu_i_rysuje_kazda_plansze`).
Jedyna różnica: kafelek, na którym rdzeń i tak nie narysuje napisu (widoczne mniej niż 7 wierszy albo 4 kolumny), ma pusty skrót `""`; obraz identyczny
co do diody (sprawdzone na prawdziwym pliku), plik o ok. 1,2 KB mniejszy. Makiety z rdzenia: `python tools/podglad/heat_makieta_rdzen.py PLIK KATALOG [--przyklad]`
(`tools/podglad/heat_render.cpp` rysuje `renderScreen(kHeat)`).

Rozmiar prawdziwego pliku: 7,6 KB (170 + 65 + 131 + 14 kafelków; S&P ograniczony do 170 kafelków, `kafelki` w składzie). Pamięć `parseHeatBoards` (pomiar na komputerze,
licznik `operator new`, bez tekstu pliku): trwale 12,2 KB, szczyt 14,0 KB; `HeatTile` 18 B, a wektory rosną podwajaniem (256+128+256+16 miejsc zamiast 380
kafelków). Rezerwacja dokładnej liczby kafelków w rdzeniu zeszłaby do ok. 7 KB trwale (nie zrobione: etap A nie rusza rdzenia). Do tego tekst pliku 7,6 KB.

## Co jest w repo

- `pipeline/heat.py`: układ treemap (squarify, kafelki szersze niż wysokie: `ROZCIAGNIECIE`) i skala kolorów. Docelowo liczy to automat i zapisuje do `dane.json` (kilka KB), tablica tylko rysuje.
- `tools/podglad/heat_makieta.py` i `makieta_heat.js`: makieta z czcionkami rdzenia (F5, F3), obraz z diodami `docs/img/heat_makieta.png`. Dane z `build/heat_dane.json` (zebrane jednorazowo, poza repo).
- Znak `&` w F5 i F3 (potrzebny w "S&P500"): w makiecie dopisany w `makieta_heat.js`, do dodania w czcionkach rdzenia przy kodzie tablicy.

## Dane użyte w makiecie (zebrane 5.12.2026, soboty: giełdy zamknięte, kursy z piątku 4.12)

| Plansza | Spółek na planszy | Kursy | Kapitalizacje | Najstarszy kurs narysowanych kafelków |
|---|---|---|---|---|
| S&P 500 | 200 największych z 500 | Yahoo (v8 chart) | Nasdaq.com screener, skład z Wikipedii | PT 04.12 22:00 |
| WIG | 65 z 80 największych | Yahoo | companiesmarketcap.com (przeliczone na PLN) | PT 04.12 16:37 |
| STOXX 600 | 131 | Yahoo | companiesmarketcap.com (przeliczone na EUR) | PT 04.12 16:25 |
| KRYPTO | 14 z top 20 | CoinGecko | CoinGecko | SO 05.12 09:11 (zmiana 24 h, nie od zamknięcia sesji) |

Ograniczenia, o których trzeba wiedzieć:
- Skład WIG i STOXX 600 to przybliżenie (80 największych spółek GPW i 131 największych europejskich); oficjalnych list bez rejestracji nie ma. "WIG20 76%" liczone względem tych 80 spółek, "M7 32%" względem pełnej kapitalizacji 500 spółek (nie wag indeksu).
- Yahoo `v7/quote` (kapitalizacje) wymaga ciasteczka i crumb: nie obchodzone. Dla produkcji trzeba wybrać legalne źródło kapitalizacji (rozstrzyga właściciel, razem z warunkami użycia danych).
- W krypto makieta pomija stablecoiny (USDT, USDC, USDS, USDE, DAI) i token Figure Heloc: zajmowałyby duże kafelki bez zmiany ceny. Do decyzji właściciela.
- Pokrycie napisów kafelków powyżej 2% pola: S&P 2 bez napisu (LLY, BRK), WIG 1, STOXX 7 (NOVN, AZN, HSBA, SHEL, LOR, NESN, SAP), KRYPTO 0. STOXX ma wiele kafelków podobnej wielkości, więc cel "każdy kafelek powyżej 2% z napisem" nie jest tam osiągalny bez dwuliterowych skrótów albo zmniejszenia liczby kafelków.
- Układ w makiecie jest liczony od zera przy każdym uruchomieniu; stabilność układu między dniami (histereza albo stała kolejność) jest do zaprojektowania przy kodzie.
