// Program tablicy: rysuje ekrany z tego samego rdzenia co symulator, pobiera dane w tle,
// pilnuje limitu prądu. Przytrzymany BOOT (3 s) otwiera ustawienia na telefonie.
#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <esp_heap_caps_init.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>

#include <memory>
#include <new>
#include <string>

#include "aktualizacja_sprzet.h"
#include "data_model.h"
#include "ekrany_pomocnicze.h"
#include "f8_siec.h"
#include "fonts/fonts_gen.h"
#include "f8_traffic.h"
#include "lacze.h"
#include "licznik_pobran.h"
#include "nadzor_petli.h"
#include "pliki_dodatkowe.h"
#include "light.h"
#include "portal.h"
#include "pamiec_modelu.h"
#include "pilot_serwer.h"
#include "potwierdzenie.h"
#include "power_estimate.h"
#include "rdzenie.h"
#include "remote.h"
#include "rysowanie.h"
#include "render.h"
#include "samoloty.h"
#include "scheduler.h"
#include "screens/f8_screen.h"
#include "screens/mandelbrot_screen.h"
#include "screens/xmas_screen.h"
#include "siec.h"
#include "stosy.h"
#include "tekst_pierscien.h"
#include "swiatlo.h"
#include "wifi_icon.h"
#include "text.h"
#include "tls_pamiec.h"
#include "wspolne/pamiec.h"
#include "wspolne/panele.h"
#include "wspolne/przycisk.h"

using namespace tablica;

SET_LOOP_TASK_STACK_SIZE(tablica::fw::kStackLoop);

// Samoczynny powrót po nieudanej aktualizacji OTA (docs/11_odpornosc.md, punkt 3). Bez tego Arduino
// potwierdza nowy program od razu przy starcie. Tu potwierdza go dopiero loop() po kilku minutach pracy.
#ifdef CONFIG_APP_ROLLBACK_ENABLE
extern "C" bool verifyRollbackLater() { return true; }
#else
#error "Biblioteki Arduino bez CONFIG_APP_ROLLBACK_ENABLE: powrot po nieudanej aktualizacji nie zadziala (docs/11_odpornosc.md)"
#endif  // rysowanie i czytanie pliku mają głębsze wywołania niż zwykły szkic

