#include "pilot_serwer.h"

#include "pilot_stan.h"
#include "pilot_trasy.h"

using namespace tablica;
using namespace tablica::pilot_detail;

namespace {

// Jedno zadanie serwera obsługuje wszystkie połączenia po kolei, więc zapytanie bieżące jest zmienną globalną.
using Handler = void (*)();

esp_err_t dispatch(httpd_req_t* request) {
  req = request;
  noteRequestStart();
  reinterpret_cast<Handler>(request->user_ctx)();
  noteRequestEnd();
  return ESP_OK;
}

esp_err_t notFound(httpd_req_t* request, httpd_err_code_t) {
  req = request;
  noteRequestStart();
  sendJson(404, "{\"blad\":\"nie ma\"}");
  noteRequestEnd();
  return ESP_OK;
}

bool startHttpServer() {
  struct Route {
    const char* uri;
    httpd_method_t method;
    Handler handler;
  };
  static const Route kRoutes[] = {
      {"/", HTTP_GET, handlePage},
      {"/pilot.css", HTTP_GET, handleCss},
      {"/pilot.js", HTTP_GET, handleJs},
      {"/manifest.webmanifest", HTTP_GET, handleManifest},
      {"/ikona.png", HTTP_GET, handleIcon},
      {"/plan.js", HTTP_GET, handlePlanJs},
      {"/rysuj.js", HTTP_GET, handleDrawJs},
      {"/napis.js", HTTP_GET, handleTextJs},
      {"/alarmy.js", HTTP_GET, handleAlarmsJs},
      {"/api/alarmy", HTTP_GET, handleAlarmsGet},
      {"/akt.js", HTTP_GET, handleUpdateJs},
      {"/api/akt", HTTP_GET, handleUpdateGet},
      {"/samotest.js", HTTP_GET, handleSelfTestJs},
      {"/api/samotest", HTTP_GET, handleSelfTest},
      {"/api/rysuj", HTTP_POST, handleDrawPacket},
      {"/api/rysuj/sesja", HTTP_POST, handleDrawSession},
      {"/api/plotno", HTTP_GET, handleCanvas},
      {"/api/rysunki", HTTP_GET, handleDrawList},
      {"/api/rysunki/zapisz", HTTP_POST, handleDrawSave},
      {"/api/rysunki/otworz", HTTP_POST, handleDrawOpen},
      {"/api/rysunki/usun", HTTP_POST, handleDrawDelete},
      {"/api/rysunki/stale", HTTP_POST, handleDrawPin},
      {"/api/plan", HTTP_GET, handlePlanGet},
      {"/api/plan", HTTP_POST, handlePlanSave},
      {"/api/plan/podglad", HTTP_POST, handlePlanPreview},
      {"/api/plan/domyslny", HTTP_POST, handlePlanDefault},
      {"/api/stan", HTTP_GET, handleStatus},
    {"/api/diagnostyka", HTTP_GET, handleDiagnostics},
      {"/api/klatka", HTTP_GET, handleFrame},
      {"/api/polecenie", HTTP_POST, handleCommand},
      {"/api/odswiez", HTTP_POST, handleRefresh},
      {"/api/pin", HTTP_POST, handleShowPin},
      {"/api/paruj", HTTP_POST, handlePair},
      {"/api/wyloguj", HTTP_POST, handleLogoutAll},
  };
  // Każda trasa zajmuje miejsce w tablicy serwera (pamięć wewnętrzna), więc nie rośnie bez zastanowienia.
  // Zgodność tras ze stroną pilnuje tests/pilot_js/trasy.test.js.
  static_assert(sizeof kRoutes / sizeof kRoutes[0] <= 40, "za duzo tras serwera pilota");
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 80;
  cfg.stack_size = fw::kStackHttpd;
  cfg.task_priority = 1;
  cfg.core_id = 0;
  cfg.max_open_sockets = kMaxSockets;      // zapas na gniazda pobierania danych i samolotów (LWIP_MAX_SOCKETS 10)
  // Liczone z tabeli tras: stala liczba mniejsza od tabeli po cichu gubila ostatnie trasy (parowanie).
  cfg.max_uri_handlers = static_cast<uint16_t>(sizeof kRoutes / sizeof kRoutes[0]);
  cfg.lru_purge_enable = true;   // pełna tablica gniazd: zamyka najdawniej używane zamiast odrzucać nowe
  cfg.recv_wait_timeout = 4;
  cfg.send_wait_timeout = 4;
  cfg.open_fn = openSession;
  socketsOpen = 0;
  cfg.close_fn = closeSession;  // jak domyślne close(), plus liczenie, kto zamknął pierwszy (Diagnostyka)
  if (httpd_start(&httpServer, &cfg) != ESP_OK) {
    httpServer = nullptr;
    return false;
  }
  for (const Route& route : kRoutes) {
    httpd_uri_t uri = {};
    uri.uri = route.uri;
    uri.method = route.method;
    uri.handler = dispatch;
    uri.user_ctx = reinterpret_cast<void*>(route.handler);
    httpd_register_uri_handler(httpServer, &uri);
  }
  httpd_register_err_handler(httpServer, HTTPD_404_NOT_FOUND, notFound);
  return true;
}

bool startMdns() {
  const bool first = mdnsMeasuredRestarts == 0 && !mdnsRunning;
  multi_heap_info_t before{}, after{};
  heap_caps_get_info(&before, MALLOC_CAP_INTERNAL);
  MDNS.end();
  mdnsRunning = MDNS.begin("tablica");
  if (mdnsRunning) MDNS.addService("http", "tcp", 80);
  else Serial.println("pilot: mDNS sie nie uruchomil, wejdz po adresie IP");
  heap_caps_get_info(&after, MALLOC_CAP_INTERNAL);
  if (!first) {
    mdnsRestartFreeDelta += static_cast<int32_t>(after.total_free_bytes) - static_cast<int32_t>(before.total_free_bytes);
    mdnsRestartBlockDelta += static_cast<int32_t>(after.total_allocated_bytes) - static_cast<int32_t>(before.total_allocated_bytes);
    ++mdnsMeasuredRestarts;
  } else {
    mdnsMeasuredRestarts = 1;
  }
  return mdnsRunning;
}

void restartServer() {  // woła tylko zadanie pilota
  if (httpServer != nullptr) httpd_stop(httpServer);
  httpServer = nullptr;
  startHttpServer();
  Serial.println("pilot: serwer uruchomiony od nowa przez nadzor");
}

void applyLinkActions(uint32_t actions) {
  if ((actions & fw::kActionReconnect) != 0) {
    Serial.printf("pilot: WiFi zerwane, %s\n", (actions & fw::kActionFullReconnect) != 0 ? "pelne laczenie" : "reconnect");
    if ((actions & fw::kActionFullReconnect) != 0) wifiEnsure(*config);
    else WiFi.reconnect();
  }
  if ((actions & fw::kActionRestartMdns) != 0) startMdns();
}

void supervisorTask(void*);

void pilotTask(void*) {
  // Pilot wymaga stałego WiFi: bierzemy je raz i nie oddajemy (wyjątek od zasady "WiFi tylko na czas pobierania").
  markStart("pilot: przed WiFi");
  while (!wifiAcquire(*config)) vTaskDelay(pdMS_TO_TICKS(30000));
  markStart("pilot: po WiFi");
  WiFi.setSleep(WIFI_PS_MIN_MODEM);
  Serial.printf("pilot: http://tablica.local albo http://%s\n", wifiIpText().c_str());

  if (!startHttpServer()) Serial.println("pilot: serwer HTTP sie nie uruchomil");
  // mDNS startuje w pierwszym obiegu nadzoru
  {
    char note[72];
    snprintf(note, sizeof note, "pilot: po serwerze HTTP (naglowki zapytan do %d B)", static_cast<int>(CONFIG_HTTPD_MAX_REQ_HDR_LEN));
    markStart(note);
  }
  savedIp = config->lastIp;
  xTaskCreatePinnedToCore(supervisorTask, "nadzor", fw::kStackSupervisor, nullptr, 1, nullptr, 0);
  markStart("pilot: po zadaniu nadzoru");

  for (;;) {
    noteQuietPeriod();
    serverHeartbeat = serverHeartbeat + 1;
    drawingTick();
    if (serverRestartRequested) {
      serverRestartRequested = false;
      restartServer();
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

// Nadzór łącza i serwera w osobnym zadaniu (nie w pętli klatki ani w zadaniu serwera). Z powodu pilota nigdy
// nie rusza WiFi; WiFi podnosi tylko wtedy, gdy samo zniknęło.
void supervisorTask(void*) {
  vTaskDelay(pdMS_TO_TICKS(2000));
  for (;;) {
    const int64_t now = monotonicMs();
    const bool up = wifiConnected();
    uint32_t actions;
    uint32_t serverAction;
    std::string actionReason, serverReason;
    {
      Guard guard;
      actions = supervisor.step(now, up, wifiIpValue(), mdnsRunning);
      actionReason = supervisor.reason();
      serverAction = supervisor.checkServer(now, serverHeartbeat, requestsHandled, httpServer != nullptr);
      serverReason = supervisor.reason();
    }
    applyLinkActions(actions);
    if ((serverAction & fw::kActionRestartServer) != 0) {
      serverRestartRequested = true;
      pilotLogEvent(serverReason.c_str());
    }
    // Każde działanie nadzoru z powodem; próby łączenia (co 10 s) scalane w jeden wpis z licznikiem.
    if ((actions & fw::kActionReconnect) != 0) pilotLogEvent(actionReason.c_str(), true);
    else if ((actions & fw::kActionRestartMdns) != 0) pilotLogEvent(actionReason.c_str());
    if (up) {  // ostatni adres do ustawień (zapis tylko przy zmianie, żeby nie zużywać pamięci)
      const std::string ip = wifiIpText();
      if (!ip.empty() && ip != savedIp) {
        saveLastIp(ip);
        savedIp = ip;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

}  // namespace

bool beginRemote() {
  lock = xSemaphoreCreateMutex();
  {
    ModelInPsram inPsram;  // bufor JSON 20 KB i wszystkie listy wierszy stanu (rezerwa w konstruktorze) w PSRAM
    statusBuffer = new fw::StatusBuffer();
    alarmEngine = new AlarmEngine();
    alarmJson.reserve(fw::kAlarmJsonCapacity);
    alarmJson = "{\"p\":[],\"ceny\":[]}";
  }
  drawJson.reserve(fw::kDrawListJsonCapacity);
  planJson.reserve(fw::kPlanJsonCapacity);  // stały bufor odpowiedzi planu (2 KB: od progu PSRAM, jeden blok)
  return lock != nullptr && statusBuffer != nullptr;
}

bool remoteApply(const Command& command, int64_t nowMs, const Settings& settings) {
  Guard guard;
  return applyCommand(remote, command, nowMs, settings, choiceAvail);
}

void remoteInitPlan(const UserPlan& plan) {
  Guard guard;
  livePlan = plan;
}

void remoteGetPlan(UserPlan& out, uint32_t* version) {
  if (lock == nullptr) return;  // przed beginRemote: zostaje plan z ustawień
  Guard guard;
  out = livePlan;
  if (version != nullptr) *version = planVersion;
}

void remoteInitContent(const CustomContent& content) {
  if (lock == nullptr) return;
  Guard guard;
  liveContent = content;
}

void remoteInitAlarms(const AlarmConfig& config) {
  if (lock == nullptr || alarmEngine == nullptr) return;
  Guard guard;
  alarmEngine->config = config;
  alarmEngine->dirty = true;
}

void remoteUpdateAlarms(const BoardData& data, int64_t nowMs, AlarmBanners& banners, fw::AlarmStatus& status) {
  if (lock == nullptr || alarmEngine == nullptr || nowMs < 0) return;
  Guard guard;
  AlarmEngine& e = *alarmEngine;
  // Nowy plik albo zmienione progi od razu; poza tym raz na sekundę (6 godzin i oznaczenie starych cen).
  if (e.dirty || data.generatedMs != e.state.seenGeneratedMs || nowMs - e.evaluatedMs >= 1000 || nowMs < e.evaluatedMs) {
    evaluateAlarms(data, e.config, e.state, nowMs);
    e.evaluatedMs = nowMs;
    e.dirty = false;
  }
  alarmBanners(e.config, e.state, banners);
  fw::fillAlarmStatus(e.config, e.state, status);
}

void remoteGetContent(CustomContent& out) {
  if (lock == nullptr) return;  // przed beginRemote: zostają treści z ustawień
  Guard guard;
  out = liveContent;
}

void remoteSetAvailability(const ChoiceAvailability& avail) {
  Guard guard;
  choiceAvail = avail;
}

void remoteRestoreChoice(const Settings& settings) {
  Guard guard;
  restoreChoice(remote, settings);
}

bool remoteValidateChoice(const Settings& settings) {
  Guard guard;
  return validateChoice(remote, settings, choiceAvail);
}

void remoteSaveChoice() {
  int choice = -1;
  {
    Guard guard;
    choice = remote.choice;
  }
  savePinnedChoice(pinnedChoiceText(choice));  // zapis do pamięci nieulotnej poza blokadą stanu
}

Remote remoteGet(int64_t nowMs) {
  Guard guard;
  expireRemote(remote, nowMs);
  return remote;
}

bool beginPilot(const fw::DeviceConfig& deviceConfig, const FrameBuffer* frame, void (*refreshData)()) {
  if (lock == nullptr) return false;
  config = &deviceConfig;
  frameSource = frame;
  refreshHook = refreshData;
  auth.load(loadPilotTokens());
  return xTaskCreatePinnedToCore(pilotTask, "pilot", fw::kStackPilot, nullptr, 1, nullptr, 0) == pdPASS;
}

void pilotReport(const fw::PilotStatus& status) {
  if (statusBuffer == nullptr) return;
  Guard guard;
  statusBuffer->publish(status);
}

std::string pilotPin() {
  if (lock == nullptr) return {};
  Guard guard;
  return auth.pinToShow(monotonicMs());
}

namespace {
unsigned logTag() {
  static const unsigned tag = esp_random() & 0xffffu;  // odróżnia wpisy tego uruchomienia od starszych
  return tag;
}
}  // namespace

void pilotFillLogTimes() {
  const int64_t now = utcNowMs();
  if (now < 0) return;
  const int64_t bootEpochS = now / 1000 - esp_timer_get_time() / 1000000;
  const std::string stored = loadCrashLog();
  const std::string filled = fw::fillUntimedEntries(stored, logTag(), bootEpochS);
  if (filled != stored) {
    saveCrashLog(filled);
    crashLogDirty = true;
  }
}

void pilotLogEvent(const char* text, bool merge) {
  // Powtarzane wpisy (próby łączenia co 10 s) zapisujemy do pamięci najwyżej raz na minutę: oszczędza flash.
  static int64_t lastMergedWriteMs = -1000000;
  if (merge) {
    const int64_t now = monotonicMs();
    if (now - lastMergedWriteMs < 60000) return;
    lastMergedWriteMs = now;
  }
  char line[kCrashLogLineMax];
  const int64_t now = utcNowMs();
  std::string whenText = fw::untimedMarker(logTag());
  char when[32];
  snprintf(when, sizeof when, "%s", whenText.c_str());
  if (now >= 0) {
    const time_t seconds = static_cast<time_t>(now / 1000);
    tm parts = {};
    gmtime_r(&seconds, &parts);
    snprintf(when, sizeof when, "%04d-%02d-%02d %02d:%02d UTC", parts.tm_year + 1900, parts.tm_mon + 1, parts.tm_mday,
             parts.tm_hour, parts.tm_min);
  }
  snprintf(line, sizeof line, "%s | %s | praca %llds | wew min %uKB | restart: %s", when, text,
           static_cast<long long>(esp_timer_get_time() / 1000000),
           static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
           resetReasonName(esp_reset_reason()));
  appendCrashLogEntry(line, merge);
  crashLogDirty = true;
}
