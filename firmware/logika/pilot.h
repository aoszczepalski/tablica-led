#pragma once
// Pilot z telefonu: parowanie PIN-em, ciasteczka, sprawdzanie adresów i opis stanu. Bez Arduino:
// testowane na komputerze (tests/test_pilot_siec.cpp). Serwer HTTP jest w firmware/src/tablica/pilot.cpp.
#include <cstdint>
#include <string>
#include <vector>
#include <string_view>

#include "alarmy_zapis.h"
#include "custom_content.h"
#include "data_model.h"
#include "remote.h"
#include "licznik_pobran.h"
#include "linie.h"
#include "stosy.h"

namespace tablica {
namespace fw {

constexpr int kPinDigits = 6;
constexpr int64_t kPinValidMs = 120 * 1000;      // jak długo PIN działa po pokazaniu na tablicy
constexpr int kMaxPinTries = 5;                  // błędnych prób, po których PIN przepada
constexpr int64_t kPinCooldownMs = 60 * 1000;    // przerwa przed następnym PIN-em po zbyt wielu próbach
constexpr int kMaxPaired = 4;                    // sparowanych telefonów naraz (najstarszy wypada)
constexpr int kTokenHexChars = 32;               // 128 bitów
constexpr size_t kStatusJsonCapacity = 20480;      // stały bufor odpowiedzi /api/stan (jeden blok, ponad progiem PSRAM)
constexpr int64_t kRefreshCooldownMs = 30 * 1000;  // "odśwież dane teraz" najczęściej co 30 s

enum class PairResult : uint8_t { kOk, kWrongPin, kNoPin, kLocked };

class PilotAuth {
 public:
  // PIN do pokazania na tablicy. Dopóki poprzedni działa, zwraca ten sam. Pusty napis w czasie przerwy po
  // zbyt wielu błędnych próbach. `random` to losowa liczba z generatora sprzętowego.
  std::string beginPairing(int64_t nowMs, uint32_t random);
  // PIN aktualnie pokazywany na tablicy (pusty, gdy nie ma).
  std::string pinToShow(int64_t nowMs) const;
  // Sprawdza PIN. Przy powodzeniu wpisuje do `token` nowe ciasteczko (32 znaki szesnastkowe) i zapamiętuje je.
  PairResult tryPin(std::string_view pin, int64_t nowMs, const uint32_t random[4], std::string& token);
  // Czy nagłówek Cookie zawiera sparowane ciasteczko.
  bool authorized(std::string_view cookieHeader) const;
  void revokeAll();
  int pairedCount() const { return count_; }
  // Zapis w pamięci nieulotnej: ciasteczka oddzielone przecinkami.
  std::string serialize() const;
  void load(std::string_view text);

 private:
  std::string pin_;
  int64_t pinUntilMs_ = 0;
  int tries_ = 0;
  int64_t lockedUntilMs_ = 0;
  std::string tokens_[kMaxPaired];
  int count_ = 0;
  int next_ = 0;  // gdzie wpisać następne (najstarsze wypada)
};

// Wartość nagłówka Set-Cookie dla sparowanego telefonu.
std::string cookieHeaderValue(std::string_view token);

// Zabezpieczenie przed przekierowaniem DNS i cudzymi stronami: Host to tablica.local, tablica albo adres IPv4,
// a Origin (jeśli jest) wskazuje tę samą tablicę.
bool hostAllowed(std::string_view host);
bool originAllowed(std::string_view origin, std::string_view host);

// "Odśwież dane teraz" nie częściej niż co kRefreshCooldownMs. Zwraca true, gdy wolno (i zapisuje chwilę).
class RefreshLimiter {
 public:
  bool allow(int64_t nowMs);
  int64_t nextAllowedMs() const { return nextMs_; }