namespace {

constexpr const char* kDataFile = "/dane.json";
constexpr const char* kSpolkiFile = "/spolki.json";
constexpr const char* kCalendarFile = "/kalendarz.json";
constexpr const char* kHeatFile = "/heatmapy.json";

fw::DeviceConfig config;
Panels panels;
Button button(3000);
FrameBuffer frame;
RenderCache* cache = nullptr;
BoardData board;
SemaphoreHandle_t boardLock = nullptr;
// Alarmy cen (C6): kopia banerów dla klatki i pól stanu pilota, jeden blok w PSRAM (setup).
struct FrameAlarms {
  AlarmBanners banners;
  fw::AlarmStatus status;
};
FrameAlarms* frameAlarms = nullptr;
volatile const char* netStatus = "CZEKAM NA WIFI";
volatile bool fetchNoWifi = false;  // ostatnia próba pobrania nie połączyła się z WiFi
// Próba F8 z portalu (przycisk po restarcie): zastosowana jako polecenie pilota, gdy zegar jest ustawiony.
bool f8TrialPending = false;
// Zasoby F8 powstają przy pierwszym pokazie (mapa i widok w PSRAM, zadanie samolotów).
F8View* f8View = nullptr;
bool f8Ready = false;
bool f8Tried = false;
bool planesOk = false;
// Ostatnie pobranie dane.json (dla strony pilota): chwila UTC i wynik (0 błąd, 1 nowe, 2 bez zmian, 3 token).
volatile int64_t lastFetchMs = 0;
volatile int lastFetchState = -1;
volatile int64_t lastFetchErrorMs = 0;
// Pliki dodatkowe (spolki.json, kalendarz.json): ostatnia dobra treść i kolejka pobrań (pliki_dodatkowe.h).
// Obie struktury i kolejka są chronione przez boardLock; board.spolki i board.calendar wskazują na te obiekty.
std::unique_ptr<SpolkiData> spolkiHeld;
std::unique_ptr<CalendarData> calendarHeld;
// Heat mapy (heatmapy.json): plansze i bufory parsowania w PSRAM (ModelInPsram), pamięć wewnętrzna prawie nietknięta.
std::unique_ptr<HeatBoards> heatHeld;
fw::FetchQueue fetchQueue;
volatile bool heatEnabledNow = false;  // Settings::heatEnabled (domyślnie wyłączone): bez tego heat mapy się nie pobierają
std::string extraEtag[fw::kExtraFiles];  // tylko zadanie pobierania
fw::FetchCounter fetchCounter;  // pobrania na dobę (chroniony przez boardLock), tylko w RAM
bool tlsExternal = false;      // bufory mbedTLS w PSRAM (tls_pamiec.cpp)
std::string fetchTraceText;    // describeHeapTrace ostatniego pobrania (chroniona przez boardLock; pojemność zarezerwowana w setup)
fw::TextRing fetchHistory;  // 5 ostatnich pobrań: czasy etapów i pamięć (chroniona przez boardLock; stałe sloty w PSRAM)
std::string fetchFailureText;  // przyczyna ostatniego nieudanego pobrania (chroniona przez boardLock; pojemność zarezerwowana w setup)
bool networkReverted = false;          // zawsze false: powrót do poprzedniej sieci usunięty 6.12.2026 (pole stanu zostaje)
volatile bool wifiOnlineOnce = false;  // od startu połączono z siecią WiFi
volatile uint32_t fetchStackFree = 0;  // najmniejszy wolny stos zadania pobierania (bajty)
volatile bool fetchAnswered = false;  // od startu serwer danych odpowiedzial (WiFi dziala)
bool panelsStarted = false;
bool rolledBack = false;              // poprzednia aktualizacja odrzucona (byl powrot do starszej wersji)
bool updatePending = false;           // ten program czeka na potwierdzenie (po aktualizacji OTA)
uint32_t framesDrawn = 0;
volatile uint32_t loopBeats = 0;  // początek każdego obiegu loop(): nadzór pętli (nadzor_petli.h)
// Pamięć RTC przeżywa esp_restart() (nie jest zerowana przy restarcie programowym): ślad restartu nadzoru pętli.
RTC_NOINIT_ATTR uint32_t stallMagic;
RTC_NOINIT_ATTR uint32_t stallSeconds;

// Co sekundę w zadaniu esp_timer (bez własnego stosu): gdy pętla stoi 30 s, zapisuje ślad w RTC i restartuje.
// Niczego nie potwierdza, więc wersja "do sprawdzenia" po restarcie wraca do poprzedniej (docs/11_odpornosc.md).
void loopWatchdogTick(void*) {
  static fw::LoopWatchdog watchdog;
  const uint32_t now = millis();
  if (!watchdog.stalled(loopBeats, now)) return;
  stallSeconds = watchdog.stalledMs(now) / 1000;
  stallMagic = fw::kLoopStallMagic;
  esp_restart();
}
struct ScreenStats {
  volatile uint32_t frames = 0;
  volatile uint64_t totalUs = 0, showUs = 0;
  volatile uint32_t maxUs = 0;
  volatile uint32_t stackFree = 0;  // zapas stosu loopTask po ostatniej klatce tego ekranu, która go obniżyła (Diagnostyka)
};
ScreenStats screenStats[kScreenCount];  // czas klatek per ekran od startu (do Diagnostyki)
// Pamięć wewnętrzna w punktach startu i co 10 minut (Diagnostyka): wolne KB, największy blok KB, bloki zajęte i wolne.
// Wszystkie te listy mają stałe sloty zarezerwowane raz, na starcie, w PSRAM (initDiagnosticsStorage): wpis nie alokuje,
// więc Diagnostyka nie zjada pamięci wewnętrznej w miarę upływu czasu (wcześniej każdy nowy wpis to był osobny blok
// w pamięci wewnętrznej, a lista rosła przez 3 godziny, w trzech kopiach: tu, w stanie pętli i w buforze pilota).
fw::TextRing memStages;
constexpr int kMemHistory = 18;
fw::TextRing memHistoryRing;

// Tekst pamięci wewnętrznej do podanego bufora (bez tymczasowego napisu).
void memTextInto(char* text, size_t capacity) {
  multi_heap_info_t info;
  heap_caps_get_info(&info, MALLOC_CAP_INTERNAL);
  snprintf(text, capacity, "%u KB / %u KB / %u / %u (najmniej %u KB)", static_cast<unsigned>(info.total_free_bytes / 1024),
           static_cast<unsigned>(info.largest_free_block / 1024), static_cast<unsigned>(info.allocated_blocks),
           static_cast<unsigned>(info.free_blocks), static_cast<unsigned>(info.minimum_free_bytes / 1024));
}

void memMark(const char* name) {  // wołane z setup() i z zadania pobierania, nie z kilku wątków naraz
  char text[160];
  const int head = snprintf(text, sizeof text, "%s: ", name);
  if (head > 0 && static_cast<size_t>(head) < sizeof text) memTextInto(text + head, sizeof text - static_cast<size_t>(head));
  memStages.push(text);
}

uint32_t lastSleepLateMs = 0;  // o ile ostatnie uśpienie pętli trwało dłużej niż trzeba
constexpr int kStallLog = 5;
fw::TextRing stallLog;  // pisane i czytane tylko w pętli rysowania
volatile int frameMsMax = 0;  // najdluzsza klatka od ostatniego raportu stanu
TaskHandle_t fetchHandle = nullptr;
volatile bool refreshAsked = false;  // "odśwież dane" z pilota (to samo powiadomienie budzi też aktualizację)

// ---------- ostatni dobry plik w pamięci nieulotnej ----------
std::string readStored(const char* path = kDataFile) {
  File file = LittleFS.open(path, "r");
  if (!file) return {};
  std::string text(file.size(), '\0');
  const std::size_t got = file.read(reinterpret_cast<uint8_t*>(&text[0]), text.size());
  file.close();
  text.resize(got);
  return text;
}

void store(const std::string& text, const char* path = kDataFile, const char* tmp = "/dane.tmp") {
  if (text == readStored(path)) return;  // oszczędzamy pamięć flash
  File file = LittleFS.open(tmp, "w");
  if (!file) return;
  const bool whole = file.write(reinterpret_cast<const uint8_t*>(text.data()), text.size()) == text.size();
  file.close();
  if (whole) LittleFS.rename(tmp, path);
}

// Wczytuje treść pliku dodatkowego do nowego obiektu i, jeśli jest dobra i nie starsza od posiadanej, wymienia go pod
// blokadą (wskaźnik w board). Poprzednia treść jest zwalniana po oddaniu blokady. Błędny albo stary plik niczego nie zmienia.
template <typename T, typename Judge>
fw::FileResult adoptExtra(const std::string& body, std::unique_ptr<T>& held, const T*& boardSlot, Judge judge,
                          const char* path, const char* tmp, int64_t& generatedMs) {
  int64_t heldMs = kNoTime;
  xSemaphoreTake(boardLock, portMAX_DELAY);
  if (held) heldMs = held->generatedMs;
  xSemaphoreGive(boardLock);
  std::unique_ptr<T> fresh;
  fw::LoadVerdict verdict = fw::LoadVerdict::kBad;
  {
    ModelInPsram inPsram;
    fresh.reset(new (std::nothrow) T());
    if (!fresh) return fw::FileResult::kError;
    verdict = judge(std::string_view(body), heldMs, *fresh);
  }
  if (verdict == fw::LoadVerdict::kBad) return fw::FileResult::kBadFile;
  if (verdict == fw::LoadVerdict::kStale) return fw::FileResult::kStale;
  std::unique_ptr<T> old;
  xSemaphoreTake(boardLock, portMAX_DELAY);
  old = std::move(held);
  held = std::move(fresh);
  boardSlot = held.get();
  generatedMs = held->generatedMs;
  if (cache != nullptr) cache->invalidate();
  xSemaphoreGive(boardLock);
  old.reset();
  store(body, path, tmp);
  return fw::FileResult::kNew;
}

// Jeden plik dodatkowy, osobnym połączeniem. Wołać z zadania pobierania, gdy WiFi i zegar działają. Zgoda na
// połączenie wg bieżącej pamięci jak dla F8; brak pamięci to odłożenie (ponowienie później), nigdy restart.
void fetchExtra(fw::ExtraFile which) {
  const bool isSpolki = which == fw::ExtraFile::kSpolki;
  const bool isHeat = which == fw::ExtraFile::kHeat;
  const fw::FetchSource source = isSpolki ? fw::FetchSource::kSpolki : isHeat ? fw::FetchSource::kHeat : fw::FetchSource::kCalendar;
  const char* name = isSpolki ? "spolki.json" : isHeat ? "heatmapy.json" : "kalendarz.json";
  std::string& etag = extraEtag[static_cast<int>(which)];
  xSemaphoreTake(boardLock, portMAX_DELAY);
  const bool begun = fetchQueue.begin(source);
  xSemaphoreGive(boardLock);
  if (!begun) return;  // coś już trwa (nie powinno się zdarzyć w jednym zadaniu): termin zostaje, wróci przy następnej pętli
  tlsLock();  // zamyka połączenie F8, jeśli trzymało TLS: jedna sesja naraz
  const size_t freeNow = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  const size_t blockNow = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
  if (!fw::extraMemoryAllowsConnect(freeNow, blockNow)) {
    tlsUnlock();
    xSemaphoreTake(boardLock, portMAX_DELAY);
    fetchQueue.extras().deferred(which, utcNowMs(), static_cast<uint32_t>(freeNow), static_cast<uint32_t>(blockNow));
    fetchQueue.end(source);
    xSemaphoreGive(boardLock);
    Serial.printf("pobieranie %s: odlozone, za malo pamieci wewnetrznej (wolne %u B, blok %u B), ponowie pozniej\n", name,
                  static_cast<unsigned>(freeNow), static_cast<unsigned>(blockNow));
    return;
  }
  ExtraDownload got = downloadExtra(isSpolki ? fw::kSpolkiUrl : isHeat ? fw::kHeatUrl : fw::kCalendarUrl, config.token, etag);
  tlsUnlock();
  fw::FileResult result = got.result;
  const uint32_t bytes = static_cast<uint32_t>(got.body.size());
  int64_t generatedMs = kNoTime;
  if (result == fw::FileResult::kNew) {
    if (isSpolki) {
      result = adoptExtra<SpolkiData>(got.body, spolkiHeld, board.spolki,
                                      [](std::string_view text, int64_t heldMs, SpolkiData& fresh) { return fw::judgeSpolki(text, heldMs, fresh); },
                                      kSpolkiFile, "/spolki.tmp", generatedMs);
    } else if (isHeat) {
      result = adoptExtra<HeatBoards>(got.body, heatHeld, board.heat,
                                      [](std::string_view text, int64_t heldMs, HeatBoards& fresh) { return fw::judgeHeat(text, heldMs, fresh); },
                                      kHeatFile, "/heatmapy.tmp", generatedMs);
    } else {
      result = adoptExtra<CalendarData>(got.body, calendarHeld, board.calendar,
                                        [](std::string_view text, int64_t heldMs, CalendarData& fresh) { return fw::judgeCalendar(text, heldMs, fresh); },
                                        kCalendarFile, "/kalendarz.tmp", generatedMs);
    }
    if (result == fw::FileResult::kNew) etag = got.etag;
    else {
      etag.clear();  // następne pytanie bez If-None-Match: pobierze plik od nowa
      if (got.failure.empty()) got.failure = result == fw::FileResult::kBadFile ? "plik nie przeszedł kontroli formatu, zostaje poprzedni" :
                                             result == fw::FileResult::kStale ? "plik starszy od posiadanego, zostaje poprzedni" : "brak pamięci na wczytanie pliku";
    }
  }
  xSemaphoreTake(boardLock, portMAX_DELAY);
  fetchQueue.extras().answered(which, result, got.status, bytes, utcNowMs(), generatedMs, calendarHeld.get());
  fetchQueue.end(source);
  xSemaphoreGive(boardLock);
  Serial.printf("pobieranie %s: wynik %d, HTTP %d, %u B, wolne po pobraniu %u KB\n", name, static_cast<int>(result), got.status,
                static_cast<unsigned>(bytes), static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
  if (!got.failure.empty()) Serial.printf("pobieranie %s: przyczyna: %s\n", name, got.failure.c_str());
}

// Pliki dodatkowe, którym minął termin, po kolei (dane.json jest już za nami). Najwyżej po razie każdy.
void runExtras() {
  for (int n = 0; n < fw::kExtraFiles; ++n) {
    fw::FetchSource source = fw::FetchSource::kSpolki;
    xSemaphoreTake(boardLock, portMAX_DELAY);
    fetchQueue.extras().setEnabled(fw::ExtraFile::kHeat, heatEnabledNow);
    const bool due = fetchQueue.next(utcNowMs(), false, source);
    xSemaphoreGive(boardLock);
    if (!due) return;
    fetchExtra(source == fw::FetchSource::kSpolki ? fw::ExtraFile::kSpolki
               : source == fw::FetchSource::kHeat ? fw::ExtraFile::kHeat : fw::ExtraFile::kCalendar);
  }
}

void setDenied(bool denied) {
  xSemaphoreTake(boardLock, portMAX_DELAY);
  board.accessDenied = denied;
  xSemaphoreGive(boardLock);
}

// ---------- pobieranie w osobnym zadaniu (drugi rdzeń) ----------
void fetchTask(void*) {
  std::string etag;
  int failures = 0;
  bool firstCycle = true;
  // Pamięć wewnętrzna na kolejnych etapach pierwszego pobrania (Diagnostyka): gdzie znika ok. 40 KB.
  const auto mark = [&](const char* name) {
    if (!firstCycle) return;
    xSemaphoreTake(boardLock, portMAX_DELAY);
    memMark(name);
    xSemaphoreGive(boardLock);
  };
  int64_t dataDueMs = 0;       // UTC, termin następnego dane.json; 0: od razu
  int64_t extrasHoldMs = 0;    // UTC: do tej chwili nie próbujemy plików dodatkowych (brak WiFi, tokenu)
  bool refreshRequested = false;
  for (;;) {
    updateRunPending(config);  // aktualizacja z pilota: to samo zadanie, więc nigdy równolegle z pobieraniem danych
    const int64_t wakeMs = utcNowMs();
    // dane.json ma swój termin; pliki dodatkowe (spolki.json, kalendarz.json) własne i pobierane są po nim, osobnymi połączeniami.
    const bool dataDue = firstCycle || refreshRequested || wakeMs < 0 || wakeMs >= dataDueMs;
    bool extrasRan = false;
    if (!dataDue) {
      xSemaphoreTake(boardLock, portMAX_DELAY);
      fetchQueue.extras().setEnabled(fw::ExtraFile::kHeat, heatEnabledNow);
      const int64_t extraDue = fetchQueue.extras().nextDueMs();
      xSemaphoreGive(boardLock);
      if (!config.token.empty() && extraDue != kNoTime && extraDue <= wakeMs && wakeMs >= extrasHoldMs) {
        if (wifiAcquire(config)) {
          runExtras();
          extrasRan = true;
          wifiRelease();
        }
      }
      if (!extrasRan && extraDue != kNoTime && extraDue <= wakeMs) extrasHoldMs = wakeMs + (config.token.empty() ? 30 : 2) * 60000;
    } else {
      fw::FetchOutcome outcome = fw::FetchOutcome::kRetry;
      netStatus = "LACZE Z WIFI";
      const uint32_t t0 = millis();
      uint32_t tWifi = 0, tClock = 0, tDownload = 0, tParse = 0, tStore = 0;
      const bool online = wifiAcquire(config);
      tWifi = millis() - t0;
      mark("pobieranie 1: po WiFi");
      bool clockReady = false;
      std::string failure;  // przyczyna, gdy pobranie się nie udało (Diagnostyka w pilocie)
      int httpStatus = 0;   // kod HTTP ostatniego pobrania dane.json (0: nie doszło do odpowiedzi)
      fetchNoWifi = !online;
      if (!online) {
        netStatus = "BRAK WIFI: SPRAWDZ HASLO";
        failure = "brak połączenia z WiFi (próba 25 s)";
      } else {
        netStatus = "USTAWIAM CZAS";
        const bool clockOk = syncClock();
        clockReady = clockOk;
        tClock = millis() - t0 - tWifi;
        mark("pobieranie 2: po DNS i SNTP");
        if (clockOk) {  // wpisy dziennika sprzed synchronizacji czasu dostają godzinę (raz na uruchomienie)
          static bool logFilled = false;
          if (!logFilled) {
            logFilled = true;
            pilotFillLogTimes();
          }
        }
        if (clockOk) {
          if (config.token.empty()) {
            outcome = fw::FetchOutcome::kAccessDenied;
            failure = "brak tokenu dostępu do prywatnego repo (portal, sekcja Token)";
          } else {
            tlsLock();  // nigdy dwie sesje TLS naraz
            Download got = downloadData(config.token, etag);
            tlsUnlock();
            tDownload = millis() - t0 - tWifi - tClock;
            mark("pobieranie 3: po TLS i zwolnieniu klienta");
            outcome = got.outcome;
            failure = got.failure;
            if (got.trace.valid) {
              xSemaphoreTake(boardLock, portMAX_DELAY);
              fetchTraceText.assign(fw::describeHeapTrace(got.trace));  // w zarezerwowaną pojemność, bez wymiany bufora
              xSemaphoreGive(boardLock);
            }
            httpStatus = got.status;
            Serial.printf("pobieranie: HTTP %d\n", got.status);
            if (outcome == fw::FetchOutcome::kNewData) {
              std::unique_ptr<BoardData> fresh;
              bool parsed = false;
              const uint32_t p0 = millis();
              {
                ModelInPsram inPsram;
                fresh.reset(new BoardData());
                parsed = parseBoardData(got.body, *fresh) == ParseStatus::kOk;
              }
              tParse = millis() - p0;
              mark("pobieranie 4: po parsowaniu");
              if (parsed) {
                xSemaphoreTake(boardLock, portMAX_DELAY);
                {
                  // Plik bez pogody "teraz" (Open-Meteo milczało) nie zabiera kafla pogody: do kWeatherCarryMaxMs zostaje
                  // poprzednia. Kopia prognozy nocy w PSRAM, nie w pamięci wewnętrznej.
                  ModelInPsram carryInPsram;
                  carryOverWeather(board.weather, fresh->generatedMs, fresh->weather);
                }
                fresh->heat = board.heat;  // pliki dodatkowe nie znikają po wczytaniu nowego dane.json
                fresh->spolki = board.spolki;
                fresh->calendar = board.calendar;
                board = std::move(*fresh);
                if (cache != nullptr) cache->invalidate();
                xSemaphoreGive(boardLock);
                const uint32_t s0 = millis();
                store(got.body);
                tStore = millis() - s0;
                etag = got.etag;
              } else {
                outcome = fw::FetchOutcome::kRetry;
                failure = "plik dane.json z serwera nie przeszedł kontroli formatu";
              }
            }
          }
        } else {
          netStatus = "BRAK CZASU Z SIECI";
          failure = "brak czasu z sieci (NTP)";
        }
      }
      // Pliki dodatkowe po dane.json, w tej samej sesji WiFi, każdy osobnym połączeniem (nigdy równolegle z dane.json).
      if (online && clockReady && !config.token.empty()) {
        runExtras();
        extrasRan = true;
      }
      firstCycle = false;
      if (online) wifiOnlineOnce = true;
      if (online) wifiRelease();
      {
        static bool firstMarked = false;
        if (!firstMarked) {
          firstMarked = true;
          xSemaphoreTake(boardLock, portMAX_DELAY);
          memMark("po pierwszym pobraniu");
          xSemaphoreGive(boardLock);
        }
        // Pamięć po zakończeniu pobierania (po zwolnieniu TLS i WiFi): przy wycieku rośnie z każdym pobraniem.
        char text[250];  // slot dziennika ma 256 B
        snprintf(text, sizeof text,
                 "%lld s od startu: wynik %s (HTTP %d), WiFi %u, czas %u, pobranie %u, parsowanie %u, zapis %u ms; po pobraniu wolne %u KB, "
                 "blok %u KB, najmniej %u KB, stos %u B",
                 static_cast<long long>(millis() / 1000),
                 fw::outcomeLabel(outcome),
                 httpStatus,
                 static_cast<unsigned>(tWifi), static_cast<unsigned>(tClock), static_cast<unsigned>(tDownload),
                 static_cast<unsigned>(tParse), static_cast<unsigned>(tStore),
                 static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                 static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
                 static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
                 static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
        xSemaphoreTake(boardLock, portMAX_DELAY);
        fetchHistory.push(text);
        xSemaphoreGive(boardLock);
      }
      xSemaphoreTake(boardLock, portMAX_DELAY);
      fetchCounter.record(outcome, utcNowMs());
      xSemaphoreGive(boardLock);
      lastFetchState = outcome == fw::FetchOutcome::kNewData         ? 1
                       : outcome == fw::FetchOutcome::kNotModified   ? 2
                       : outcome == fw::FetchOutcome::kAccessDenied  ? 3
                                                                     : 0;
      lastFetchMs = utcNowMs();
      if (outcome == fw::FetchOutcome::kNewData || outcome == fw::FetchOutcome::kNotModified) failure.clear();
      if (!failure.empty()) {  // przyczyna ostatniego błędu zostaje w Diagnostyce także po późniejszych udanych pobraniach
        Serial.printf("pobieranie: przyczyna: %s\n", failure.c_str());
        xSemaphoreTake(boardLock, portMAX_DELAY);
        fetchFailureText.assign(failure);
        xSemaphoreGive(boardLock);
      }
      fetchStackFree = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr));
      if (lastFetchState == 0 || lastFetchState == 3) lastFetchErrorMs = lastFetchMs;
      if (lastFetchState != 0) fetchAnswered = true;
      // Odrzucony albo brakujący token: dane zostają, tablica pokazuje je na żółto.
      if (outcome == fw::FetchOutcome::kAccessDenied) setDenied(true);
      else if (outcome != fw::FetchOutcome::kRetry) setDenied(false);
      failures = outcome == fw::FetchOutcome::kRetry ? failures + 1 : 0;
      int minutes = utcNowMs() < 0 ? 1 : fw::minutesToNextFetch(outcome, failures, config.fetchMinutes);
      if (outcome != fw::FetchOutcome::kRetry && utcNowMs() >= 0) {  // wokół otwarć rynków z paska częściej
        xSemaphoreTake(boardLock, portMAX_DELAY);
        minutes = fw::minutesToNextFetchNearOpens(minutes, utcNowMs(), board);
        xSemaphoreGive(boardLock);
      }
      // Czeka do następnego terminu: dane.json, pliku dodatkowego albo "odśwież teraz" z pilota (powiadomienie budzi od razu).
      dataDueMs = utcNowMs() < 0 ? 0 : utcNowMs() + static_cast<int64_t>(minutes) * 60000;
      if (!extrasRan) extrasHoldMs = utcNowMs() + (config.token.empty() ? 30 : 2) * 60000;
    }
    int64_t waitMs = 60000;
    const int64_t waitFrom = utcNowMs();
    if (waitFrom >= 0) {
      waitMs = dataDueMs - waitFrom;
      xSemaphoreTake(boardLock, portMAX_DELAY);
      int64_t extraDue = fetchQueue.extras().nextDueMs();
      xSemaphoreGive(boardLock);
      if (extraDue != kNoTime) {
        if (extraDue < extrasHoldMs) extraDue = extrasHoldMs;
        if (extraDue - waitFrom < waitMs) waitMs = extraDue - waitFrom;
      }
    }
    if (waitMs < 5000) waitMs = 5000;
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(static_cast<uint32_t>(waitMs)));
    refreshRequested = refreshAsked;
    refreshAsked = false;
  }
}

