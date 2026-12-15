// Program tablicy: rysuje ekrany z tego samego rdzenia co symulator, pobiera dane w tle,
// pilnuje limitu prądu. Przytrzymany BOOT (3 s) otwiera ustawienia na telefonie.
#include "app_state.h"
#include "fetch_task.h"
#include "frame_loop.h"

using namespace tablica;
using namespace tablica::app;

SET_LOOP_TASK_STACK_SIZE(tablica::fw::kStackLoop);

// Samoczynny powrót po nieudanej aktualizacji OTA (docs/11_odpornosc.md, punkt 3). Bez tego Arduino
// potwierdza nowy program od razu przy starcie. Tu potwierdza go dopiero loop() po kilku minutach pracy.
#ifdef CONFIG_APP_ROLLBACK_ENABLE
extern "C" bool verifyRollbackLater() { return true; }
#else
#error "Biblioteki Arduino bez CONFIG_APP_ROLLBACK_ENABLE: powrot po nieudanej aktualizacji nie zadziala (docs/11_odpornosc.md)"
#endif  // rysowanie i czytanie pliku mają głębsze wywołania niż zwykły szkic

namespace {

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
}  // namespace

namespace tablica {
namespace app {

void confirmUpdate() {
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
}

}  // namespace app
}  // namespace tablica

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

void loop() { runFrame(); }
