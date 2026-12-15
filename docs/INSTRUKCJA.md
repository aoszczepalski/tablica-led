# Instrukcja: pierwsze uruchomienie tablicy

Stan na 30.11.2026. Program kompiluje się i ma testy logiki na komputerze, ale **na prawdziwym sprzęcie nie był jeszcze uruchamiany**. Przy pierwszym uruchomieniu coś może wymagać poprawki: rób zdjęcia i przepisuj komunikaty.

## 0. Zanim zaczniesz

Po dostawie, przed łączeniem czegokolwiek, zrób zdjęcia i wyślij: napis na module płytki (ma być **N8R8**), gniazda USB płytki i napis wersji na nakładce (**Rev 2.2**).

Potrzebne: płytka ESP32-S3-DevKitC-1-N8R8, nakładka Seengreat Adapter (E), 4 panele, zasilacz 5 V 10 A z gniazdem DC, złącza Wago, oprawka z bezpiecznikiem 5 A, kabel micro-USB **do przesyłania danych**, ładowarka USB, komputer z Chrome albo Edge, telefon, watomierz do gniazdka (DPM).

Zasady, których nie łamiemy:
- Kable łączysz **przy wyjętej wtyczce** zasilacza i ładowarki.
- Czerwony to zawsze +5 V, czarny to masa (GND). Zamiana niszczy panele.
- Bezpiecznik 5 A jest w czerwonym przewodzie paneli. Nie zakładaj większego.
- Gniazdo DC na nakładce Seengreat zostaje **puste**.
- Płytka dostaje zasilanie tylko z jednego kabla USB naraz. Niczego nie podłączaj do pinu 5V.
- Na nakładce ma być napis wersji **V2.x (Rev 2.2)**. Jeśli widzisz V1.x, nie podłączaj: ma inne piny i program nie zadziała.

## 1. Okablowanie

Pełny schemat: `02_sprzet.md`. Po kolei:

1. Wepnij płytkę w nakładkę. Nakładka ma **dwie pary gniazd**: jedną dla ESP32-S3-DevKitC-1 (nasza płytka, na nakładce opis "ESP32-S3-DevKitC-1") i drugą dla starej ESP32-DevKitC. Płytka wchodzi **tylko w parę opisaną ESP32-S3-DevKitC-1**, druga zostaje pusta. Gniazda USB płytki mają być skierowane tak, jak pokazuje strzałka z napisem "Direction For ESP32 USB" na nakładce. Każdy pin ma wejść w swój otwór, bez przesunięcia o jeden rząd. Pól "LAT SET" na spodzie nakładki nie ruszaj (dotyczą starej płytki). Jeśli gniazda na nakładce nie są fabrycznie zamontowane (listwa 40-pin leży luzem), nie lutuj: zrób zdjęcie i napisz.
   - **Zasilanie nakładki (sprawdzone na schemacie Rev 2.2):** 5 V nakładki jest połączone z pinem 5V płytki. Płytka zasilana swoim kablem micro-USB (z komputera albo ładowarki) zasila przez ten pin logikę nakładki, a z wyjść paneli (VH-4P) napięcie nie wychodzi. Dlatego **wolno** podłączyć tylko jedno źródło: **kabel micro-USB do płytki**. **Nie wolno** jednocześnie podłączać niczego do gniazda DC, USB-C ani do wyjść VH-4P nakładki: powstałyby dwa źródła zasilania na tej samej szynie 5V. USB-C na nakładce służy wyłącznie do zasilania (nie ma w nim danych), więc nie nadaje się do wgrywania programu i ma zostać puste. Przy wgrywaniu programu przez gniazdo UART (albo USB) płytki panele mogą być odłączone od zasilacza albo włączone: nie ma to wpływu na nakładkę. Czerwona dioda na nakładce świeci wtedy słabo (przez rezystor 10 kΩ): to norma. Jeśli nie świeci wcale albo coś się grzeje, odłącz wszystko i napisz.
2. Zasilanie paneli: przewód z gniazda DC, czerwony do Wago 221-613 (3 otwory), z niego przez oprawkę bezpiecznika do Wago 221-615 (5 otworów, +5 V). Czarny z gniazda DC do drugiego Wago 221-615 (5 otworów, GND). Wago 221-613 i 221-615 to seria 6 mm²: odizoluj **12-14 mm** przewodu (miarka 13 mm jest na obudowie złącza), przewód wsuń do końca, dźwignię zamknij.
   - **Oprawka bezpiecznika** ma przewód zwinięty w pętlę: przetnij go w połowie, jeden koniec do Wago 221-613 (od gniazda DC), drugi do Wago +5 V.
   - **Bezpiecznik** to MINI niskoprofilowy (LP-MINI) 5 A. Sprawdź, czy dobrze siedzi w oprawce. Wyjmuj go szczypcami i tylko po odłączeniu zasilacza.
   - Gdyby gniazda DC z LedBIT zabrakło, w zestawie paneli jest zielona przejściówka: gniazdo DC na zaciski śrubowe. Wtyk zasilacza wchodzi w nią, a przewody idą pod śruby (czerwony +5 V, czarny GND).
3. Przewody zasilające paneli mają zaciśnięte końcówki, które pasują do Wago bez cięcia, więc nic nie odcinaj: czerwone do Wago +5 V, czarne do Wago GND, wtyczki do gniazd zasilania na panelach. Jeśli któraś końcówka mimo to nie wchodzi w Wago, odetnij ją i odizoluj 12-14 mm. Przed włączeniem sprawdź, że przy każdym panelu czerwony trafia na styk opisany +5V (albo VCC), a czarny na GND.
4. Taśmy z danymi, patrząc na tył paneli (na płytkach paneli są napisy IN/OUT albo strzałka kierunku):
   - wyjście nakładki (HUB75) do **IN** panelu nr 1,
   - OUT panelu 1 do IN panelu 2, OUT 2 do IN 3, OUT 3 do IN 4.
