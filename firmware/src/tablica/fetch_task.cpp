#include "fetch_task.h"

using namespace tablica;
using namespace tablica::app;

namespace tablica {
namespace app {

// ---------- ostatni dobry plik w pamięci nieulotnej ----------
std::string readStored(const char* path) {
  File file = LittleFS.open(path, "r");
  if (!file) return {};
  std::string text(file.size(), '\0');
  const std::size_t got = file.read(reinterpret_cast<uint8_t*>(&text[0]), text.size());
  file.close();
  text.resize(got);
  return text;
}

void store(const std::string& text, const char* path, const char* tmp) {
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

}  // namespace app
}  // namespace tablica