void wakeFetchTask() {
  if (fetchHandle != nullptr) xTaskNotifyGive(fetchHandle);
}

void refreshNow() {
  refreshAsked = true;
  wakeFetchTask();
}

// Zasoby ekranu F8 tworzone przy pierwszej potrzebie. false: nie ma pamięci, tablica zostaje przy planie.
bool ensureF8() {
  if (f8Ready) return true;
  if (f8Tried || cache == nullptr) return false;
  f8Tried = true;
  void* map = ps_malloc(f8LayersSize());
  void* view = ps_malloc(sizeof(F8View));
  if (map == nullptr || view == nullptr) return false;
  cache->f8 = createF8Layers(map);
  f8View = new (view) F8View();
  planesOk = beginPlanes(config);
  if (!planesOk) Serial.println("BLAD: zadanie samolotow, F8 bez samolotow");
  f8Ready = true;
  return true;
}

void showLines(const char* title, const std::string& l1, const std::string& l2, const std::string& l3,
               const std::string& l4) {
  fw::drawMessage(frame, title, l1, l2, l3, l4);
  panels.show(frame, config.layout, config.colorOrder,
              limitedBrightness(frame, panels.colorBits(), config.settings.brightnessDay,
                                config.settings.powerLimitAmps, config.settings.power));
}