5. Układ patrząc **od przodu**: 1 lewy górny, 2 prawy górny, 3 prawy dolny, 4 lewy dolny; dolny rząd obrócony o 180° (do góry nogami), wtedy taśmy 30 cm sięgają. Jeśli ułożysz inaczej, nic nie szkodzi: program testowy pozwala to dopasować.
6. Na pierwszy raz możesz podłączyć tylko panel nr 1: zobaczysz na nim jedynkę.

## 2. Wgranie programu testowego (z przeglądarki)

0. **Sterownik (raz, Windows):** wgrywamy przez gniazdo opisane **UART** (układ CP2102N). Windows nie ma do niego sterownika: pobierz **CP210x Universal Windows Driver** ze strony silabs.com (Silicon Labs), zainstaluj i podłącz płytkę. W Menedżerze urządzeń w "Porty (COM i LPT)" pojawi się **Silicon Labs CP210x USB to UART Bridge (COMx)**. Natywne gniazdo opisane USB też działa (bez sterownika, w Windows jako "Urządzenie szeregowe USB"), ale dziennik programu idzie tylko przez UART, więc używamy UART. Wtyczkę micro-USB wciśnij **do końca**: przy słabym styku płytka się nie zgłasza.
1. Odłącz ładowarkę. Podłącz płytkę kablem micro-USB do komputera, do gniazda opisanego **UART**.
2. Otwórz w Chrome albo Edge: https://aoszczepalski.github.io/tablica-led/instalator/
3. Przy "1. Test paneli" kliknij **Wgraj test paneli**, wybierz port **"Silicon Labs CP210x USB to UART Bridge"** i potwierdź. Przy pierwszym wgraniu możesz zgodzić się na kasowanie pamięci.
4. Po wgraniu naciśnij na płytce **RESET**.
5. Dwie rzeczy, o których łatwo zapomnieć (sprawdzone 2.12.2026): **zasilacz paneli ma być wyłączony na czas wgrywania** (włączony daje na panelach śmieci, watomierz ok. 20,6 W), a **po wgraniu zamknij kartę instalatora**, bo trzyma port i płytka nie startuje.

Zasilanie paneli włączaj dopiero, gdy płytka ma już swoje zasilanie.

## 3. Test paneli

Włącz zasilacz paneli (płytka może zostać zasilana z komputera). Przycisk **BOOT** na płytce: krótko to następna strona, przytrzymany ok. 2 sekundy to zmiana na tej stronie. Zmiany zapisują się i korzysta z nich program tablicy.

| Strona | Co ma być widać | Co robić |
|---|---|---|
| 1. Numery | na panelach duże 1, 2, 3, 4 ze strzałką "GORA" | zapisz, który numer jest gdzie (patrząc od przodu) i czy stoi prosto |
| 2. Układ | napisy LG (lewy górny), PG, LD, PD w rogach, ciągłe linie przez środek | przytrzymuj BOOT, aż każdy napis będzie w swoim rogu i nic nie będzie do góry nogami (8 gotowych układów) |
| 3. Kolory | czerwony pasek z napisem CZERWONY, zielony ZIELONY, niebieski NIEBIESKI | przytrzymuj BOOT, aż kolory się zgodzą |
| 4. Sterownik | nazwa sterownika i równa kratka na dole | jeśli obraz jest pusty, przesunięty, powielony albo miga, przytrzymaj BOOT (płytka uruchomi się ponownie z następnym wariantem); jest ich 6, pierwszy (FM6126A 16 MHZ) działa na naszych panelach, sprawdzone na jednym |
| 5. Czarny | prawie nic (jedna ciemna kropka) | pomiar watomierzem, punkt 4 |
| 6. Szary | cała tablica równo szara | pomiar watomierzem, punkt 4 |

Zacznij od strony 4, jeśli na stronie 1 w ogóle nic nie widać albo są śmieci. Jeśli żaden gotowy układ nie pasuje, zapisz numery z punktu 1 i ustaw je ręcznie w ustawieniach tablicy ("własny").

## 4. Pomiar prądu i kalibracja

1. Wyłącz zasilacz paneli i odłącz płytkę od komputera. Włóż **watomierz** do gniazdka, a zasilacz paneli do watomierza. Płytkę zasil ładowarką z **innego** gniazdka (nie przez watomierz): mierzymy tylko panele.
2. Włącz zasilacz paneli, przejdź na stronę 5 (czarny; po starcie to cztery krótkie naciśnięcia BOOT od strony 1), odczekaj minutę i zapisz waty.
3. Strona 6 (szary), po minucie zapisz waty.
4. Spodziewane rzędy wielkości (szacunek, nie pomiar): czarny kilka watów, szary kilkanaście. **Jeśli szary pokazuje więcej niż 25 W, wyłącz zasilacz** i napisz.
5. Wpisz obie liczby w ustawieniach tablicy (punkt 6) i w symulatorze: w obu miejscach pola nazywają się "Watomierz: czarny ekran" i "Watomierz: szary wzór". Program przeliczy z nich model prądu (przyjmuje sprawność zasilacza 90%, co daje raczej za duży prąd niż za mały) i ogranicznik 3,5 A będzie liczył dokładniej.
   **Pomiar potwierdzony na sprzęcie (2.12.2026, 4 panele, płytka z laptopa):** czarny 5,1-5,2 W (wpisać 5,15), szary 11,4 W. Z tego `calibratedPower` daje spoczynek 0,93 A i 11,5 A przy pełnej bieli (model domyślny: 0,8 i 16 A). Wpisz więc w ustawieniach tablicy **5,15 i 11,4**.
6. Po godzinie pracy dotknij zasilacza, złączy Wago i tyłu paneli: mają być co najwyżej ciepłe. Gorące złącze to zły styk: wyłącz i popraw.

## 5. Wgranie programu tablicy

