#include "pilot_serwer.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <esp_system.h>
#include <esp_timer.h>

#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include "dziennik_awarii.h"
#include "lacze.h"
#include "nadzor_lacza.h"
#include "pilot_strona.h"
#include "samoloty.h"
#include "siec.h"
#include "wspolne/pamiec.h"

using namespace tablica;

namespace {

constexpr size_t kCrashLogLineMax = 240;

const char* resetReasonName(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "wlaczenie zasilania";
    case ESP_RST_EXT: return "reset zewnetrzny";
    case ESP_RST_SW: return "restart z programu";
    case ESP_RST_PANIC: return "awaria programu (panic)";
    case ESP_RST_INT_WDT: return "watchdog przerwan";
    case ESP_RST_TASK_WDT: return "watchdog zadania";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "wybudzenie ze snu";
    case ESP_RST_BROWNOUT: return "spadek napiecia (brownout)";
    case ESP_RST_SDIO: return "reset SDIO";
    default: return "nieznany";
  }
}

SemaphoreHandle_t lock = nullptr;  // chroni stan sterowania, stan do pokazania i parowanie
Remote remote;
fw::PilotStatus reported;
fw::PilotAuth auth;
fw::RefreshLimiter refreshLimiter;

const fw::DeviceConfig* config = nullptr;
const FrameBuffer* frameSource = nullptr;
void (*refreshHook)() = nullptr;
WebServer* server = nullptr;
volatile bool mdnsRunning = false;
fw::LinkSupervisor supervisor;  // używany w zadaniu nadzoru; odczyt w handleStatus pod blokadą
// Zadanie serwera zwiększa licznik obiegów, nadzór patrzy, czy rośnie (bez żadnych zapytań HTTP do siebie).
volatile uint32_t serverHeartbeat = 0;
volatile uint32_t requestsHandled = 0;
volatile bool serverRestartRequested = false;
std::string savedIp;            // ostatni adres zapisany w pamięci nieulotnej

// Czas monotoniczny (nie zawija się po 49 dniach jak millis()): okna PIN-u i przerwy.
int64_t monotonicMs() { return esp_timer_get_time() / 1000; }

struct Guard {
  Guard() { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(lock); }
};

void securityHeaders(bool page) {
  server->sendHeader("Cache-Control", "no-store");
  server->sendHeader("X-Content-Type-Options", "nosniff");
  server->sendHeader("Referrer-Policy", "no-referrer");
  if (page) {
    server->sendHeader("Content-Security-Policy",
                       "default-src 'self'; img-src 'self' data:; style-src 'self'; script-src 'self'; "
                       "connect-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'");
  }
}

void sendText(int code, const char* type, const std::string& body, bool page = false) {
  securityHeaders(page);
  server->send(code, type, body.c_str());
}

void sendJson(int code, const std::string& body) { sendText(code, "application/json; charset=utf-8", body); }

// Adres i, dla poleceń, nagłówki przeciw cudzym stronom. false: odpowiedź już wysłana.
bool checkRequest(bool post) {
  requestsHandled = requestsHandled + 1;
  if (!fw::hostAllowed(server->hostHeader().c_str())) {
    sendJson(421, "{\"blad\":\"zly adres\"}");
    return false;
  }
  if (post) {
    const std::string host = server->hostHeader().c_str();
    if (!server->hasHeader("X-Pilot") || !fw::originAllowed(server->header("Origin").c_str(), host)) {
      sendJson(403, "{\"blad\":\"odrzucone\"}");
      return false;
    }
  }
  return true;
}

bool checkAuthorized() {
  bool ok = false;
  {
    Guard guard;
    ok = auth.authorized(server->header("Cookie").c_str());
  }
  if (!ok) sendJson(401, "{\"blad\":\"nie sparowano\"}");
  return ok;
}