// Adres tablicy w sieci domowej: bieżący, a bez WiFi ostatni znany (oznaczony napisem OSTATNI).
std::string addressLine() {
  const std::string ip = wifiIpText();
  if (!ip.empty()) return "IP " + ip;
  if (!config.lastIp.empty()) return "IP OSTATNI " + config.lastIp;
  return "";
}

void showMessage(const char* line) { showLines("TABLICA", line, "WERSJA " WERSJA, "BOOT 3 S: USTAWIENIA", addressLine()); }

}  // namespace

void setup() {
  // Alokacje od 2 KB (bufory tekstu, wektory danych, JSON pilota) idą do PSRAM zamiast do rzadkiej pamięci wewnętrznej;
  // bufory DMA paneli, stosy zadań i małe obiekty zostają w pamięci wewnętrznej.
  heap_caps_malloc_extmem_enable(2048);
  {
    // Sloty list Diagnostyki i pojemność napisów o stałej długości: raz, w PSRAM, zanim cokolwiek zacznie je zapełniać.
    ModelInPsram inPsram;
    memStages.init(16, 200);
    memHistoryRing.init(kMemHistory, 200);
    fetchHistory.init(5, 256);
    stallLog.init(kStallLog, 256);
    fetchTraceText.reserve(400);
    fetchFailureText.reserve(500);
  }
  memMark("start");
  Serial.begin(115200);
  pilotLogEvent("start");  // dziennik awarii: powod ostatniego restartu, pamiec i czas pracy
  const bool stallRestart = esp_reset_reason() == ESP_RST_SW && stallMagic == fw::kLoopStallMagic;
  const uint32_t stalledSeconds = stallSeconds;
  stallMagic = 0;
  tlsExternal = tlsUseExternalMemory();
  Serial.printf("TLS: bufory mbedTLS w PSRAM: %s\n", tlsExternal ? "tak" : "nie (domyslny alokator)");
  // UART0 nie wstrzymuje programu, gdy nikt nie słucha (inaczej niż natywne USB CDC)
  button.begin();
  loadConfig(config);
  const bool wantsSettings = takeBootNote("portal") != 0;
  panelsStarted = panels.begin(config.driver, config.panelMemory);
  // Zmiana sieci nie jest już cofana samoczynnie (6.12.2026): zostaje po starszej wersji tylko znacznik do skasowania.
  takeBootNote("wifiwrot");
  if (networkTrialPending()) endNetworkTrial();
  memMark("po panelach");
  if (!panelsStarted) Serial.println("BLAD: brak pamieci na bufory paneli");
  {
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    updatePending = esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
                    state == ESP_OTA_IMG_PENDING_VERIFY;
    rolledBack = esp_ota_get_last_invalid_partition() != nullptr;
    if (rolledBack) Serial.println("OTA: poprzednia aktualizacja zostala odrzucona (powrot do starszej wersji)");
    if (updatePending) Serial.println("OTA: nowa wersja czeka na potwierdzenie (restart przywroci poprzednia)");
  }
  // Szacunek prądu liczony dla głębi koloru, której faktycznie używają panele.
  config.settings.colorBits = panels.colorBits();
  config.settings.power = calibratedPower(config.wattsBlack, config.wattsGray, config.settings.colorBits);
  config.settings = sanitized(config.settings);
  if (wantsSettings || !config.hasWifi()) runPortal(config, panels, button);

  if (!LittleFS.begin(true)) Serial.println("BLAD: pamiec plikow");
  if (!drawingBegin()) Serial.println("BLAD: rysowanie (blokada)");
  {
    ModelInPsram inPsram;
    parseBoardData(readStored(), board);  // po zaniku prądu ostatnie dane od razu
    // Ostatnie dobre pliki dodatkowe z pamięci nieulotnej (jeszcze przed utworzeniem blokad: nic innego nie działa).
    const std::string storedSpolki = readStored(kSpolkiFile);
    if (!storedSpolki.empty()) {
      std::unique_ptr<SpolkiData> held(new (std::nothrow) SpolkiData());
      if (held && fw::judgeSpolki(storedSpolki, kNoTime, *held) == fw::LoadVerdict::kAccepted) {
        fetchQueue.extras().restored(fw::ExtraFile::kSpolki, held->generatedMs, static_cast<uint32_t>(storedSpolki.size()));
        board.spolki = held.get();
        spolkiHeld = std::move(held);
      }
    }
    const std::string storedHeat = readStored(kHeatFile);
    if (!storedHeat.empty()) {
      std::unique_ptr<HeatBoards> held(new (std::nothrow) HeatBoards());
      if (held && fw::judgeHeat(storedHeat, kNoTime, *held) == fw::LoadVerdict::kAccepted) {
        fetchQueue.extras().restored(fw::ExtraFile::kHeat, held->generatedMs, static_cast<uint32_t>(storedHeat.size()));
        board.heat = held.get();
        heatHeld = std::move(held);
      }
    }
    const std::string storedCalendar = readStored(kCalendarFile);
    if (!storedCalendar.empty()) {
      std::unique_ptr<CalendarData> held(new (std::nothrow) CalendarData());
      if (held && fw::judgeCalendar(storedCalendar, kNoTime, *held) == fw::LoadVerdict::kAccepted) {
        fetchQueue.extras().restored(fw::ExtraFile::kCalendar, held->generatedMs, static_cast<uint32_t>(storedCalendar.size()));
        board.calendar = held.get();
        calendarHeld = std::move(held);
      }
    }
  }
  void* memory = ps_malloc(sizeof(RenderCache));
  if (memory != nullptr) cache = new (memory) RenderCache();
  if (cache != nullptr) {
    void* layers = ps_malloc(xmasLayersSize());
    if (layers != nullptr) cache->xmas = createXmasLayers(layers);
    void* fractal = ps_malloc(mandelbrotLayersSize());
    if (fractal != nullptr) cache->mandelbrot = createMandelbrotLayers(fractal);
    // Mandelbrot liczy się na obu rdzeniach; bez drugiego zadania po prostu wolniej.
    if (cache->mandelbrot != nullptr && beginSecondCore()) setMandelbrotRunner(*cache->mandelbrot, &runOnBothCores);
  }
  memMark("po pamieci podrecznej");
  boardLock = xSemaphoreCreateMutex();
  if (!beginLink()) Serial.println("BLAD: brak pamieci na blokady sieci");
  if (!beginRemote()) Serial.println("BLAD: brak pamieci na stan pilota");
  remoteRestoreChoice(config.settings);  // wybór ekranu z pilota przeżywa restart
  remoteInitPlan(config.settings.schedule.plan);  // plan własny z pamięci nieulotnej (blob "planu")
  remoteInitContent(config.settings.custom);      // własny napis i odliczania (klucze "napis", "odlicz")
  {
    ModelInPsram inPsram;
    frameAlarms = new FrameAlarms();
    AlarmConfig alarms;
    loadAlarms(alarms);  // progi alarmów cen (klucz "alarmy")
    remoteInitAlarms(alarms);
  }
  f8TrialPending = takeBootNote("f8") != 0 && config.settings.f8Enabled;
  updateBegin(wakeFetchTask);
  memMark("po lacznosci i pilocie (stan)");
  xTaskCreatePinnedToCore(fetchTask, "pobieranie", fw::kStackFetch, nullptr, 1, &fetchHandle, 0);
  // Pilot z telefonu (próba, domyślnie wyłączona): serwer w sieci domowej i stałe WiFi.
  if (config.settings.remoteEnabled && config.hasWifi() && !beginPilot(config, &frame, refreshNow)) {
    Serial.println("BLAD: pilot sie nie uruchomil");
  }
  memMark("po starcie pilota");
  if (stallRestart) pilotLogEvent(fw::loopStallLogText(stalledSeconds, rolledBack).c_str());
  // Nadzór pętli rysowania startuje dopiero tutaj (portal i start paneli mają własne długie operacje),
  // a liczy dopiero od pierwszego obiegu loop().
  {
    static esp_timer_handle_t timer = nullptr;
    const esp_timer_create_args_t args = {loopWatchdogTick, nullptr, ESP_TIMER_TASK, "nadzor_petli", false};
    if (esp_timer_create(&args, &timer) != ESP_OK || esp_timer_start_periodic(timer, 1000000) != ESP_OK) {
      Serial.println("BLAD: nadzor petli rysowania nie wystartowal");
    }
  }
}