1. Płytka znów w komputerze (gniazdo UART). Na stronie instalatora kliknij **Wgraj tablicę**.
2. **Nie zaznaczaj kasowania pamięci** ("Erase device"), inaczej zniknie układ paneli z testu.
3. Po wgraniu naciśnij RESET, odłącz od komputera i zasil płytkę ładowarką.
4. **Na czas wgrywania programu wyłącz zasilacz paneli** (wtyczka zasilacza wyjęta). Włączony zasilacz podczas wgrywania daje na panelach śmieci (pobór z watomierza ok. 20,6 W) i niczego nie przyspiesza. Włącz go dopiero po restarcie płytki.
5. **Po wgraniu zamknij kartę instalatora** w przeglądarce. Otwarta karta dalej trzyma port szeregowy i płytka nie startuje (sprawdzone 2.12.2026: ekran USTAWIENIA pojawił się dopiero po zamknięciu karty). Wgrywasz drugi raz: otwórz instalator od nowa.

## 6. WiFi i token (portal na telefonie)

Przy pierwszym uruchomieniu tablica pokazuje **USTAWIENIA**: nazwę swojej sieci (`TABLICA-....`) i 8 cyfr hasła.

1. W telefonie połącz się z tą siecią WiFi, wpisując hasło z tablicy. Telefon może ostrzec, że sieć nie ma internetu: zostań w niej.
2. Strona ustawień powinna otworzyć się sama; jeśli nie, wpisz w przeglądarce `192.168.4.1`.
3. Wpisz:
   - zaznaczone **Zmień sieć**, nazwę i hasło domowego WiFi (**2,4 GHz**; tablica nie widzi sieci 5 GHz),
   - zaznaczone **Zmień token** i **token** `tablica odczyt` (wklej z menedżera haseł; nie przepisuj go nigdzie indziej),
   - ewentualnie waty z punktu 4 i własny układ paneli.
4. Naciśnij **Zapisz i uruchom ponownie**.

Jasność na start jest niska (dzień 20%, noc 8%). Podnieś ją w tym samym miejscu dopiero po sprawdzeniu temperatur i prądu.

**Wchodzisz w ustawienia tylko po to, żeby dodać token albo zmienić jasność? Nie ruszaj pól WiFi i nie zaznaczaj "Zmień sieć".** Strona pokazuje obecną nazwę sieci tekstem, a nazwę i hasło sieci zmienia dopiero po zaznaczeniu "Zmień sieć" (token po zaznaczeniu "Zmień token"). Gdyby przeglądarka albo menedżer haseł wypełnił pola sam, tablica je pominie i napisze o tym na stronie potwierdzenia. Strona potwierdzenia wypisuje, co się zmieniło: sieć, hasło, token (zmienione albo bez zmian); haseł ani tokenu nie pokazuje.

**Zmiana sieci NIE jest cofana (od 6.12.2026):** tablica zapisuje sieć i hasło tak, jak je wpisano, i niczego nie wycofuje samoczynnie, bo druga sieć bywa wpisana z wyprzedzeniem, poza zasięgiem, a cofanie by ją skasowało. Gdy po zapisie tablica się nie łączy, w portalu i w Diagnostyce pilota przy każdej sieci jest napisane, co się stało przy ostatniej próbie (patrz niżej "Jak sprawdzić"), i można poprawić dane w ustawieniach (BOOT 3 s). Pierwsza i druga sieć są zawsze próbowane obie.

Wejście w ustawienia później: **przytrzymaj BOOT 3 sekundy**, puść, gdy pojawi się napis. Wyjście bez zapisu: krótko BOOT (albo 10 minut bezczynności).

### Druga sieć WiFi z wyprzedzeniem (przeprowadzka 1.01.2027)

Nowe WiFi możesz wpisać do tablicy zawczasu, jeszcze w starym mieszkaniu. Nic nie trzeba potem robić: gdy tablica nie zobaczy starej sieci, sama połączy się z nową. Nic się przy tym nie kasuje, a hasła nigdzie nie są pokazywane.

**Jak dodać drugą sieć (krok po kroku):**

1. Przytrzymaj **BOOT 3 sekundy**, puść, gdy pojawi się napis USTAWIENIA. Połącz telefon z siecią `TABLICA-....` (hasło z tablicy), strona ustawień otworzy się sama (albo `192.168.4.1`).
2. Zjedź do sekcji **Druga sieć (z wyprzedzeniem)**. Zobaczysz tam "Druga sieć: nie zapisana" (a wyżej nazwę pierwszej sieci).
3. Zaznacz **Zmień drugą sieć**, wpisz **nazwę** i **hasło** nowej sieci (2,4 GHz, hasło 8 do 64 znaków; sieć bez hasła: zaznacz "Druga sieć bez hasła"). Nie ruszaj pól pierwszej sieci.
4. Naciśnij **Zapisz i uruchom ponownie**. Strona potwierdzenia napisze "Druga sieć: zapisana jako ..." (nazwa tak, hasło nie).
5. Usunięcie drugiej sieci: ta sama sekcja, zaznacz **Usuń drugą sieć**.

**Jak to działa, po ludzku:** tablica próbuje najpierw tej sieci, z którą połączyła się ostatnio, a jeśli jej nie widzi (przez 15 sekund), próbuje drugiej. Gdy stara sieć zniknie na dobre, tablica zostaje przy nowej, także po restarcie. Gdy obie sieci działają, nie skacze między nimi. Do pierwszej wróci dopiero wtedy, gdy druga przestanie działać, albo (przy ponownym łączeniu, np. po zerwaniu) najwyżej raz na 6 godzin sprawdzi, czy pierwsza wróciła. Gdy nie ma żadnej z sieci, tablica ponawia próby jak dotąd (po 2, 5, 10 minut, potem co zwykły odstęp) i czeka, aż któraś się pojawi; po jej pojawieniu się łączy się sama.

**Jak sprawdzić, że działa:**

