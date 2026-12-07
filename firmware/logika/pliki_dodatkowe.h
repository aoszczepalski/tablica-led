#pragma once
// Pobieranie spolki.json i kalendarz.json obok dane.json (docs/09_odswiezanie.md, sekcja "Pliki dodatkowe").
// Bez Arduino, testy na komputerze (tests/test_pliki_dodatkowe.cpp). Zasady:
//  - jedno połączenie naraz: dane.json, spolki.json i kalendarz.json idą po kolei (FetchQueue); F8 i pilot
//    dzielą z nimi jedną blokadę TLS w lacze.cpp, więc nigdy nie ma dwóch sesji TLS naraz;
//  - zgoda na połączenie według BIEŻĄCEJ pamięci wewnętrznej (26 KB wolnej i 16 KB największego bloku, uzasadnienie
//    przy stałych niżej); brak pamięci to odłożenie i ponowienie później, nigdy restart;
//  - plik uszkodzony albo starszy od tego, który tablica już ma, nie zastępuje dobrego.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "calendar_data.h"
#include "data_model.h"
#include "heat_data.h"
#include "pobieranie.h"
#include "spolki_data.h"

namespace tablica {
namespace fw {

// Adres plików w prywatnym repo z danymi (ten sam co dane.json, ta sama autoryzacja tokenem z portalu).
// Zmiana repozytorium albo nazwy pliku to zmiana tylko tutaj (adres dane.json: siec.cpp, kDataUrl).
constexpr const char* kSpolkiUrl = "https://api.github.com/repos/aoszczepalski/tablica-led-dane/contents/spolki.json?ref=spolki";
constexpr const char* kCalendarUrl = "https://api.github.com/repos/aoszczepalski/tablica-led-dane/contents/kalendarz.json";
// heatmapy.json: gałąź `heatmapy` prywatnego repo (jak spolki.json na gałęzi `spolki`; docs/13_heat_mapy.md).
constexpr const char* kHeatUrl = "https://api.github.com/repos/aoszczepalski/tablica-led-dane/contents/heatmapy.json?ref=heatmapy";
// Celem jest poniżej 8 KB na plik (mock: 5,7 i 5,9 KB). Dłuższa odpowiedź to błąd, nie plik do wczytania.
constexpr std::size_t kExtraMaxBody = 16 * 1024;
// heatmapy.json ma do 8 KB (cel pipeline: BUDZET_B 8192); ten sam limit odpowiedzi co dla pozostałych plików.

// ---------- zgoda na połączenie według pamięci ----------
// Zgoda wynika z REALNEGO kosztu jednego połączenia, nie z progu F8 (36 KB i 20 KB). Pomiar z tablicy (Diagnostyka,
// "pamięć wewnętrzna przy pobraniu"): połączenie TLS zabiera ok. 11 KB pamięci wewnętrznej, a największy wolny blok
// w jego trakcie spada do ok. 9 KB (duże bufory mbedTLS idą do PSRAM, tls_pamiec.cpp). Z tego:
//  - wolna pamięć co najmniej 26 KB = koszt 11 KB plus zapas 15 KB. Zapas ma wystarczyć na to, co w tej chwili
//    robi reszta programu (pilot, rysowanie, WiFi): po zestawieniu połączenia zostaje co najmniej 15 KB;
//  - największy blok co najmniej 16 KB = ok. 1,8 razy blok w trakcie połączenia (9 KB). Połączenie nie potrzebuje
//    jednego bloku tej wielkości (wszystkie duże bufory są w PSRAM), więc to zapas na rozdrobnienie sterty, a nie
//    wymóg mbedTLS.
// Poprzednie 36 KB i 20 KB (jak dla F8) były za ostre względem realnego stanu tablicy po kilku godzinach (ok. 31 KB
// wolnej, blok 21-22 KB): kalendarz był odkładany 15 razy z rzędu, choć dane.json (bez żadnej zgody) pobierał się
// poprawnie przy tych samych wartościach. F8 zostaje przy 36 KB i 20 KB (f8_siec.h): trzyma połączenie dłużej
// i jednocześnie rysuje samoloty, więc potrzebuje większego zapasu.
constexpr std::size_t kExtraConnectCostInternal = 11 * 1024;  // zmierzony koszt połączenia (przed minus w trakcie)
constexpr std::size_t kExtraConnectBlockDuring = 9 * 1024;    // zmierzony największy blok w trakcie połączenia
constexpr std::size_t kExtraMinFreeInternal = 26 * 1024;
constexpr std::size_t kExtraMinBlockInternal = 16 * 1024;
inline bool extraMemoryAllowsConnect(std::size_t freeNow, std::size_t largestBlock) {
  return freeNow >= kExtraMinFreeInternal && largestBlock >= kExtraMinBlockInternal;
}
// Pierwsze, drugie, kolejne odłożenie z rzędu: za 2, 5, 10 minut. Odłożenie nie jest błędem pobierania.
int minutesAfterDeferral(int deferralsInRow);

// ---------- które pliki ----------
enum class FetchSource : uint8_t { kData = 0, kSpolki = 1, kCalendar = 2, kHeat = 3 };
enum class ExtraFile : uint8_t { kSpolki = 0, kCalendar = 1, kHeat = 2 };
constexpr int kExtraFiles = 3;

// Wynik ostatniej próby pobrania pliku dodatkowego. Wartości liczbowe idą do /api/stan (strona pilota), nie zmieniać.
enum class FileResult : uint8_t {
  kNone = 0,            // jeszcze nie było próby
  kNew = 1,             // 200, plik przyjęty
  kNotModified = 2,     // 304: bez zmian
  kError = 3,           // sieć, kod HTTP, limit zapytań, odpowiedź za długa
  kDeferredMemory = 4,  // brak pamięci wewnętrznej: nie łączono się, ponowienie później
  kMissing = 5,         // 404: pliku nie ma jeszcze w repo
  kDenied = 6,          // 401 albo 403: token odrzucony albo bez dostępu do pliku
  kBadFile = 7,         // 200, ale plik nie przeszedł kontroli formatu (stary plik zostaje)
  kStale = 8,           // 200, ale starszy od pliku, który tablica już ma (stary plik zostaje)
};

// Klasyfikacja odpowiedzi HTTP dla pliku dodatkowego. Inaczej niż dane.json: 404 to "pliku jeszcze nie ma"
// (np. automat go nie opublikował), a nie brak dostępu. 403 przy wyczerpanym limicie zapytań to zwykły błąd.
FileResult classifyExtraResponse(int status, int rateRemaining);

// Czy wynik jest odpowiedzią serwera o treści pliku (200 albo 304), a nie błędem i nie odłożeniem.
bool isAnswered(FileResult result);

// ---------- czy przyjąć nową treść ----------
enum class LoadVerdict : uint8_t { kAccepted, kBad, kStale };
// Wczytuje treść do `fresh` (nowy, pusty obiekt) i sprawdza, czy wolno nią zastąpić plik z `heldGeneratedMs`
// (kNoTime: tablica nie ma jeszcze pliku). Zły format: kBad. Plik z wcześniejszą chwilą wygenerowania niż
// ten, który tablica ma: kStale (np. zapóźniona kopia). Przy kBad i kStale `fresh` jest bezużyteczny, a stary plik zostaje.
LoadVerdict judgeSpolki(std::string_view body, int64_t heldGeneratedMs, SpolkiData& fresh);
LoadVerdict judgeCalendar(std::string_view body, int64_t heldGeneratedMs, CalendarData& fresh);
LoadVerdict judgeHeat(std::string_view body, int64_t heldGeneratedMs, HeatBoards& fresh);

// heatmapy.json: automat odświeża krypto co godzinę (akcje raz po sesji), więc tablica pyta co kHeatRegularMin minut
// (zwykle 304 z ETag, bez treści). Po błędzie ponowienie wg kolejnych błędów, po 404 co kHeatMissingMin.
constexpr int kHeatRegularMin = 60;
constexpr int kHeatRetryMin = 20;
constexpr int kHeatMissingMin = 60;
constexpr int kHeatNoFileMin = 30;

// ---------- harmonogram ----------
// spolki.json dwa razy na dobę: po zamknięciu GPW (17:05 czasu warszawskiego) i po zamknięciu giełd w USA (22:00
// czasu warszawskiego), w dni robocze. Godziny to stałe: zmiana tutaj.
constexpr int kSpolkiCloseMinutes[2] = {17 * 60 + 5, 22 * 60};  // minuta doby w Warszawie
constexpr int kSpolkiFirstTryAfterCloseMin = 30;  // automat potrzebuje czasu po zamknięciu (archiwum GPW od 17:05)
constexpr int kSpolkiRetryMin = 20;               // ponowienie, gdy plik nie jest jeszcze nowszy od zamknięcia
constexpr int kSpolkiMaxAnswersPerSlot = 6;       // tyle odpowiedzi 200/304 bez nowego pliku, potem do następnego terminu
constexpr int kSpolkiMissingMin = 60;             // 404: pliku jeszcze nie ma
constexpr int kSpolkiNoFileMin = 30;              // tablica nie ma żadnego pliku: pytamy co tyle (po szybkich próbach po błędzie)

struct SpolkiSlot {
  int64_t closeMs = kNoTime;  // zamknięcie giełdy tego terminu (UTC)
  int64_t startMs = kNoTime;  // od kiedy pytamy (zamknięcie plus kSpolkiFirstTryAfterCloseMin)
};
// Najnowszy termin, który już się zaczął (start <= nowMs) i którego tablica nie ma jeszcze zaspokojonego plikiem
// (heldGeneratedMs < closeMs albo brak pliku). Dni wolne od sesji (sobota, niedziela) pomija. false: nie ma takiego.
bool spolkiPendingSlot(int64_t nowMs, int64_t heldGeneratedMs, SpolkiSlot& out);
// Początek najbliższego terminu po nowMs (dzień roboczy), do 8 dni naprzód.
int64_t spolkiNextSlotStartMs(int64_t nowMs);

// kalendarz.json: co kCalendarRegularMin minut (45) i częściej w oknach publikacji z samego pliku: wokół każdego
// zdarzenia ważności 2 i 3 z godziną i bez wyniku (WYN): od kCalendarLeadMin przed nim do kCalendarWindowMin po nim
// pytanie co kCalendarWindowPollMin minut; wcześniej budzenie na początek okna.
constexpr int kCalendarRegularMin = 45;
constexpr int kCalendarLeadMin = 2;
constexpr int kCalendarWindowMin = 35;
constexpr int kCalendarWindowPollMin = 5;
constexpr int kCalendarMinImportance = 2;
constexpr int kCalendarMissingMin = 60;
// Za ile minut następne pytanie o kalendarz (co najmniej 1). cal == nullptr: bez okien, zwykły odstęp.
int minutesToNextCalendarFetch(int regularMinutes, int64_t nowMs, const CalendarData* cal);

// Stan jednego pliku dodatkowego (Diagnostyka pilota: ostatnie pobranie, wynik, rozmiar).
struct FileFetchInfo {
  FileResult lastResult = FileResult::kNone;
  int64_t lastAttemptMs = kNoTime;  // ostatnia próba (także odłożona)
  int64_t lastAnswerMs = kNoTime;   // ostatnia odpowiedź serwera 200 albo 304
  int64_t lastNewMs = kNoTime;      // ostatni przyjęty nowy plik
  int64_t nextDueMs = 0;            // 0: od razu
  int64_t generatedMs = kNoTime;    // wygenerowano_utc pliku, który tablica ma (kNoTime: nie ma pliku)
  bool loaded = false;              // tablica ma plik (z sieci albo z pamięci nieulotnej)
  int status = 0;                   // kod HTTP ostatniej odpowiedzi, <= 0: brak odpowiedzi
  uint32_t bytes = 0;               // rozmiar ostatnio pobranej treści (200), 0: nie było
  int failures = 0;                 // kolejne błędy
  int deferralsInRow = 0;           // kolejne odłożenia z powodu pamięci
  uint32_t deferrals = 0;           // odłożenia od startu
  uint32_t deferFreeBytes = 0;      // pamięć w chwili ostatniego odłożenia
  uint32_t deferBlockBytes = 0;
  int answersInSlot = 0;            // spolki: odpowiedzi 200/304 bez nowego pliku w bieżącym terminie
  int64_t slotStartMs = kNoTime;    // spolki: termin, do którego liczy answersInSlot
  uint32_t ok = 0, notModified = 0, errors = 0;  // liczniki od startu
};

class ExtraFilePlanner {
 public:
  // Plik z pamięci nieulotnej wczytany przy starcie (generatedMs z pliku, bytes: jego rozmiar).
  void restored(ExtraFile file, int64_t generatedMs, uint32_t bytes);
  // Którego pliku nadszedł termin (najwcześniejszy termin; remis: spolki). false: nic.
  bool next(int64_t nowMs, ExtraFile& out) const;
  // Najbliższy termin któregokolwiek pliku (UTC) albo kNoTime.
  int64_t nextDueMs() const;
  // Nie było pamięci na połączenie: nic nie pobrano, ponowienie za minutesAfterDeferral minut.
  void deferred(ExtraFile file, int64_t nowMs, uint32_t freeBytes, uint32_t largestBlock);
  // Wynik próby. generatedMs: chwila wygenerowania pliku, który tablica ma TERAZ (po ewentualnej wymianie).
  // cal: kalendarz do wyliczenia okien publikacji (tylko dla ExtraFile::kCalendar, może być nullptr).
  void answered(ExtraFile file, FileResult result, int status, uint32_t bytes, int64_t nowMs, int64_t generatedMs,
                const CalendarData* cal);
  const FileFetchInfo& info(ExtraFile file) const { return info_[static_cast<int>(file)]; }
  // Wyłączony plik (np. heat mapy przy heatEnabled == false) nie ma terminu: next() i nextDueMs() go pomijają,
  // nic się nie pobiera. Włączenie przywraca termin "od razu".
  void setEnabled(ExtraFile file, bool enabled);
  bool enabled(ExtraFile file) const { return !disabled_[static_cast<int>(file)]; }
  // Czy o pliku wiadomo już, co z nim jest (jest wczytany albo serwer odpowiedział 200, 304, 404, odmową):
  // do rozstrzygnięcia "brak danych" w wyborze ekranu (core/screen_choice).
  bool settled(ExtraFile file) const;