 private:
  int64_t nextMs_ = 0;
};

// Polecenie z parametrów adresu (c, v, min). Puste v i min to 0. Zwraca false, gdy nazwa lub liczby są błędne.
bool commandFromArgs(std::string_view name, std::string_view value, std::string_view minutes, Command& out);

// Pozycja w kwarantannie automatu danych (pole "kwarantanna" w dane.json), do sekcji Diagnostyka.
struct QuarantineEntry {
  std::string name;           // np. "STOPA TR"
  double value = 0;           // odrzucona wartość
  bool hasValue = false;
  int64_t sinceMs = 0;        // od kiedy (UTC), 0: nieznane
};

// Pobieranie pliku dodatkowego (spolki.json, kalendarz.json albo heatmapy.json) do sekcji Diagnostyka: ostatnia próba, wynik, rozmiar.
// result: FileResult z pliki_dodatkowe.h (0 jeszcze nie było, 1 nowy 200, 2 bez zmian 304, 3 błąd, 4 odłożone z powodu
// pamięci, 5 pliku nie ma (404), 6 odmowa dostępu, 7 plik uszkodzony, 8 plik starszy od posiadanego).
struct FileFetchStatus {
  int result = 0;
  int httpStatus = 0;           // kod HTTP ostatniej odpowiedzi, <= 0: brak odpowiedzi
  int64_t lastMs = 0;           // ostatnia próba (UTC), 0: nie było
  int64_t lastNewMs = 0;        // ostatni przyjęty nowy plik (UTC), 0: nie było
  int64_t generatedMs = 0;      // wygenerowano_utc pliku, który tablica ma, 0: brak pliku
  int64_t nextMs = 0;           // następny termin (UTC), 0: nieznany
  uint32_t bytes = 0;           // rozmiar ostatnio pobranej treści
  uint32_t deferrals = 0;       // odłożenia z powodu pamięci od startu
  uint32_t deferFreeBytes = 0;  // pamięć wewnętrzna wolna w chwili ostatniego odłożenia
  uint32_t deferBlockBytes = 0; // największy wolny blok wtedy
  uint32_t ok = 0, notModified = 0, errors = 0;  // od startu: 200, 304, reszta
  bool loaded = false;
};
struct FileFetchInfo;
// Przepisuje stan planisty (pliki_dodatkowe.h) do pól stanu pilota.
FileFetchStatus fileFetchStatus(const FileFetchInfo& info);

// Czas klatek jednego ekranu od startu (mikrosekundy): średnia i najdłuższa cała klatka oraz średnia część
// "wyślij na panele" (przeliczenie koloru i zapis do bufora).
struct ScreenTiming {
  int screen = 0;
  uint32_t frames = 0;
  uint32_t avgUs = 0;
  uint32_t maxUs = 0;
  uint32_t showAvgUs = 0;
  uint32_t stackFree = 0;  // zapas stosu loopTask (B) po ostatniej klatce, w której ten ekran obniżył najmniejszy zapas; 0: jeszcze nie
};

// Kwarantanna z dane.json w postaci do Diagnostyki (brak liczby i czasu zostają jako "brak").
std::vector<QuarantineEntry> quarantineEntries(const BoardData& data);

struct PilotStatus {
  std::string version;
  int screen = 0;
  bool manual = false;
  int64_t manualUntilMs = -1;  // -1: do odwołania (gdy manual) albo brak
  double brightness = 0;       // procent po ograniczniku prądu
  bool sunBrightness = false;    // jasność według Słońca działa (z ustawień albo przełączona w pilocie)
  int sunMode = -1;              // nadpisanie z pilota: -1 brak, 0 wyłączona, 1 włączona
  int changeColors = 0;          // kolory zmian na ekranie Dzień: 0 zielony/czerwony, 1 cyjan/pomarańcz
  int64_t blankUntilMs = 0;      // koniec wygaszenia z czasem (UTC), 0: bez czasu albo niewygaszona
  int pinnedCountry = -1;        // kraj przypięty w rotacji (indeks), -1 brak
  int64_t pinUntilMs = 0;        // do kiedy (UTC), 0: nie przypięty
  bool tickerPaused = false;
  int tickerSpeed = 1;
  int64_t tickerUntilMs = 0;     // do kiedy pauza albo inne tempo paska, 0: normalnie
  int64_t showUntilMs = 0;       // koniec pokazu wszystkich ekranów (UTC), 0: wyłączony
  int64_t cinemaUntilMs = 0;     // koniec trybu kino (UTC), 0: wyłączony
  int sliderPercent = -1;        // jasność z suwaka pilota, -1: według planu
  int64_t sliderUntilMs = 0;     // kiedy suwak wraca do planu (UTC)
  int64_t unlockUntilMs = 0;     // do kiedy suwak może iść powyżej 70% (UTC), 0: zablokowany
  double requestedBrightness = 0;  // jasność przed ogranicznikiem prądu (procent)
  bool timeShifted = false;      // maszyna czasu włączona
  int64_t viewTimeMs = 0;        // czas pokazywany na ekranach z datą (UTC)
  int timeDirection = 0;         // -1 wstecz, 0 stoi, 1 naprzód
  int timeRate = 2;              // indeks tempa (kTimeRateSeconds)
  int64_t timeUntilMs = 0;       // kiedy maszyna czasu wróci do "teraz" (UTC)
  double ampsAt100 = 0;          // szacowany prąd bieżącej klatki przy 100% jasności (model)
  double idleAmps = 0;           // prąd spoczynkowy z modelu
  double avgAmps = 0;            // średni szacowany prąd paneli od uruchomienia (model, próbka co 1 s)
  int64_t avgSeconds = 0;        // z ilu sekund liczona średnia
  double nowAmps = 0;            // szacowany prąd bieżącej klatki po ograniczniku
  double currentLimitAmps = 0;   // limit prądu faktycznie stosowany (min z ustawień i twardego sufitu)
  int brightnessDelta = 0;
  bool blank = false;
  int palette = 0;
  int heatBoard = -1;  // plansza heat map: -1 rotacja, 0-3 konkretna
  // Wybór ekranu (core/screen_choice): wiersz tabeli, -1 brak (NOTOWANIA); stan przycisków (ChoiceStatus) w kolejności
  // tabeli; powód cofnięcia wyboru do NOTOWAN (ChoiceStatus, 0: nie cofnięto) i który wiersz cofnięto.
  int choice = -1;
  int choiceLost = 0;
  int choiceLostEntry = -1;
  int timedChoice = -1;          // wybór na czas: wiersz tabeli, -1 brak
  int64_t timedChoiceUntilMs = 0;  // do kiedy (UTC), 0: brak
  int choiceState[kChoiceEntries] = {};
  bool planOwn = false;          // plan własny doby zapisany i włączony (edytor planu, GET /api/plan)
  // Rysowanie (C11): sesja trwa (jeden telefon rysuje), liczba zapisanych rysunków 1-16, rysunek na stałe (0-16, -1 brak) i kroki cofania.
  bool drawSession = false;
  int drawSaved = 0;
  int drawPinned = -1;
  int drawUndo = 0;
  // Własny napis i odliczania (C5): w stanie jako pola napis, napisKol, napisPasek, odl.
  CustomContent custom;
  int64_t textStripUntilMs = 0;  // do kiedy napis zastępuje pasek (UTC), 0: nie
  AlarmStatus alarms;            // alarmy cen (C6): liczby i wywołane
  uint32_t planVersion = 0;      // numer zapisu planu: zmiana mówi stronie, że ma pobrać /api/plan jeszcze raz
  int64_t nowMs = 0;
  int64_t dataGeneratedMs = 0;  // 0: brak danych; godzina, z której są dane (UTC)
  int64_t lastFetchMs = 0;      // 0: jeszcze nie było próby
  int lastFetchState = -1;      // -1 brak, 0 błąd, 1 nowe dane, 2 bez zmian, 3 token odrzucony
  bool accessDenied = false;
  double amps = 0;
  uint32_t freeHeap = 0;
  uint32_t minFreeInternal = 0;
  int wifiRssi = 0;
  bool f8Enabled = false;
  // Diagnostyka (sekcja "Diagnostyka" na stronie pilota). 0 albo -1: jeszcze nie bylo.
  std::vector<ScreenTiming> screenTimings;  // per ekran, tylko ekrany pokazane od startu
  int frameMs = 0;               // najdluzsza klatka petli z ostatnich ok. 10 s
  int64_t uptimeS = 0;           // sekundy od uruchomienia
  std::string resetReason;       // powod ostatniego restartu (nazwa po polsku)
  int64_t fetchErrorMs = 0;      // ostatnie nieudane pobranie dane.json (UTC)
  int64_t planesMs = 0;          // ostatnie zapytanie o samoloty (UTC), 0: brak
  int planesStatus = 0;          // kod HTTP ostatniego zapytania o samoloty, -1: brak polaczenia, 0: brak zapytan
  int64_t planesErrorMs = 0;     // ostatnie nieudane zapytanie o samoloty (UTC)
  int planesErrorStatus = 0;     // jego kod HTTP (-1: brak polaczenia)
  std::string slot;              // partycja programu, z ktorej dziala tablica (app0 albo app1)
  bool updatePending = false;    // nowa wersja czeka na potwierdzenie (restart przywroci poprzednia)
  int confirmSeconds = 0;        // ile jeszcze minimum sekund pracy do potwierdzenia
  double lux = -1;               // odczyt czujnika swiatla w luksach, -1: brak czujnika albo wylaczony
  double autoPercent = -1;       // jasnosc z automatyki (przed pilotem i ogranicznikiem), -1: nieaktywna
  std::string fetchFailure;      // przyczyna ostatniego nieudanego pobrania (describeFetchFailure), pusta: brak
  uint32_t largestInternal = 0;  // najwiekszy wolny blok pamieci wewnetrznej
  FetchDayTotals fetchToday, fetchYesterday;  // pobrania danych: doba (czas Warszawy) i poprzednia, od startu programu
  uint32_t fetchStackFree = 0;   // najmniejszy wolny stos zadania pobierania (bajty), 0: nieznany
  bool tlsExternal = false;      // bufory mbedTLS w PSRAM
  std::string fetchTrace;        // describeHeapTrace ostatniego pobrania
  std::string tlsAllocStats;     // ile alokacji mbedTLS poszlo do PSRAM, a ile do pamieci wewnetrznej
  // Łącze (nadzór WiFi, serwera i mDNS, logika/nadzor_lacza.h).
  std::string ip;                    // adres tablicy w sieci domowej, pusty: WiFi nie działa
  uint32_t wifiDisconnects = 0;      // rozłączenia WiFi od startu (zdarzenia systemu)
  int wifiLastReason = 0;            // kod powodu ostatniego rozłączenia (esp-idf), 0: nie było
  int64_t wifiLastDisconnectAgoS = -1;  // ile sekund temu, -1: nie było
  int64_t wifiDownS = 0;             // od ilu sekund WiFi nie działa, 0: działa
  int64_t wifiLongestDownS = 0;      // najdłuższa przerwa od startu
  uint32_t wifiReconnectTries = 0;   // próby przywrócenia połączenia przez nadzór
  // Dwie znane sieci (logika/wifi_sieci). Tylko nazwy sieci (SSID), nigdy hasła.
  int wifiNetNumber = 0;             // numer aktywnej sieci (1 albo 2), 0: brak połączenia albo nie wiadomo
  int wifiNetCount = 0;              // ile sieci zapisano (0, 1, 2)
  std::string wifiNetName;           // nazwa aktywnej sieci
  std::string wifiNet1, wifiNet2;    // nazwy zapisanych sieci (pusta druga: nie zapisana)
  int64_t wifiSwitchMs = 0;          // kiedy ostatnio przełączono się na inną sieć (UTC, ms), 0: nie było od startu
  uint32_t wifiSwitches = 0;         // ile razy od startu
  // Wynik ostatniej próby połączenia z każdą siecią (od startu, tylko RAM): WifiResult jako liczba (wifi_wynik.h) i kod ESP-IDF.
  int wifiNetResult[2] = {0, 0};
  int wifiNetCode[2] = {0, 0};
  uint32_t serverRestarts = 0;       // ile razy nadzór uruchomił serwer pilota od nowa
  uint32_t serverProbeFails = 0;     // nieudane sprawdzenia, czy serwer odpowiada
  uint32_t serverRequests = 0;       // zapytania obsłużone przez serwer pilota od startu
  std::vector<QuarantineEntry> quarantine;  // kwarantanna automatu z ostatniego dane.json (do 8 pozycji)
  std::vector<SeriesNote> seriesNotes;      // kontrola serii z ostatniego dane.json: zamrożone i cofnięte daty (do 8 pozycji)
  // Kalendarz (kalendarz.json): czy plik jest wczytany i pozycje YAML bez daty ("KRAJ ETYKIETA"), do uzupełnienia na najbliższe 30 dni.
  bool calendarLoaded = false;
  LineList calendarUndated;
  LineList calendarLate;  // decyzje banków bez WYN dłużej niż 30 min po terminie (calendarDiagnostics)
  // Pobieranie dodatkowych plików (pliki_dodatkowe.h) i wpisy spolkiDiagnostics (zamrożone serie, B/D).
  FileFetchStatus spolkiFetch, calendarFetch, heatFetch;
  bool heatLoaded = false;   // tablica ma heatmapy.json
  bool heatEnabled = false;  // Settings::heatEnabled: bez włączenia plik nie jest pobierany
  bool spolkiLoaded = false;
  LineList spolkiDiag;
  LineList crashLog;  // dziennik awarii (10 ostatnich, od najstarszej), przeżywa restart
  bool mdnsRunning = false;          // tablica.local ogłaszane
  uint32_t mdnsRestarts = 0;         // ponowne uruchomienia mDNS (po powrocie sieci, zmianie adresu, nieudanym starcie)
  std::string panelMode;                  // tryb pamięci paneli: bity, bufory, zajęta pamięć DMA
  LineList memStages;     // pamięć wewnętrzna w kolejnych punktach startu (rozkład: co zjadło ile)
  LineList memHistory;    // pamięć wewnętrzna co 10 minut (do 18 ostatnich): wolne, blok, liczby bloków
  LineList taskStacks;    // zadania: rozmiar stosu i najmniejszy wolny zapas
  LineList pilotMemory;  // pamięć wewnętrzna przy starcie pilota i przy obsłudze zapytań
  LineList stalls;        // do 5 ostatnich klatek dłuższych niż 1 s, z podziałem na etapy
  uint32_t stallCount = 0;                // ile takich klatek od startu
  LineList fetchHistory;  // do 5 ostatnich pobrań: czasy etapów i pamięć po każdym
  uint32_t panelDrawUs = 0;               // ostatnie rysowanie na panele (tylko zmienione diody)
  uint32_t panelFlipUs = 0;               // ostatnia zamiana buforów
  uint32_t panelChanged = 0;              // ile diod zmieniło się w ostatniej klatce
  bool networkReverted = false;  // po nieudanej zmianie sieci tablica wrocila do poprzedniej sieci WiFi
  bool rolledBack = false;       // poprzednia aktualizacja zostala odrzucona (byl powrot do starszej wersji)