- Wejdź na stronę pilota (`http://tablica.local`), sekcja **Diagnostyka**, wiersz "WiFi: sieć 2 z 2 (nazwa), ostatnie przełączenie GG:MM". Widać w nim, z którą siecią tablica jest połączona, i obie zapisane nazwy (haseł nie ma nigdzie).
- Przy obu sieciach (w Diagnostyce i na stronie ustawień pod nazwą sieci) jest napisany **wynik ostatniej próby połączenia od uruchomienia tablicy** (nie jest zapisywany w pamięci, po restarcie znów "jeszcze nie próbowano"): "połączono", "złe hasło" (kod ESP-IDF AUTH_FAIL), "złe hasło albo słaby sygnał" (uwierzytelnienie wygasło albo nie udał się uścisk dłoni: zwykle złe hasło, bywa słaby sygnał), "sieci nie widać" (NO_AP_FOUND, czyli zła nazwa, router wyłączony albo poza zasięgiem), "inny błąd (kod N)". Strona ustawień pokazuje ten wynik tylko od uruchomienia do restartu: wchodzisz w ustawienia (BOOT 3 s) tuż po starcie, więc zwykle jest tam "jeszcze nie próbowano", chyba że przed chwilą użyłeś w portalu przycisku aktualizacji przez WiFi (próbuje obu sieci). W codziennej pracy patrz do Diagnostyki w pilocie.
- Bezpieczna próba przed przeprowadzką (nie sprawdzone na sprzęcie): wpisz jako drugą sieć hotspot w telefonie (2,4 GHz), wyłącz na chwilę router starej sieci albo odsuń tablicę, i zobacz po kilku minutach, czy w Diagnostyce jest "sieć 2 z 2". Potem włącz router i usuń hotspot.
- Literówka w drugiej sieci wyjdzie dopiero w nowym miejscu (z domu nie da się jej sprawdzić inaczej niż hotspotem). Jeśli po przeprowadzce tablica nie łączy się, wejdź w ustawienia (BOOT 3 s) i popraw drugą sieć.

**Co zrobić przy przeprowadzce 1.01.2027:**

1. Przed wyjazdem wpisz nową sieć jako drugą (kroki wyżej) i sprawdź, że strona potwierdzenia ją pokazała.
2. Przewieź tablicę, podłącz. Nic więcej: po włączeniu w nowym miejscu stara sieć jest niewidoczna, więc po ok. 15 sekundach tablica połączy się z nową i pobierze dane.
3. Pilot: jeśli wchodzisz przez `http://tablica.local`, nic się nie zmienia (sparowanie zostaje). Jeśli wchodziłeś po adresie IP, nowa sieć da nowy adres: zobaczysz go na ekranie startowym, w ustawieniach ("Adres tablicy") albo w routerze, a telefon może poprosić o sparowanie PIN-em jeszcze raz (PIN pokazuje tablica).
4. Gdy już wszystko działa, możesz wejść w ustawienia i wpisać nową sieć jako pierwszą (Zmień sieć), a drugą usunąć. Nie jest to konieczne.

## 7. Zwykła praca

Po starcie: `LACZE Z WIFI`, `USTAWIAM CZAS`, potem ekrany. Po zaniku prądu tablica pokazuje ostatnie pobrane dane od razu, gdy ustawi zegar. Dane pobiera co 30 minut i włącza WiFi tylko na ten czas. Od 1.12 do 6.01 o każdej :00 i :30 w dzień zamiast mapy przez 2 minuty jest scena świąteczna z prawdziwym niebem. W południe to najjaśniejszy ekran: sprawdź po godzinie temperaturę, czy sanie i śnieg poruszają się płynnie i czy co 10 sekund obraz nie przycina.

Komunikaty z wykrzyknikiem jadą dolnym paskiem na ekranie dziennym.

| Co widać | Co to znaczy | Co zrobić |
|---|---|---|
| `LACZE Z WIFI` na zmianę z `BRAK WIFI: SPRAWDZ HASLO` | złe hasło, sieć 5 GHz albo słaby zasięg | BOOT 3 s, popraw; przenieś bliżej routera |
| `BRAK CZASU Z SIECI` | WiFi działa, ale zegar z internetu nie odpowiada | sprawdź internet; tablica sama ponowi |
| `! BRAK DOSTEPU (TOKEN), DANE Z ...` i żółte liczby | token wygasł, źle wklejony albo bez dostępu | `09_odswiezanie.md` (Odnowienie tokenu odczytu), potem wklej token w ustawieniach |
| `! BRAK DANYCH: SPRAWDZ TOKEN` | brak tokenu albo odrzucony, i brak zapisanych danych | wpisz token |
| `! DANE Z ..., BRAK POLACZENIA` | od ponad 3 godzin w dzień roboczy nie ma nowego pliku | sprawdź internet i `09_odswiezanie.md` (budzik) |

### Mandelbrot (ekran dla przyjemności)

BOOT 3 sekundy, na telefonie zaznacz "Pokazuj tylko Mandelbrota zamiast planu doby", wybierz paletę i zapisz. Odznacz, żeby wrócić do zwykłego planu. To dobry test sprzętu: sprawdź, czy zoom jest płynny, czy jasność nie pulsuje i po godzinie temperaturę zasilacza. Dziennik płytki co minutę podaje czas klatki w milisekundach (poniżej 125 to co najmniej 8 klatek na sekundę).

### Warszawa z samolotami (próba 5 minut)

1. BOOT 3 sekundy, na telefonie zaznacz "Włącz próby ekranu F8". Jeśli chcesz znacznik domu, wpisz szerokość i długość geograficzną (zostają tylko w pamięci tablicy). Zapisz.
2. BOOT 3 sekundy jeszcze raz i pod przyciskiem zapisu naciśnij **Pokaż F8 przez 5 minut**. Tablica uruchomi się ponownie, pokaże mapę z samolotami i po 5 minutach wróci do planu.
3. Sprawdź: czy samoloty pojawiają się w ciągu pół minuty, czy panele nie migają przy włączonym WiFi, czy to, co widać, zgadza się z mapą na adsb.fi, i jaki prąd pokazuje miernik.
4. Szara kropka w lewym dolnym rogu znaczy, że od pół minuty nie przyszły dane o samolotach. Przy kłopotach skopiuj dziennik płytki: linie `samoloty: ...` mówią, co odpowiada serwer i ile zostało pamięci.