 private:
  int64_t dueAfterAnswer(ExtraFile file, FileResult result, int64_t nowMs, const CalendarData* cal);
  FileFetchInfo info_[kExtraFiles];
  bool disabled_[kExtraFiles] = {};
};

// Kolejka czterech źródeł: dane.json, potem spolki.json, kalendarz.json, heatmapy.json, każde osobnym połączeniem, nigdy dwa
// naraz. Zadanie pobierania pyta next(), a przed połączeniem woła begin(); end() po jego zamknięciu.
class FetchQueue {
 public:
  ExtraFilePlanner& extras() { return extras_; }
  const ExtraFilePlanner& extras() const { return extras_; }
  // Co zrobić teraz. dataDue: termin dane.json minął (albo "odśwież teraz"). Gdy jakieś połączenie trwa albo
  // nic nie jest do zrobienia: false. Kolejność: dane.json, spolki.json, kalendarz.json, heatmapy.json.
  bool next(int64_t nowMs, bool dataDue, FetchSource& out) const;
  // Zajmuje jedyne miejsce na połączenie. false: coś już trwa (wtedy nie łączyć, tylko odłożyć).
  bool begin(FetchSource source);
  void end(FetchSource source);
  bool busy() const { return busy_; }
  uint32_t refused() const { return refused_; }  // odmowy begin() od startu: powinno zostać 0
  uint32_t started() const { return started_; }

 private:
  ExtraFilePlanner extras_;
  bool busy_ = false;
  FetchSource current_ = FetchSource::kData;
  uint32_t refused_ = 0;
  uint32_t started_ = 0;
};

// Pozycje spolkiDiagnostics() i wiersze o stanie plików to tekst dla Diagnostyki, nie ma tu nic do zrobienia.

}  // namespace fw
}  // namespace tablica