  // Przygotowuje obiekt do ponownego wypelnienia w nastepnym obiegu: liczby wracaja do domyslnych, napisy i listy
  // sa puste, ale zachowuja pojemnosc (nic nie jest zwalniane ani alokowane). Kwarantanna, spolkiDiag i
  // calendarUndated zostaja bez zmian: odswieza je wolajacy rzadziej.
  void recycle();

  // Rezerwuje raz, na starcie (na tablicy w zakresie ModelInPsram, czyli w PSRAM), pojemność list wierszy Diagnostyki
  // i napisów o znanej górnej długości. Od tej chwili wypełnianie stanu nie alokuje i nie zmienia pojemności, a dłuższe
  // wiersze są skracane. Bez tego każda lista rosła wiersz po wierszu w pamięci wewnętrznej (przez 3 godziny dla
  // historii pamięci), w dwóch kopiach stanu (pętla rysowania i bufor pilota).
  void reserveDiagnostics();
};

// Wpisuje do stanu wpisy Diagnostyki spółek (zamrożone serie i pozycje bez danych); brak pliku: spolkiLoaded false.
void fillSpolkiStatus(const BoardData& data, PilotStatus& status);

// Wpisuje do stanu przypomnienie o pozycjach kalendarza bez daty i ostrzeżenia o decyzjach banków bez WYN (brak pliku:
// calendarLoaded false). nowMs: czas UTC w ms, ujemny gdy nieznany.
void fillCalendarStatus(const BoardData& data, PilotStatus& status, int64_t nowMs);

// Stan jako JSON (adres /api/stan).
std::string statusJson(const PilotStatus& status);
// To samo do podanego bufora (czyszczonego): stały bufor w PSRAM, bez kopii przy każdym zapytaniu.
void statusJsonInto(const PilotStatus& status, std::string& out);
// Rzadko czytane wiersze Diagnostyki (czasy klatek, pamięć, stosy, zacięcia, dziennik): osobna odpowiedź
// GET /api/diagnostyka, żeby /api/stan (co 3 s) miał zapas w stałym buforze.
void diagnosticsJsonInto(const PilotStatus& status, std::string& out);
std::string diagnosticsJson(const PilotStatus& status);

}  // namespace fw
}  // namespace tablica