### Pilot z telefonu (próba)

Pilot trzyma WiFi włączone cały czas, więc najpierw trzeba sprawdzić, czy nie szkodzi panelom. To test do zrobienia przy pierwszym uruchomieniu.

1. BOOT 3 sekundy, na telefonie zaznacz **Włącz pilota**, zapisz. Tablica uruchomi się ponownie.
2. Telefon w tej samej sieci domowej co tablica: otwórz `http://tablica.local` (gdyby nie działało: adres IP tablicy z routera, np. `http://192.168.1.45`). To zwykły adres bez kłódki, tak ma być.
3. Naciśnij **Pokaż PIN na tablicy**. Na tablicy pojawi się sześć cyfr (ważne 2 minuty). Wpisz je w telefonie i naciśnij **Połącz**. Po pięciu błędach jest minuta przerwy.
4. Sprawdź przyciski: wybór ekranu (na stałe i na 15 minut), F8 na 15 minut, jaśniej i ciemniej, wygaś i włącz, Wróć do planu doby, Test paneli 1 min (w Diagnostyce). Podgląd na telefonie odświeża się raz na sekundę. **Odśwież dane teraz** pokazuje, z której godziny są dane.
4a. **Sekcja Ekrany (pod podglądem):** jedna lista wszystkich ekranów w trzech grupach: Rynki (NOTOWANIA, WIG20, MAG 7, cztery HEAT, trzy KALENDARZ), Świat i niebo (MAPA ŚWIATA, KSIĘŻYC I NIEBO, UKŁAD SŁONECZNY, ŚWIĄTECZNY F5), Inne (WARSZAWA SAMOLOTY, MANDELBROT, RYSOWANIE). Dotknięcie kafla od razu pokazuje ekran na tablicy. Nad listą jest przełącznik **Na stałe | 15 min | 1 h | 3 h**. Na stałe: ekran zostaje, dopóki go nie zmienisz, także po wyłączeniu i włączeniu tablicy. Na czas: ekran pokaże się na wybrany czas, a potem tablica wraca do tego, co było (do ekranu wybranego na stałe, a gdy go nie ma, do planu doby); po wyłączeniu i włączeniu tablicy wybór na czas znika. Aktywny kafel ma niebieskie wypełnienie i napis AKTYWNY (jest tylko jeden). W trybie na czas kafel, do którego tablica wróci, ma napis WRÓCI TU, a nad listą jest pasek "Na tablicy: ... do GG:MM, potem wraca: ...". Zegary, ISS i Voyager nie są osobnymi ekranami: są na mapie, na niebie i w układzie słonecznym. Świąteczny F5 możesz wybrać o każdej porze roku, ale sam plan doby pokazuje go tylko od 1.12 do 6.01. **WARSZAWA SAMOLOTY (F8) działa tylko na czas** (15 min, 1 h albo 3 h): w trybie Na stałe kafel jest przyciemniony z dopiskiem "tylko na czas" i po dotknięciu pokazuje podpowiedź, bo stałe odpytywanie serwisu z samolotami jest poza zgodą. RYSOWANIE jest w budowie. Kafle, które teraz nie mogą działać, nie są na liście, tylko w zwiniętym bloku **Niedostępne (N)** na dole sekcji, z powodem w tym samym wierszu: "w budowie", "wyłączone w ustawieniach" (heat mapy są domyślnie wyłączone), "próby F8 wyłączone w ustawieniach", "brak danych" albo "czekam na dane z sieci". Gdy wybrany na stałe ekran straci dane albo zostanie wyłączony, tablica sama wraca do NOTOWAŃ, a pilot pokazuje czerwony komunikat z powodem. Jeden przycisk **Wróć do planu doby** (pod listą; ma pomarańczowe tło, gdy coś jest wybrane) kasuje wybory, pokaz i ręczne ustawienia jasności i wygaszenia. Pod nim jest **Pokaz wszystkich ekranów (po 20 s)**. Nie ma już przycisków Poprzedni, Następny i Próba F8 (5 minut): to samo robi lista. Uwaga: NOTOWANIA na stałe oznacza brak wyboru, czyli plan doby; na tablicy jest on domyślnie sam ekran Notowania. Sekcje poniżej Jasności (Maszyna czasu, Notowania: kraj i pasek, Pobór prądu i koszt, Ustawienia ekranów, Dane, Diagnostyka) są zwijane i na początku zwinięte; dotknij nagłówka, żeby rozwinąć. **Test paneli 1 min** (w Diagnostyce) pokazuje wzornik diod na minutę. **Na sprzęcie niesprawdzone** (wygląd na iPhonie z Safari, zachowanie po restarcie, F8 z pilota): sprawdź każdy kafel i każdy czas, wyłącz i włącz tablicę i zobacz, czy wybór na stałe wrócił, a na czas zniknął. Dopóki tablica nie pobiera heat map (nie ma tego jeszcze w programie tablicy), cztery kafle HEAT będą w bloku Niedostępne.
5. **Miganie paneli:** patrz na tablicę przez kilka minut przy pokazie z szybką animacją (Mandelbrot, dzień) i z telefonem odświeżającym podgląd. Panele nie mogą migać ani gasnąć. Jeśli migają, wyłącz pilota w ustawieniach i napisz.
6. **Godzina pracy:** zostaw tablicę na godzinę z włączonym pilotem. Potem w pilocie (sekcja Tablica) sprawdź najmniejszą wolną pamięć wewnętrzną: poniżej 40 KB napisz. Sprawdź też, czy pilot nadal odpowiada, i dotknij płytki: ma być co najwyżej ciepła. Prąd płytki z miernika w ładowarce zapisz.
7. **Diagnostyka:** sekcja na dole pilota pokazuje czas klatki, najmniejszą wolną pamięć wewnętrzną, siłę WiFi, czas od uruchomienia, powód ostatniego restartu oraz ostatni błąd pobierania danych i zapytań o samoloty. Po godzinie pracy przepisz mi te liczby. Restart z powodem "watchdog", "panic" albo "spadek napiecia" bez Twojego udziału to sygnał do zgłoszenia.
<!-- DIAGNOSTYKA:START (generuje tools/zasoby/diagnostyka_doc.js, nie edytować ręcznie) -->

   Wiersze Diagnostyki w kolejności na stronie:

   - Czas klatki (najdłuższa z ostatnich sekund)
   - Czas klatki per ekran od startu (średnia, najdłuższa, w tym wysłanie na panele)
   - Stos rysowania (loopTask) per ekran
   - Najmniejsza wolna pamięć wewnętrzna od startu
   - Największy wolny blok pamięci wewnętrznej
   - Pobrania danych od północy (czas Warszawy)
   - Pamięć wewnętrzna przy ostatnim pobraniu
   - Kwarantanna automatu danych (wartość odrzucona jako podejrzany skok, tablica pokazuje ostatnią dobrą)
   - Kontrola serii automatu danych
   - Kalendarz
   - Decyzje banków bez WYN po terminie
   - Pobieranie spolki.json
   - Pobieranie kalendarz.json
   - Pobieranie heatmapy.json
   - Spółki WIG20 i MAG 7 (serie zamrożone, brak danych)
   - Przyczyna ostatniego nieudanego pobrania danych (zostaje po udanych, godzina w wierszu niżej)
   - Adres tablicy
   - WiFi (znane sieci, wynik ostatniej próby)
   - Rozłączenia WiFi od startu
   - Serwer pilota
   - Wersja
   - Powrót do poprzedniej wersji po nieudanej aktualizacji
   - Światło w pokoju
   - Od uruchomienia
   - Powód ostatniego restartu
   - Ostatni błąd pobierania danych
   - Samoloty, ostatnie zapytanie
   - Samoloty, ostatni błąd
   - Tryb pamięci paneli
   - Pamięć wewnętrzna w punktach startu (wolne / największy blok / bloki zajęte / bloki wolne)
   - Pamięć wewnętrzna co 10 minut (najnowsza pierwsza; rosnące "bloki zajęte" to narastanie, rosnące "bloki wolne" to fragmentacja)
   - Zadania (rozmiar stosu, najmniejszy wolny zapas od startu; httpd to serwer pilota)
   - Pilot
   - Panele
   - Zacięcia klatki powyżej 1 s od startu
   - Pamięć po ostatnich pobraniach (5, najnowsze pierwsze; przy wycieku "wolne" maleje z każdym)
   - Dziennik awarii (10 ostatnich, najnowszy pierwszy)

