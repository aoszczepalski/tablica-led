# Heat mapy (nowy ekran, po Pilocie 2.0)

**Stan 5.12.2026: makieta czterech plansz z prawdziwymi danymi do akceptacji właściciela. Kodu tablicy jeszcze nie ma.**

Specyfikacja właściciela (5.12.2026, makieta `heatmapy4.png`): cztery plansze w rotacji (S&P 500 z "M7 xx%", WIG z "WIG20 xx%", STOXX 600 bez dominującej grupy, KRYPTO z "BTC xx%"), układ: nazwa F5 #5ab4ff, dominacja F3 #ffb000, zegar HH:MM F5 #5ab4ff z :SS F3 #3a7fc0 (y 0), linia "KURSY Z PT 04.12 22:00" i data "SO 05.12" w beżu #b09a7a (y 8), treemap x 0-110, y 14-63 z czarną linią 1 diody między kafelkami, skala x 124-127 z opisami +10, 0, -10 (F3). Skala kolorów symetryczna do +-10%: dokładnie 0,0 ciemny fiolet #3c3048, do +-0,3% przygaszony granat #34465e albo bordo #763e3e, ok. +-1,5% pastelowy błękit albo róż, ok. +-4% nasycony niebieski albo czerwony, +-10% i więcej ciemny granat albo ciemna czerwień. Etykiety: czarne na pastelach, białe na ciemnych; dwie linie (nazwa F5 i zmiana F3) gdy kafelek mieści tekst z 1 diodą marginesu i ma co najmniej 13 wierszy, jedna linia od 7 wierszy, krótszy alias, mniejsze bez napisu.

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