void loop() {
  loopBeats = loopBeats + 1;
  uint32_t started = millis();
  uint32_t startedUs = micros();
  if (button.poll() == Press::kLong) {
    setBootNote("portal", 1);
    showMessage("PUSC PRZYCISK");
    while (button.held()) delay(20);
    ESP.restart();
  }

  const int64_t now = utcNowMs();
  if (now < 0) {
    showMessage(const_cast<const char*>(netStatus));
    delay(250);
    return;
  }

  // Ustawienia z planem własnym z pilota (zmienia się w czasie pracy, zapis w pamięci nieulotnej): kopia co obieg, bez alokacji.
  Settings liveSettings = config.settings;
  uint32_t planVersion = 0;
  remoteGetPlan(liveSettings.schedule.plan, &planVersion);
  remoteGetContent(liveSettings.custom);
  const Settings& settings = liveSettings;
  // Raz po starcie, gdy pilot jest włączony: adres, pod którym wejdzie telefon (gdy tablica.local nie działa).
  static bool addressShown = false;
  if (!addressShown && settings.remoteEnabled) {
    addressShown = true;
    const std::string ip = wifiIpText();
    if (!ip.empty()) {
      showLines("PILOT", "TABLICA.LOCAL ALBO", "HTTP://" + ip, "WERSJA " WERSJA, "");
      delay(6000);
      // To celowe czekanie (ekran z adresem), a nie zacięcie: nie liczy się do czasu klatki.
      started = millis();
      startedUs = micros();
    }
  }
  if (f8TrialPending) {  // próba z portalu: 5 minut F8 jak z pilota
    f8TrialPending = false;
    remoteApply(Command{CommandKind::kF8Trial, 0, 0}, now, settings);
  }
  // Wybór ekranu z pilota zależy od danych (heat mapy): stan danych co obieg, a wybór bez danych wraca do NOTOWAN.
  ChoiceAvailability choiceAvail;
  heatEnabledNow = settings.heatEnabled;
  {
    xSemaphoreTake(boardLock, portMAX_DELAY);
    // Pliki dodatkowe są pobierane osobno: "nie wiadomo" trwa do pierwszej odpowiedzi o tym pliku (albo do odmowy dostępu).
    choiceAvail = choiceAvailability(board, fetchQueue.extras().settled(fw::ExtraFile::kHeat) || lastFetchState == 3, fetchQueue.extras().settled(fw::ExtraFile::kSpolki) || lastFetchState == 3,
                                     fetchQueue.extras().settled(fw::ExtraFile::kCalendar) || lastFetchState == 3);
    xSemaphoreGive(boardLock);
  }
  {
    const DrawingStats drawStats = drawingStats();  // rysowanie: pamięć na płótno i rysunek zapisany do pokazania na stałe
    choiceAvail.drawingReady = drawStats.ready;
    choiceAvail.drawingPinned = drawStats.pinned >= 0 ? 1 : 0;
  }
  choiceAvail.customPages = customPages(settings.custom, now);  // napis i trwające odliczania (C5)
  remoteSetAvailability(choiceAvail);
  if (remoteValidateChoice(settings)) remoteSaveChoice();
  const Remote remote = remoteGet(now);
  Settings drawing = withRemote(settings, remote);
  // Automatyczna jasność (domyślnie wyłączona): odczyt czujnika, wygładzanie i krzywa w rdzeniu.
  static LightController lightControl;
  static int64_t lightUpdatedMs = 0;
  static double lastBrightness = 0;
  static double requestedBrightness = 0;  // jasność przed ogranicznikiem prądu (do pilota: "ograniczone do X%")
  const double lux = lightSensorPoll(settings.autoBrightness);
  if (lux >= 0 && now - lightUpdatedMs >= 1000) {  // raz na sekundę
    lightUpdatedMs = now;
    lightControl.update(now, lux, estimateSelfLux(frame, lastBrightness, settings), settings);
  }
  const AutoLight autoLight = lightControl.state(now, settings);
  const Shown shown = resolve(remote, now, settings, autoLight, choiceAvail);
  applyPlanView(drawing, shown);  // plansza heat i widok kalendarza z planu własnego
  Screen screen = shown.screen;
  if (screen == Screen::kWarsaw && !ensureF8()) screen = shown.planned;  // bez pamięci F8 nie ruszamy
  const bool blanking = updateBlanking();  // aktualizacja z pilota pisze do pamięci programu: panele czarne
  const bool showPlanes = screen == Screen::kWarsaw && !blanking;
  static bool planesAsked = false;
  if (planesAsked != (showPlanes && planesOk)) {
    planesAsked = showPlanes && planesOk;
    planesWanted(planesAsked);
  }
  if (cache != nullptr) {
    if (showPlanes) planesView(now, *f8View);
    cache->f8View = showPlanes ? f8View : nullptr;
  }
  // Zegar animacji rusza od zera przy każdym nowym pokazie ekranu.
  static int64_t shownSince = 0;
  static Screen shownScreen = Screen::kDay;
  static uint32_t screenStarted = 0;
  if (shown.startMs != shownSince || screen != shownScreen) {
    shownSince = shown.startMs;
    shownScreen = screen;
    screenStarted = millis();
  }
  const std::string pin = pilotPin();
  char updateDigits[5] = {};
  const bool showUpdateCode = !blanking && pin.empty() && updateCode(updateDigits);
  double brightness = shown.brightness;
  const uint32_t phaseLockUs = micros();
  xSemaphoreTake(boardLock, portMAX_DELAY);
  const uint32_t phaseRenderUs = micros();
  const uint32_t animAt = millis();  // chwila próbkowania zegara animacji: od niej liczymy sen do następnej diody paska
  const int64_t animMs = static_cast<int64_t>(animAt - screenStarted);
  const int64_t frameWait0 = frameWaitMs(screen, settings, animMs);  // ile klatka ma trwać (potem liczone od nowa po rysowaniu)
  if (frameAlarms != nullptr) {  // ocena progów i banery: pod blokadą danych (kolejność blokad: dane, potem pilot)
    remoteUpdateAlarms(board, now, frameAlarms->banners, frameAlarms->status);
    board.alarms = &frameAlarms->banners;
  }
  if (blanking) {
    frame.clear();
    brightness = 0;
  } else if (showUpdateCode) {  // potwierdzenie aktualizacji: kod widzi tylko ktoś przy tablicy
    char line[16];
    snprintf(line, sizeof line, "KOD %s", updateDigits);
    fw::drawMessage(frame, "AKTUALIZACJA", line, "WPISZ GO W TELEFONIE", "WAZNY 1 MINUTE");
    if (brightness < 40) brightness = 40;
  } else if (!pin.empty()) {  // parowanie telefonu: PIN zamiast ekranu
    fw::drawMessage(frame, "PILOT", "PIN " + pin, "WPISZ GO W TELEFONIE", "WAZNY 2 MINUTY");
    if (brightness < 40) brightness = 40;
  } else if (screen == Screen::kDrawing) {
    // Rysowanie: piksele z usługi pod jej mutexem (krótko, bez czekania na zapis rysunku). Bez blokady zostaje poprzednia klatka.
    if (drawingTryLock(5)) {
      board.drawingPixels = drawingPixels(shown.timed);
      renderScreen(frame, screen, screenTimeMs(remote, screen, now), animMs, board, drawing, cache);
      board.drawingPixels = nullptr;
      drawingUnlock();
    }
  } else {
    renderScreen(frame, screen, screenTimeMs(remote, screen, now), animMs, board, drawing, cache);
  }
  drawingSetShown(screen == Screen::kDrawing && shown.timed && pin.empty() && !blanking && !showUpdateCode);
  board.alarms = nullptr;
  // Wolna chwila klatki: długie obliczenia następnych ekranów (mapa na następną minutę, niebo F5) po jednym wierszu, dopóki
  // zmieści się kolejny wiersz (oszacowanie z poprzedniego) przed końcem klatki. Ekrany z paskiem mają mało luzu: tam nic
  // się nie zmieści i pasek zostaje równy. Poza tymi ekranami nic nie liczy się w jednej klatce po wejściu na ekran.
  if (!blanking && cache != nullptr) {
    static uint32_t rowUs = 20000;  // oszacowanie czasu jednego kawałka (najdłuższy dotąd, zaczynamy ostrożnie)
    const uint32_t frameBudgetUs = static_cast<uint32_t>(frameWait0) * 1000;
    while (micros() - phaseRenderUs + rowUs + 5000 < frameBudgetUs) {
      const uint32_t stepStart = micros();
      if (!prewarmCaches(settings, board, now, cache)) break;
      const uint32_t took = micros() - stepStart;
      rowUs = took > rowUs / 2 ? (took > rowUs ? took : rowUs - (rowUs - took) / 8) : rowUs - rowUs / 8;
      if (rowUs < 2000) rowUs = 2000;
    }
  }
  xSemaphoreGive(boardLock);
  const uint32_t phaseRenderEndUs = micros();
  // Brak WiFi: mała pomarańczowa ikona w wolnym rogu każdego ekranu, dopiero po 60 s ciągłego braku. Pilot trzyma
  // stałe WiFi, więc jego zerwanie liczy się od razu; bez pilota liczy się nieudane połączenie przy ostatnim pobraniu.
  static NoWifiTimer noWifiTimer;
  const bool wifiLost = fetchNoWifi || (settings.remoteEnabled && !wifiConnected());
  if (noWifiTimer.update(wifiLost, millis()) && pin.empty() && !blanking && !showUpdateCode) {
    xSemaphoreTake(boardLock, portMAX_DELAY);  // ikona na ekranie Dzień zależy od danych pogody
    drawNoWifiIcon(frame, screen, millis(), &board);
    xSemaphoreGive(boardLock);
  }

  requestedBrightness = brightness;
  brightness = limitedBrightness(frame, settings.colorBits, brightness, settings.powerLimitAmps, settings.power);
  lastBrightness = brightness;
  // Dithering tylko na gradientach nieba (F5 i Księżyc i niebo); mapa i ekran dzienny bez, żeby nie było jasnych kropek.
  const uint32_t showStartUs = micros();
  panels.show(frame, config.layout, config.colorOrder, brightness, screen == Screen::kXmas || screen == Screen::kSky);
  const uint32_t phaseShowEndUs = micros();

  // Nowa wersja po aktualizacji: potwierdzenie dopiero po kilku minutach stabilnej pracy (panele, WiFi).
  ++framesDrawn;
  if (updatePending) {
    fw::ConfirmInputs inputs;
    inputs.uptimeMs = millis();
    inputs.panelsStarted = panelsStarted;
    inputs.frames = framesDrawn;
    inputs.wifiAnswered = fetchAnswered;
    if (fw::readyToConfirm(inputs) && esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
      updatePending = false;
      Serial.println("OTA: nowa wersja potwierdzona jako dobra");
    }
  }

  // Raz na sekundę stan dla strony pilota.
  static uint32_t statusSent = 0;
  if (settings.remoteEnabled && millis() - statusSent >= 1000) {
    statusSent = millis();
    // Jeden stały obiekt stanu: co sekundę wypełniany od nowa, bez zwalniania i alokowania napisów i list (wcześniej nowy
    // obiekt z kilkudziesięcioma małymi blokami przy każdym obiegu rozdrabniał pamięć wewnętrzną).
    static fw::PilotStatus& status = *[]() {
      ModelInPsram inPsram;  // obiekt i wszystkie jego listy wierszy od razu w PSRAM, z zarezerwowaną pojemnością
      auto* created = new fw::PilotStatus();
      created->reserveDiagnostics();
      return created;
    }();
    status.recycle();
    status.version = WERSJA;
    status.screen = static_cast<int>(screen);
    status.manual = shown.manual;
    status.manualUntilMs = shown.manual && shown.endMs != kUntilCancelled ? shown.endMs : -1;
    status.brightness = brightness;
    status.brightnessDelta = remote.brightnessDelta;
    status.sunBrightness = sunBrightnessOn(remote, settings);
    status.sunMode = remote.sunMode;
    status.changeColors = drawing.changePalette;
    status.blankUntilMs = remote.blank && remote.blankUntilMs != kUntilCancelled ? remote.blankUntilMs : 0;
    status.cinemaUntilMs = remote.cinemaUntilMs;
    status.showUntilMs = shown.show ? remote.showUntilMs : 0;
    status.pinnedCountry = remote.pinCountry;
    status.pinUntilMs = remote.pinCountry >= 0 ? remote.pinUntilMs : 0;
    status.tickerPaused = remote.tickerPaused;
    status.tickerSpeed = remote.tickerSpeed;
    status.tickerUntilMs = remote.tickerUntilMs;
    status.sliderPercent = remote.brightnessSet;
    status.sliderUntilMs = remote.brightnessSet >= 0 ? remote.brightnessUntilMs : 0;
    status.unlockUntilMs = remote.unlockUntilMs;
    status.requestedBrightness = requestedBrightness;
    status.currentLimitAmps = effectiveLimitAmps(settings.powerLimitAmps);
    status.timeShifted = remote.timeShifted;
    status.viewTimeMs = viewTimeMs(remote, now);
    status.timeDirection = remote.timeDirection;
    status.timeRate = remote.timeRate;
    status.timeUntilMs = remote.timeShifted ? remote.timeUntilMs : 0;
    status.ampsAt100 = estimateAmps(frame, settings.colorBits, 100, settings.power);
    status.idleAmps = settings.power.idleAmps;
    {
      // Średnia z próbek co 1 s (model, nie pomiar): zasila rachunek kWh i zł na stronie pilota.
      static double ampsSum = 0;
      static int64_t ampsCount = 0;
      status.nowAmps = estimateAmps(frame, settings.colorBits, brightness, settings.power);
      ampsSum += status.nowAmps;
      ++ampsCount;
      status.avgAmps = ampsSum / static_cast<double>(ampsCount);
      status.avgSeconds = ampsCount;
    }
    status.blank = shown.blank;
    status.palette = shown.palette;
    status.heatBoard = shown.heatBoard;
    status.planOwn = settings.schedule.plan.enabled;
    status.planVersion = planVersion;
    status.custom = settings.custom;
    status.textStripUntilMs = remote.textStripUntilMs;
    if (frameAlarms != nullptr) status.alarms = frameAlarms->status;
    status.choice = remote.choice;
    status.choiceLost = remote.choiceLost;
    status.choiceLostEntry = remote.choiceLostEntry;
    status.timedChoice = remote.timedChoice;
    status.timedChoiceUntilMs = remote.timedChoice >= 0 ? remote.timedUntilMs : 0;
    for (int i = 0; i < kChoiceEntries; ++i) status.choiceState[i] = static_cast<int>(choiceStatus(i, settings, choiceAvail));
    status.lastFetchMs = lastFetchMs;
    status.lastFetchState = lastFetchState;
    status.fetchErrorMs = lastFetchErrorMs;
    status.slot = esp_ota_get_running_partition()->label;
    status.updatePending = updatePending;
    status.confirmSeconds = updatePending ? fw::secondsToConfirm(millis()) : 0;
    status.rolledBack = rolledBack;
    status.networkReverted = networkReverted;
    status.largestInternal = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    status.fetchStackFree = fetchStackFree;
    xSemaphoreTake(boardLock, portMAX_DELAY);
    status.fetchToday = fetchCounter.today(now);
    status.fetchYesterday = fetchCounter.yesterday(now);
    xSemaphoreGive(boardLock);
    status.tlsExternal = tlsExternal;
    {
      const TlsAllocStats tls = tlsAllocStats();
      char text[120];
      snprintf(text, sizeof text, "wywolan %u, do PSRAM %u (%u KB), duze w pamieci wewnetrznej %u",
               static_cast<unsigned>(tls.calls), static_cast<unsigned>(tls.external),
               static_cast<unsigned>(tls.externalBytes / 1024), static_cast<unsigned>(tls.internalLarge));
      status.tlsAllocStats = text;
    }
    status.lux = lux;
    status.autoPercent = autoLight.valid ? autoLight.percent : -1;
    status.frameMs = frameMsMax;
    for (int i = 0; i < kScreenCount; ++i) {
      const ScreenStats& st = screenStats[i];
      if (st.frames == 0) continue;
      fw::ScreenTiming t;
      t.screen = i;
      t.frames = st.frames;
      t.avgUs = static_cast<uint32_t>(st.totalUs / st.frames);
      t.maxUs = st.maxUs;
      t.showAvgUs = static_cast<uint32_t>(st.showUs / st.frames);
      t.stackFree = st.stackFree;
      status.screenTimings.push_back(t);
    }
    frameMsMax = 0;
    for (size_t i = 0; i < stallLog.size(); ++i) status.stalls.push_back(stallLog.at(i));
    status.stallCount = stallLog.total();
    {
      xSemaphoreTake(boardLock, portMAX_DELAY);  // memStage pisze też zadanie pobierania
      static uint32_t lastMemMs = 0;
      if (memHistoryRing.total() == 0 || millis() - lastMemMs >= 600000) {
        lastMemMs = millis();
        char line[200];
        const int head = snprintf(line, sizeof line, "%lu min od startu: ", static_cast<unsigned long>(millis() / 60000));
        if (head > 0 && static_cast<size_t>(head) < sizeof line) memTextInto(line + head, sizeof line - static_cast<size_t>(head));
        memHistoryRing.push(line);
      }
      for (size_t i = 0; i < memHistoryRing.size(); ++i) status.memHistory.push_back(memHistoryRing.at(i));
      for (size_t i = 0; i < memStages.size(); ++i) status.memStages.push_back(memStages.at(i));
      xSemaphoreGive(boardLock);
      // Rozmiary z tych samych stałych, co xTaskCreate (stosy.h); httpd to zadanie esp_http_server.
      static const struct {
        const char* name;
        int size;
      } tasks[] = {{"loopTask", fw::kStackLoop},   {"pobieranie", fw::kStackFetch}, {"nadzor", fw::kStackSupervisor},
                   {"pilot", fw::kStackPilot},     {"httpd", fw::kStackHttpd},       {"liczenie", fw::kStackCompute},
                   {"samoloty", fw::kStackPlanes}};
      for (const auto& t : tasks) {
        TaskHandle_t handle = xTaskGetHandle(t.name);
        if (handle == nullptr) continue;
        char stackLine[96];
        fw::taskStackLineInto(stackLine, sizeof stackLine, t.name, t.size, static_cast<uint32_t>(uxTaskGetStackHighWaterMark(handle)));
        status.taskStacks.push_back(stackLine);
      }
    }
    {
      char text[200];
      snprintf(text, sizeof text, "tryb %d (%s), %d bitów na kolor, %d bufor(y), bufory DMA zajęły %u KB pamięci wewnętrznej%s",
               panels.memoryMode(), fw::panelMemoryName(panels.memoryMode()), panels.colorBits(), panels.buffers(),
               static_cast<unsigned>(panels.dmaBytes() / 1024),
               panels.fellBackTo6Bits() ? "; UWAGA: wybranego trybu nie dało się uruchomić, jest zapasowe 6 bitów" : "");
      status.panelMode = text;
    }
    status.panelDrawUs = panels.lastDrawUs();
    status.panelFlipUs = panels.lastFlipUs();
    status.panelChanged = panels.lastChanged();
    status.amps = estimateAmps(frame, settings.colorBits, brightness, settings.power);
    status.f8Enabled = settings.f8Enabled;
    xSemaphoreTake(boardLock, portMAX_DELAY);
    status.dataGeneratedMs = board.generatedMs == kNoTime ? 0 : board.generatedMs;
    // Listy z danych (kwarantanna, spółki, kalendarz) zmieniają się najwyżej przy pobraniu: odświeżamy co 10 s, a nie co sekundę.
    static uint32_t slowListsMs = 0;
    status.calendarLoaded = board.calendar != nullptr;
    status.spolkiLoaded = board.spolki != nullptr;
    if (slowListsMs == 0 || millis() - slowListsMs >= 10000) {
      slowListsMs = millis() | 1;
      status.quarantine = fw::quarantineEntries(board);
      status.seriesNotes = board.seriesNotes;
      fw::fillCalendarStatus(board, status, utcNowMs());
      fw::fillSpolkiStatus(board, status);
    }
    status.heatFetch = fw::fileFetchStatus(fetchQueue.extras().info(fw::ExtraFile::kHeat));
    status.heatLoaded = board.heat != nullptr;
    status.heatEnabled = settings.heatEnabled;
    {
      const DrawingStats drawStats = drawingStats();
      status.drawSession = drawStats.session;
      status.drawSaved = drawStats.saved;
      status.drawPinned = drawStats.pinned;
      status.drawUndo = drawStats.undo;
    }
    status.spolkiFetch = fw::fileFetchStatus(fetchQueue.extras().info(fw::ExtraFile::kSpolki));
    status.calendarFetch = fw::fileFetchStatus(fetchQueue.extras().info(fw::ExtraFile::kCalendar));
    status.accessDenied = board.accessDenied;
    status.fetchFailure = fetchFailureText;
    status.fetchTrace = fetchTraceText;
    for (size_t i = 0; i < fetchHistory.size(); ++i) status.fetchHistory.push_back(fetchHistory.at(i));
    xSemaphoreGive(boardLock);
    pilotReport(status);
  }

  // Tempo klatek wybiera rdzeń (core/render: frameWaitMs): ekrany z paskiem budzą się na granicach diod paska.
  const uint32_t spent = millis() - started;
  const int64_t frameWait = frameWaitMs(screen, settings, animMs);  // od chwili animAt
  {
    const uint32_t nowUs = micros();
    ScreenStats& st = screenStats[static_cast<int>(screen) < kScreenCount ? static_cast<int>(screen) : 0];
    st.frames = st.frames + 1;
    st.totalUs = st.totalUs + (nowUs - startedUs);
    st.showUs = st.showUs + (nowUs - showStartUs);  // przybliżenie: panele plus to, co po nich (dziennik, potwierdzenie)
    if (nowUs - startedUs > st.maxUs) st.maxUs = nowUs - startedUs;
    // Najmniejszy zapas stosu loopTask spada tylko w klatce, która poszła głębiej niż dotąd: zapisujemy, który to ekran.
    static uint32_t lowestStack = 0xFFFFFFFFu;
    const uint32_t stackNow = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr));
    if (stackNow < lowestStack) {
      lowestStack = stackNow;
      st.stackFree = stackNow;
    }
  }
  if (static_cast<int>(spent) > frameMsMax) frameMsMax = static_cast<int>(spent);
  if (spent >= 1000) {  // zacięcie: zapisujemy, na którym etapie klatka stała (Diagnostyka)
    char text[220];
    snprintf(text, sizeof text, "%lld s od startu, ekran %d, klatka %u ms: blokada %u, rysowanie %u, panele %u, reszta %u ms, poprzednie uśpienie spóźnione o %u ms",
             static_cast<long long>(millis() / 1000), static_cast<int>(screen), static_cast<unsigned>(spent),
             static_cast<unsigned>((phaseRenderUs - phaseLockUs) / 1000), static_cast<unsigned>((phaseRenderEndUs - phaseRenderUs) / 1000),
             static_cast<unsigned>((phaseShowEndUs - showStartUs) / 1000),
             static_cast<unsigned>(spent - (phaseShowEndUs - startedUs) / 1000), static_cast<unsigned>(lastSleepLateMs));
    stallLog.push(text);
  }
  static uint32_t reported = 0;
  if (millis() - reported > 60000) {
    reported = millis();
    Serial.printf("klatka %u ms, ekran %d, jasnosc %.0f%%, wolna pamiec %u B (wewnetrzna najmniej %u B)\n",
                  static_cast<unsigned>(spent), static_cast<int>(screen), brightness,
                  static_cast<unsigned>(ESP.getFreeHeap()),
                  static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
  }
  const uint32_t sinceAnim = millis() - animAt;
  const uint32_t wanted = frameWait > static_cast<int64_t>(sinceAnim) ? static_cast<uint32_t>(frameWait - sinceAnim) : 1;
  const uint32_t sleepStart = millis();
  delay(wanted);
  const uint32_t slept = millis() - sleepStart;
  lastSleepLateMs = slept > wanted ? slept - wanted : 0;  // spóźnienie obudzenia: zadanie rysowania czekało na procesor
}