<!-- DIAGNOSTYKA:KONIEC -->
7a. **Gdy pilot przestanie się otwierać:** wejdź po adresie IP (napis "IP ..." na ekranie przy starcie i na 6 s po starcie, albo w ustawieniach po BOOT 3 s: ostatni znany adres). Jeśli działa pod IP, a nie pod `tablica.local`, to zawiódł mDNS: przepisz mi z Diagnostyki wiersz o serwerze i mDNS. Tablica sama próbuje podnieść serwer i mDNS bez restartu. Ekran F5 pokazuje czerwony napis BRAK WIFI, gdy sieci nie ma.
8. Telefon zgubiony albo oddany? **Wyloguj wszystkie telefony** na dole pilota (każdy sparuje się potem od nowa).

Pilot działa tylko w sieci domowej: z internetu się do niego nie dostaniesz i tak ma być. Dane między telefonem a tablicą idą bez szyfrowania, więc nie włączaj pilota w sieci, do której mają dostęp obcy.

### Test pobierania danych z pilotem (Etap 6)

Na sprzęcie niesprawdzone (`docs/11_odpornosc.md`, punkt 5). Włącz pilota, odczekaj 2 minuty. W Diagnostyce przeczytaj:

1. **Przyczyna ostatniego nieudanego pobrania danych**: zostaje także po późniejszych udanych pobraniach (godzina błędu w wierszu "Ostatni błąd pobierania danych"); "brak od startu" oznacza, że od uruchomienia nie było błędu. W liście ostatnich pobrań "wynik: bez zmian (norma)" to odpowiedź 304, nie błąd. Jeśli jest tekst (kod HTTP, błąd TLS, brak WiFi), **przepisz go mi w całości**.
2. **Bufory TLS w PSRAM**: ma być "tak". Jeśli "nie", napisz mi to.
3. **Pamięć wewnętrzna przy ostatnim pobraniu** i **Alokacje bufory mbedTLS**: przepisz mi oba wiersze (pokazują, ile pamięci kosztuje połączenie i czy bufory TLS idą do PSRAM).
4. Po godzinie pracy: **najmniejsza wolna pamięć wewnętrzna od startu** (cel: co najmniej 40 KB) i **największy wolny blok** (cel: co najmniej 17 KB).
5. Domyślnie tablica używa już "6 bitów, podwójny bufor" (pomiar 3.12.2026: najmniej 36 KB). Jeśli po godzinie z włączonym F8 najmniej od startu jest poniżej 40 KB, napisz mi razem z wierszem "Wolny stos zadania pobierania"; kolejny krok to zmniejszenie stosów albo tryb z pojedynczym buforem (pole **Pamięć buforów paneli** w portalu). Porównanie obrazu 8 i 6 bitów: `docs/img/glebia_koloru_8_vs_6.png`.

## 8. Aktualizacja programu

