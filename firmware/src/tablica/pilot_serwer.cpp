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

#include <cstring>
#include <string>

#include "lacze.h"
#include "nadzor_lacza.h"
#include "pilot_strona.h"
#include "samoloty.h"
#include "siec.h"
#include "wspolne/pamiec.h"

using namespace tablica;

namespace {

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
    const fw::LinkStats& link = supervisor.stats();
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
    status.mdnsRunning = mdnsRunning;
    status.mdnsRestarts = link.mdnsRestarts;
  }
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

bool mdnsRunning = false;
fw::LinkSupervisor supervisor;  // używany tylko w zadaniu pilota (handleStatus też tam działa)
std::string savedIp;            // ostatni adres zapisany w pamięci nieulotnej

bool startMdns() {
  MDNS.end();
  mdnsRunning = MDNS.begin("tablica");
  if (mdnsRunning) MDNS.addService("http", "tcp", 80);
  else Serial.println("pilot: mDNS sie nie uruchomil, wejdz po adresie IP");
  return mdnsRunning;
}

// Sprawdza, czy serwer naprawdę odpowiada: łączy się z własnym adresem i prosi o /api/stan (bez ciasteczka
// odpowiedź to 401, ale to dowodzi, że gniazdo przyjmuje połączenia i procedura obsługi działa).
bool probeServer() {
  const IPAddress ip = WiFi.localIP();
  if (ip == IPAddress(0, 0, 0, 0)) return false;
  WiFiClient client;
  if (!client.connect(ip, 80, 1500)) return false;
  static const char kCrLf[3] = {13, 10, 0};
  client.print("GET /api/stan HTTP/1.0");
  client.print(kCrLf);
  client.print("Host: ");
  client.print(ip.toString());
  client.print(kCrLf);
  client.print("Connection: close");
  client.print(kCrLf);
  client.print(kCrLf);
  char head[8] = {};
  size_t got = 0;
  const uint32_t started = millis();
  while (millis() - started < 2000 && got < 7) {
    server->handleClient();  // ten sam wątek: sam obsługuje własne zapytanie
    while (client.available() > 0 && got < 7) head[got++] = static_cast<char>(client.read());
    delay(5);
  }
  client.stop();
  return got == 7 && strncmp(head, "HTTP/1.", 7) == 0;
}

void restartServer() {
  server->close();
  server->begin();
  Serial.println("pilot: serwer nie odpowiadal, uruchomiony od nowa");
}

void applyLinkActions(uint32_t actions) {
  if ((actions & fw::kActionReconnect) != 0) {
    Serial.printf("pilot: WiFi zerwane, %s\n", (actions & fw::kActionFullReconnect) != 0 ? "pelne laczenie" : "reconnect");
    if ((actions & fw::kActionFullReconnect) != 0) wifiEnsure(*config);
    else WiFi.reconnect();
  }
  if ((actions & fw::kActionRestartMdns) != 0) startMdns();
  if ((actions & fw::kActionProbeServer) != 0 && supervisor.serverProbeResult(probeServer())) restartServer();
}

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

  for (;;) {
    server->handleClient();
    vTaskDelay(pdMS_TO_TICKS(5));
    const int64_t now = monotonicMs();
    const bool up = wifiConnected();
    applyLinkActions(supervisor.step(now, up, wifiIpValue(), mdnsRunning));
    if (up) {  // ostatni adres do ustawień (zapis tylko przy zmianie, żeby nie zużywać pamięci)
      const std::string ip = wifiIpText();
      if (!ip.empty() && ip != savedIp) {
        saveLastIp(ip);
        savedIp = ip;
      }
    }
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