void handleStatus() {
  if (!checkRequest(false) || !checkAuthorized()) return;
  fw::PilotStatus status;
  {
    Guard guard;
    status = reported;
  }
  status.nowMs = utcNowMs();
  status.freeHeap = ESP.getFreeHeap();
  status.minFreeInternal = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
  status.wifiRssi = WiFi.RSSI();
  {
    const WifiEvents events = wifiEvents();
    fw::LinkStats link;
    {
      Guard guard;
      link = supervisor.stats();
    }
    status.ip = wifiIpText();
    status.wifiDisconnects = events.disconnects;
    status.wifiLastReason = events.lastReason;
    status.wifiLastDisconnectAgoS =
        events.disconnects == 0 ? -1 : esp_timer_get_time() / 1000000 - static_cast<int64_t>(events.lastDisconnectS);
    status.wifiDownS = link.downSinceMs < 0 ? 0 : (monotonicMs() - link.downSinceMs) / 1000;
    status.wifiLongestDownS = link.longestDownMs / 1000;
    status.wifiReconnectTries = link.reconnectTries;
    status.serverRestarts = link.serverRestarts;
    status.serverProbeFails = link.serverProbeFails;
    status.serverRequests = requestsHandled;
    status.mdnsRunning = mdnsRunning;
    status.mdnsRestarts = link.mdnsRestarts;
  }
  status.crashLog = fw::crashLogLines(loadCrashLog());
  status.uptimeS = esp_timer_get_time() / 1000000;
  status.resetReason = resetReasonName(esp_reset_reason());
  const PlanesDiag planes = planesDiag();
  status.planesMs = planes.lastMs;
  status.planesStatus = planes.lastStatus;
  status.planesErrorMs = planes.errorMs;
  status.planesErrorStatus = planes.errorStatus;
  sendJson(200, fw::statusJson(status));
}

void handleCommand() {
  if (!checkRequest(true) || !checkAuthorized()) return;
  Command command;
  if (!fw::commandFromArgs(server->arg("c").c_str(), server->arg("v").c_str(), server->arg("min").c_str(), command)) {
    sendJson(400, "{\"blad\":\"zle polecenie\"}");
    return;
  }
  const int64_t now = utcNowMs();
  if (now < 0 || !remoteApply(command, now, config->settings)) {
    sendJson(400, "{\"blad\":\"zle polecenie\"}");
    return;
  }
  sendJson(200, "{\"ok\":true}");
}

void handleFrame() {
  if (!checkRequest(false) || !checkAuthorized()) return;
  if (frameSource == nullptr) {
    sendJson(503, "{\"blad\":\"brak klatki\"}");
    return;
  }
  securityHeaders(false);
  server->send_P(200, "application/octet-stream", reinterpret_cast<const char*>(frameSource->data()),
                 static_cast<size_t>(kWidth) * kHeight * 3);
}

void handleRefresh() {
  if (!checkRequest(true) || !checkAuthorized()) return;
  bool allowed = false;
  {
    Guard guard;
    allowed = refreshLimiter.allow(monotonicMs());
  }
  if (!allowed) {
    sendJson(429, "{\"blad\":\"za czesto\"}");
    return;
  }
  if (refreshHook != nullptr) refreshHook();
  sendJson(200, "{\"ok\":true}");
}

void handleShowPin() {
  if (!checkRequest(true)) return;
  std::string pin;
  {
    Guard guard;
    pin = auth.beginPairing(monotonicMs(), esp_random());
  }
  if (pin.empty()) {
    sendJson(429, "{\"blad\":\"przerwa po zlych probach\"}");
    return;
  }
  Serial.println("pilot: pokazuje PIN do parowania");  // sam PIN tylko na tablicy
  sendJson(200, "{\"ok\":true}");
}

void handlePair() {
  if (!checkRequest(true)) return;
  const uint32_t random[4] = {esp_random(), esp_random(), esp_random(), esp_random()};
  std::string token;
  fw::PairResult result;
  std::string saved;
  {
    Guard guard;
    result = auth.tryPin(server->arg("pin").c_str(), monotonicMs(), random, token);
    if (result == fw::PairResult::kOk) saved = auth.serialize();
  }
  switch (result) {
    case fw::PairResult::kOk:
      savePilotTokens(saved);
      securityHeaders(false);
      server->sendHeader("Set-Cookie", fw::cookieHeaderValue(token).c_str());
      server->send(200, "application/json; charset=utf-8", "{\"ok\":true}");
      Serial.println("pilot: sparowano telefon");
      return;
    case fw::PairResult::kWrongPin: sendJson(403, "{\"blad\":\"zly pin\"}"); return;
    case fw::PairResult::kNoPin: sendJson(410, "{\"blad\":\"najpierw pokaz pin\"}"); return;
    case fw::PairResult::kLocked: sendJson(429, "{\"blad\":\"przerwa\"}"); return;
  }
}