- **Przez WiFi:** BOOT 3 s, na telefonie na dole strony **Pobierz i zainstaluj nowszą** (tablica łączy się wtedy z domowym WiFi). Telefon może na chwilę stracić sieć tablicy i nie dostać odpowiedzi: odczekaj 2 minuty, numer wersji pokazuje strona ustawień. Albo pobierz `tablica.ota.bin` ze strony instalatora i wyślij go przyciskiem **Wgraj plik**.
- **Zasady portalu (poprawka OTA, 6.12.2026, niesprawdzone na sprzęcie):** (1) Jeśli obecna wersja nie została jeszcze potwierdzona (pierwsze minuty po aktualizacji), portal odmawia zapisu, także przy **Wgraj plik**, i pisze dlaczego: zapis nadpisałby jedyną znaną dobrą kopię. Poczekaj kilka minut po starcie albo uruchom ponownie. (2) **Pobierz i zainstaluj nowszą** instaluje tylko wersję o większym numerze wydania. Taka sama lub starsza: "Masz najnowszą wersję" albo komunikat o starszej, bez zmian. (3) Powrót do starszej wersji tylko osobnym przyciskiem **Zainstaluj starszą wersję** z zaznaczonym polem potwierdzenia (domyślnie puste). **Wgraj plik** też wymaga zaznaczenia potwierdzenia, bo wersji pliku tablica nie zna. Program zbudowany lokalnie (bez numeru wydania) uznaje każde wydanie za nowsze.
- **Przez kabel:** instalator, **Wgraj tablicę**, bez kasowania pamięci.
- **Zabezpieczenie po aktualizacji przez WiFi (próba, niesprawdzona na sprzęcie):** nowa wersja jest uznana za dobrą dopiero po 5 minutach pracy, gdy panele rysują, a WiFi połączyło się z serwerem danych. **Do tego czasu nie restartuj tablicy** (nie wyciągaj zasilania, nie przytrzymuj BOOT): każdy restart przed potwierdzeniem przywraca poprzednią wersję, i jest to zamierzone. Po aktualizacji z kabla (instalator) zabezpieczenie nie działa. W pilocie, w sekcji Diagnostyka, widać numer wersji, partycję, czy wersja jest już potwierdzona (z odliczaniem) i czy kiedykolwiek był powrót do poprzedniej.
- **Test zabezpieczenia (Etap 6):**
  1. Włącz pilota (rozdział 7). Zaktualizuj przez WiFi. Po restarcie w Diagnostyce ma być "czeka na potwierdzenie". Odczekaj 5 minut: "potwierdzona". Zapisz numer wersji.
  2. Zaktualizuj jeszcze raz (gdy jest nowsza wersja albo wgraj ten sam plik **Wgraj plik**). Zaraz po restarcie, **przed upływem 5 minut**, wyciągnij zasilanie i włącz. Tablica ma wstać na poprzedniej wersji, a Diagnostyka pokazać "Powrót: był". Napisz mi, jaki numer wersji widzisz.
  3. Gdy po restarcie wersja jest nowa, ale tablica nie ma WiFi (router wyłączony), po 10 minutach Diagnostyka ma nadal pokazywać "czeka na potwierdzenie": tak ma być.

## 9. Gdy płytka się nie zgłasza

1. Wciśnij wtyczkę micro-USB do końca (słaby styk wyglądał jak brak płytki). Inny kabel: wiele kabli micro-USB tylko ładuje. Inne gniazdo w komputerze, bez przejściówek i hubów.
2. Przytrzymaj **BOOT**, naciśnij i puść **RESET**, puść BOOT. Płytka czeka teraz na wgrywanie: wybierz port jeszcze raz. Po wgraniu naciśnij RESET.
3. Sprawdź, czy jest zainstalowany sterownik CP210x od Silicon Labs i czy kabel jest w gnieździe **UART**, a nie USB.
4. Zamknij inne programy, które mogą trzymać port (np. terminal, Arduino IDE).
5. Nadal nic: napisz, co pokazuje Menedżer urządzeń po podłączeniu płytki.

## 10. Inne kłopoty

| Objaw | Co sprawdzić |
|---|---|
| Panele zupełnie ciemne | zasilacz w gniazdku, bezpiecznik, kierunek taśm (IN/OUT), strona 4 testu (sterownik) |
| Śmieci albo migotanie | sterownik w teście (warianty 10 MHz są wolniejsze i pewniejsze; pierwsze trzy mają krótszy czas z wyłączonym światłem, czyli minimalnie jaśniejszy obraz), dociśnięte taśmy |
| Jeden panel w złym kolorze albo przesunięty | jego taśma wejściowa; zamień taśmy miejscami, żeby sprawdzić |
| Kolory zamienione | strona 3 testu |
| Obraz miga, gdy tablica pobiera dane | napisz: da się obniżyć moc WiFi albo zegar paneli |
| Płytka restartuje się w kółko | ładowarka za słaba (min. 1 A), inny kabel; napisz, co pokazuje port szeregowy |

Dziennik płytki (115200 bodów) można obejrzeć w instalatorze po połączeniu z płytką ("Logs & console"). Nie ma w nim tokenu ani hasła WiFi. Hasło sieci ustawień jest w nim wypisane.

## 11. Czujnik światła (automatyczna jasność, opcjonalnie)

Na sprzęcie niesprawdzone. Czujnik jest opcjonalny: bez niego tablica działa według planu doby. Opis, wybór czujnika i liczby: `docs/12_obudowa_czujnik_zasilanie.md`. **Nic nie kupuj przed moją zgodą.** Do podłączenia potrzebne jest minimalne lutowanie czterech przewodów do płytki ESP32 (nakładka Seengreat nie wyprowadza wolnych pinów), więc najpierw zdecyduj, czy to akceptujesz.

