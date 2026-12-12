#include "frame_report.h"

using namespace tablica;
using namespace tablica::app;

namespace tablica {
namespace app {

void reportStatus(const FrameReport& in) {
  const auto& settings = in.settings;
  const auto& drawing = in.drawing;
  const auto& remote = in.remote;
  const auto& shown = in.shown;
  const auto& autoLight = in.autoLight;
  const auto& choiceAvail = in.choiceAvail;
  const auto screen = in.screen;
  const auto now = in.now;
  const auto brightness = in.brightness;
  const auto requestedBrightness = in.requestedBrightness;
  const auto lux = in.lux;
  const auto planVersion = in.planVersion;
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
}

void recordFrame(const FrameTiming& in, Screen screen, double brightness) {
  const uint32_t spent = in.spent;
  const uint32_t started = in.started;
  const uint32_t startedUs = in.startedUs;
  const uint32_t phaseLockUs = in.phaseLockUs;
  const uint32_t phaseRenderUs = in.phaseRenderUs;
  const uint32_t phaseRenderEndUs = in.phaseRenderEndUs;
  const uint32_t showStartUs = in.showStartUs;
  const uint32_t phaseShowEndUs = in.phaseShowEndUs;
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
}

}  // namespace app
}  // namespace tablica