void handleLogoutAll() {
  if (!checkRequest(true) || !checkAuthorized()) return;
  {
    Guard guard;
    auth.revokeAll();
  }
  savePilotTokens("");
  sendJson(200, "{\"ok\":true}");
}

void servePage(const char* type, const char* body, bool page) {
  if (!checkRequest(false)) return;
  securityHeaders(page);
  server->send_P(200, type, body);
}

bool startMdns() {
  MDNS.end();
  mdnsRunning = MDNS.begin("tablica");
  if (mdnsRunning) MDNS.addService("http", "tcp", 80);
  else Serial.println("pilot: mDNS sie nie uruchomil, wejdz po adresie IP");
  return mdnsRunning;
}

void restartServer() {  // woła tylko zadanie serwera
  server->close();
  server->begin();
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
  while (!wifiAcquire(*config)) vTaskDelay(pdMS_TO_TICKS(30000));
  WiFi.setSleep(WIFI_PS_MIN_MODEM);
  Serial.printf("pilot: http://tablica.local albo http://%s\n", wifiIpText().c_str());

  server = new WebServer(80);
  static const char* headers[] = {"Cookie", "Origin", "X-Pilot"};
  server->collectHeaders(headers, 3);
  server->on("/", HTTP_GET, []() { servePage("text/html; charset=utf-8", kPilotIndex, true); });
  server->on("/pilot.css", HTTP_GET, []() { servePage("text/css; charset=utf-8", kPilotCss, false); });
  server->on("/pilot.js", HTTP_GET, []() { servePage("text/javascript; charset=utf-8", kPilotJs, false); });
  server->on("/manifest.webmanifest", HTTP_GET,
             []() { servePage("application/manifest+json; charset=utf-8", kPilotManifest, false); });
  server->on("/ikona.png", HTTP_GET, []() {
    if (!checkRequest(false)) return;
    securityHeaders(false);
    server->send_P(200, "image/png", reinterpret_cast<const char*>(kPilotIcon), kPilotIconSize);
  });
  server->on("/api/stan", HTTP_GET, handleStatus);
  server->on("/api/klatka", HTTP_GET, handleFrame);
  server->on("/api/polecenie", HTTP_POST, handleCommand);
  server->on("/api/odswiez", HTTP_POST, handleRefresh);
  server->on("/api/pin", HTTP_POST, handleShowPin);
  server->on("/api/paruj", HTTP_POST, handlePair);
  server->on("/api/wyloguj", HTTP_POST, handleLogoutAll);
  server->onNotFound([]() { sendJson(404, "{\"blad\":\"nie ma\"}"); });
  server->begin();  // mDNS startuje w pierwszym obiegu nadzoru
  savedIp = config->lastIp;
  xTaskCreatePinnedToCore(supervisorTask, "nadzor", 6144, nullptr, 1, nullptr, 0);

  for (;;) {
    server->handleClient();
    serverHeartbeat = serverHeartbeat + 1;
    if (serverRestartRequested) {
      serverRestartRequested = false;
      restartServer();
    }
    vTaskDelay(pdMS_TO_TICKS(5));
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
      serverAction = supervisor.checkServer(now, serverHeartbeat, requestsHandled, server != nullptr);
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
  return lock != nullptr;
}

bool remoteApply(const Command& command, int64_t nowMs, const Settings& settings) {
  Guard guard;
  return applyCommand(remote, command, nowMs, settings);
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
  return xTaskCreatePinnedToCore(pilotTask, "pilot", 10240, nullptr, 1, nullptr, 0) == pdPASS;
}

void pilotReport(const fw::PilotStatus& status) {
  Guard guard;
  reported = status;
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
  if (filled != stored) saveCrashLog(filled);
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
}