1. Wyłącz zasilanie tablicy i wyciągnij USB.
2. Wyjmij płytkę ESP32 z nakładki. Do jej czterech pól przylutuj przewody od czujnika BH1750: **3V3** do VCC, **GND** do GND, **GPIO13** do SDA, **GPIO14** do SCL. Przy pinach płytki są podpisy GPIO13 i GPIO14, przylutuj do pól od strony góry płytki. Lutowanie krótko (2-3 s na pole), bez zwarć między sąsiednimi polami.
3. Na czujnik nałóż czarną koszulkę termokurczliwą, odsłoń tylko okienko od strony pokoju. Czujnik w ramie, w górnej listwie, okienkiem do przodu (otwór 3-4 mm w ramie), okienko nie może widzieć paneli.
4. Włóż płytkę z powrotem. Włącz zasilanie.
5. Telefon: portal ustawień (BOOT 3 s), zaznacz **Automatyczna jasność z czujnika światła**, zapisz.
6. W pilocie, w Diagnostyce, wiersz **Światło w pokoju** ma pokazywać luksy. Zasłoń czujnik dłonią: wartość ma spaść w ciągu sekundy. Napis "brak odczytu" oznacza, że czujnik nie odpowiada (sprawdź przewody SDA i SCL, adres 0x23).
7. Strojenie: wieczorem zapisz luksy i jasność, w dzień też. Napisz mi te liczby, ustawię krzywą (progi 5 lx i 400 lx to punkt startowy). Przy białej ramce i 100 % w zupełnie ciemnym pokoju zapisz też luksy: to światło własne paneli (`lightSelfLuxFull`).

## 12. Zasilanie płytki: jeden kabel do ściany

Na sprzęcie niesprawdzone. Analiza i decyzja: `docs/12_obudowa_czujnik_zasilanie.md`, część 2. **Rekomendacja: zasilanie płytki z gniazda DC nakładki NIE, zamiast tego mała ładowarka USB 5 V.**

**Wariant polecany (bez lutowania):**

1. Wszystko odłącz od prądu. Zasilacz paneli zostaje podłączony do paneli przez Wago jak dziś.
2. Małą ładowarkę USB 5 V (min. 1 A) wetknij do tego samego przedłużacza co zasilacz paneli. Przedłużacz schowaj za ramą, do ściany idzie jeden przewód.
3. Kabel z ładowarki do **gniazda UART płytki** (to z napisem UART). Gniazda płytki to micro-USB (nie USB-C), więc potrzebny jest kabel ze złączem micro-USB. Gniazdo DC, USB-C nakładki i wyjścia VH-4P zostają puste.
4. Wgrywanie z komputera: wyjmij kabel z ładowarki z płytki, włóż kabel z komputera (nigdy dwa naraz), zasilacz paneli wyłączony. Po wgraniu wyjmij kabel z komputera i włóż kabel z ładowarki. Aktualizacje przez WiFi nie wymagają kabla.

**Na przyszłość: stałe zasilanie płytki z zasilacza paneli (kabel micro-USB z Wago).** Na sprzęcie niesprawdzone, robić dopiero po moim potwierdzeniu.

**Uwaga: płytka ma gniazda micro-USB, nie USB-C** (USB-C jest tylko na nakładce i ma zostać puste). Do tego zasilania potrzebny jest więc kabel albo wtyk micro-USB. Gniazdo USB płytki to standard **4,75-5,25 V**. Nasz zasilacz dał ok. 5,33 V, czyli lekko ponad standard. **Jeśli zasilacz ma potencjometr V.ADJ, ustaw na zaciskach ok. 5,10-5,15 V (pomiar multimetrem):** mieści się w standardzie USB i dobrze służy też panelom. **Płytkę podłączaj do zasilacza paneli dopiero po takim pomiarze** (krok 2 poniżej). Bez ingerencji sprzętowej i bez lutowania.

1. Wszystko odłącz od prądu (zasilacz paneli wyjęty z gniazdka). Przygotuj kabel micro-USB z wolnymi końcówkami albo wtyk micro-USB z przewodami, na drugim końcu przewody do Wago.
2. Miernikiem (zakres DC) zmierz napięcie na Wago, z którego pójdzie zasilanie. Zasilacz włącz tylko na czas pomiaru. Ma być 5 V: bez obciążenia ma być w standardzie USB, 4,75 do 5,25 V (zmierzone dotąd 5,33 V jest lekko ponad: najpierw wyreguluj potencjometrem V.ADJ do ok. 5,10-5,15 V), a pod obciążeniem (panele świecą) nie mniej niż 4,5 V na wtyku płytki. To ocena inżynierska z danych katalogowych (USB dopuszcza do ok. 5,25 V nominalnie, układ CP2102N płytki wytrzymuje na VBUS do 5,8 V wg producenta, do potwierdzenia w karcie), nie gwarancja. Jeśli wychodzi powyżej 5,25 V albo poniżej 4,5 V pod obciążeniem, nie podłączaj płytki. Sprawdź też, który zacisk to plus, a który minus.
3. Zasilacz wyłącz. Zasilanie weź z Wago ZA bezpiecznikiem, nie przed nim. Plus kabla do plusa 5 V, minus do GND.
4. Wtyk micro-USB włóż do **gniazda UART płytki** (z napisem UART). Gniazdo DC i USB-C nakładki zostają puste.
5. Włącz zasilacz. Płytka ma wystartować, panele się zapalić. Po 10 minutach sprawdź, czy wtyk i przewody nie są ciepłe.
6. Przy aktualizacji kablem: wyjmij kabel z Wago z płytki, włóż kabel z laptopa (nigdy dwa naraz), zasilacz paneli wyłączony. Po wgraniu odwrotnie. Aktualizacje przez WiFi nie wymagają kabla.

**Wariant niepolecany (zasilanie z DC nakładki, tylko za moją zgodą):** wtyk DC 5,5/2,1 mm, krótkie przewody min. 0,5 mm2 z Wago, kondensator 1000 uF 10 V i 100 nF przy wtyku. Najpierw miernikiem sprawdź, który kontakt to plus. Test: miernik na pinie 5V płytki względem GND przy białym ekranie 100 % i WiFi przez 5 minut (ma być co najmniej 4,0 V), F1 po 10 minutach letni, brak migotania paneli, Diagnostyka bez restartów z powodu zasilania. Jeśli którekolwiek nie wyjdzie, wróć do USB. Nigdy USB i DC naraz.
