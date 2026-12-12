#include "pilot_serwer.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <esp_system.h>
#include <esp_timer.h>

#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <string_view>

#include "aktualizacja_sprzet.h"
#include "alarmy_zapis.h"
#include "dziennik_awarii.h"
#include "lacze.h"
#include "nadzor_lacza.h"
#include "pamiec_modelu.h"
#include "pilot_odpowiedz.h"
#include "napis_zapis.h"
#include "plan_zapis.h"
#include "rysowanie.h"
#include "samotest.h"
#include "pomiar_ciszy.h"
#include "stosy.h"
#include "pilot_strona.h"
#include "samoloty.h"
#include "siec.h"
#include "wifi_sieci.h"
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
ChoiceAvailability choiceAvail;  // pod Guard; ustawiane z pętli rysowania (remoteSetAvailability)
fw::StatusBuffer* statusBuffer = nullptr;  // stan do pokazania i stały bufor JSON; tworzony w beginRemote (po ustawieniu progu PSRAM)
fw::PilotAuth auth;
fw::RefreshLimiter refreshLimiter;
// Plan własny doby (edytor w pilocie): źródłem prawdy w czasie pracy jest ten obiekt (pod Guard), zapis w pamięci
// nieulotnej robi handler. Pętla rysowania kopiuje go co obieg (remoteGetPlan). Bufory odpowiedzi i szkicu są stałe:
// używa ich tylko zadanie serwera (jedno), więc zapytania o plan nie alokują.
UserPlan livePlan;
uint32_t planVersion = 0;
std::string drawJson;  // stały bufor odpowiedzi /api/rysunki (kDrawListJsonCapacity, jeden blok w PSRAM)
std::string planJson;  // stały bufor odpowiedzi /api/plan (kPlanJsonCapacity, jeden blok w PSRAM)
UserPlan planDraft;
CustomContent liveContent;  // napis i odliczania (C5), pod Guard; zapis w pamięci nieulotnej robi handler

// Alarmy cen (C6), pod Guard: progi, stany i chwila ostatniej oceny. Jeden obiekt w PSRAM (beginRemote).
struct AlarmEngine {
  AlarmConfig config;
  AlarmState state;
  int64_t evaluatedMs = 0;
  bool dirty = true;  // zmienione progi: ocenić w najbliższym obiegu
};
AlarmEngine* alarmEngine = nullptr;
std::string alarmJson;  // stały bufor odpowiedzi /api/alarmy (kAlarmJsonCapacity, jeden blok w PSRAM)
Settings planScratch;
int64_t lastPlanSaveMs = -1000000;

const fw::DeviceConfig* config = nullptr;
const FrameBuffer* frameSource = nullptr;
void (*refreshHook)() = nullptr;
httpd_handle_t httpServer = nullptr;  // esp_http_server: kilka połączeń naraz, najstarsze nieużywane zamykane (lru_purge)
httpd_req_t* req = nullptr;           // zapytanie obsługiwane teraz; wszystkie obsługuje jedno zadanie serwera
volatile bool mdnsRunning = false;
// Pamięć wewnętrzna zmieniona przez ponowne uruchomienia mDNS (bez pierwszego): suma różnic wolnej pamięci i bloków (Diagnostyka).
int32_t mdnsRestartFreeDelta = 0;
int32_t mdnsRestartBlockDelta = 0;
uint32_t mdnsMeasuredRestarts = 0;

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
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(req, "Referrer-Policy", "no-referrer");
  if (page) {
    httpd_resp_set_hdr(req, "Content-Security-Policy",
                       "default-src 'self'; img-src 'self' data:; style-src 'self'; script-src 'self'; "
                       "connect-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'");
  }
}

const char* statusLine(int code) {
  switch (code) {
    case 200: return "200 OK";
    case 400: return "400 Bad Request";
    case 401: return "401 Unauthorized";
    case 403: return "403 Forbidden";
    case 404: return "404 Not Found";
    case 409: return "409 Conflict";
    case 413: return "413 Payload Too Large";
    case 410: return "410 Gone";
    case 421: return "421 Misdirected Request";
    case 429: return "429 Too Many Requests";
    case 503: return "503 Service Unavailable";
    default: return "500 Internal Server Error";
  }
}

// Nagłówek zapytania do bufora na stosie (bez alokacji). Zwraca długość, 0: brak nagłówka, -1: za długi na bufor.
int headerInto(const char* name, char* buffer, size_t capacity) {
  const size_t length = httpd_req_get_hdr_value_len(req, name);
  if (length == 0) return 0;
  if (length + 1 > capacity) return -1;
  if (httpd_req_get_hdr_value_str(req, name, buffer, capacity) != ESP_OK) return 0;
  return static_cast<int>(length);
}

bool hasHeader(const char* name) { return httpd_req_get_hdr_value_len(req, name) > 0; }

// Parametr z już wczytanego adresu (?c=...&v=...); wartości pilota to nazwy, liczby i PIN, więc bez dekodowania znaków %.
// Widok wskazuje na `value` (pusty, gdy parametru nie ma).
std::string_view queryArg(const char* query, const char* key, char* value, size_t capacity) {
  if (query == nullptr || httpd_query_key_value(query, key, value, capacity) != ESP_OK) return std::string_view();
  return std::string_view(value);
}

// Pamięć wewnętrzna wokół obsługi zapytań (Diagnostyka). Mierzymy stan netto: po serii zapytań i pauzie
// kPauseMs, a nie w trakcie (w trakcie zajęte są bufory gniazd, które po zapytaniu wracają).
constexpr uint32_t kPauseMs = 2000;
struct RequestMemory {
  uint32_t count = 0;           // zapytań od startu
  uint32_t bursts = 0;          // zakończonych serii (zapytania rozdzielone pauzą)
  int32_t lastNet = 0;          // bajty: wolne po pauzie minus wolne przed serią (ujemne: zajęło)
  int32_t worstNet = 0;         // największe zajęcie netto po serii (bajty, dodatnie)
  int32_t sinceStartNet = 0;    // wolne po ostatniej pauzie minus wolne przed pierwszym zapytaniem
  int32_t worstDrop = 0;        // największe zajęcie w trakcie jednego zapytania (bajty)
  uint32_t worstBlockLoss = 0;  // największy spadek największego wolnego bloku w jednym zapytaniu
  uint32_t stackFree = 0xffffffffu;  // najmniej wolnego stosu zadania serwera (bajty)
  uint32_t openSockets = 0;     // otwarte połączenia klientów teraz (po ostatnim zapytaniu)
  uint32_t peakSockets = 0;     // najwięcej naraz
};
RequestMemory requestMemory;
bool burstOpen = false;
bool startFreeKnown = false;
uint32_t burstStartFree = 0, startFree = 0, burstLastMs = 0, requestFree = 0, requestBlock = 0;
fw::SilenceMeter silence;                          // pamięć po 130 s ciszy, tylko przy zamkniętych gniazdach (inaczej: pomiar niemożliwy)
volatile uint32_t socketsOpen = 0, lastCloseMs = 0;  // liczone przez open_fn i close_fn serwera
// Połączenie zamknięte jako pierwsze przez tablicę zostaje po jej stronie w TIME_WAIT przez 2 x MSL. W lwIP (ESP-IDF)
// MSL to CONFIG_LWIP_TCP_MSL, domyślnie 60 s, więc TIME_WAIT trwa 120 s, a nie 60 s: pomiar po 70 s ciszy (do 6.12.2026, kSettleMs 70000)
// był za wczesny i pokazywał jeszcze nie zwolnione bloki (-4,8 KB po 93 zapytaniach). Okno pomiaru: 2 x 60 s plus zapas.
constexpr uint32_t kSettleMs = 130000;
constexpr int kMaxSockets = 4;

// Kto zamknął połączenie pierwszy (close_fn serwera): klient (FIN przed naszym zamknięciem: po naszej stronie nie
// ma TIME_WAIT) albo my (czas oczekiwania, wyparcie najstarszego gniazda przy pełnej tablicy, błąd: TIME_WAIT 120 s po
// naszej stronie, kilkaset bajtów pamięci wewnętrznej na połączenie). Liczone z podglądu gniazda (MSG_PEEK) tuż przed close().
volatile uint32_t closedByClient = 0, closedByServer = 0, closedOther = 0;
esp_err_t openSession(httpd_handle_t, int) {
  socketsOpen = socketsOpen + 1;
  return ESP_OK;
}
void closeSession(httpd_handle_t, int fd) {
  if (socketsOpen > 0) socketsOpen = socketsOpen - 1;
  lastCloseMs = millis();
  char probe;
  const int got = recv(fd, &probe, 1, MSG_PEEK | MSG_DONTWAIT);
  if (got == 0) closedByClient = closedByClient + 1;
  else if (got < 0 && (errno == EWOULDBLOCK || errno == EAGAIN)) closedByServer = closedByServer + 1;
  else closedOther = closedOther + 1;  // reset, błąd albo nieodczytane dane
  close(fd);
}

void noteRequestStart() {
  requestFree = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  requestBlock = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  silence.cancel();  // nowa seria przed upływem 130 s: poprzedniej nie rozliczamy po ciszy
  if (!burstOpen) {
    burstOpen = true;
    burstStartFree = requestFree;
    if (!startFreeKnown) {
      startFreeKnown = true;
      startFree = requestFree;
    }
  }
}

void noteRequestEnd() {
  const uint32_t freeNow = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  const uint32_t blockNow = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  requestMemory.count = requestMemory.count + 1;
  const int32_t drop = static_cast<int32_t>(requestFree) - static_cast<int32_t>(freeNow);
  if (drop > requestMemory.worstDrop) requestMemory.worstDrop = drop;
  if (requestBlock > blockNow && requestBlock - blockNow > requestMemory.worstBlockLoss) {
    requestMemory.worstBlockLoss = requestBlock - blockNow;
  }
  const uint32_t stack = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr));
  if (stack < requestMemory.stackFree) requestMemory.stackFree = stack;
  burstLastMs = millis();
  int fds[kMaxSockets];
  size_t clients = kMaxSockets;
  if (httpServer != nullptr && httpd_get_client_list(httpServer, &clients, fds) == ESP_OK) {
    requestMemory.openSockets = static_cast<uint32_t>(clients);
    if (requestMemory.openSockets > requestMemory.peakSockets) requestMemory.peakSockets = requestMemory.openSockets;
  }
}

// Wołane z zadania pilota co 50 ms: po pauzie bez zapytań zamyka serię i liczy stan netto.
void noteQuietPeriod() {
  if (!burstOpen) {
    silence.tick(millis(), static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)), socketsOpen, lastCloseMs, kSettleMs);
  }
  if (!burstOpen || millis() - burstLastMs < kPauseMs) return;
  burstOpen = false;
  silence.arm(burstStartFree, burstLastMs);
  const int32_t freeNow = static_cast<int32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  requestMemory.bursts = requestMemory.bursts + 1;
  requestMemory.lastNet = freeNow - static_cast<int32_t>(burstStartFree);
  if (-requestMemory.lastNet > requestMemory.worstNet) requestMemory.worstNet = -requestMemory.lastNet;
  requestMemory.sinceStartNet = freeNow - static_cast<int32_t>(startFree);
}
std::string startStages[6];  // pamięć wewnętrzna na kolejnych etapach startu pilota
int startStageCount = 0;

void markStart(const char* name) {
  if (startStageCount >= 6) return;
  multi_heap_info_t info;
  heap_caps_get_info(&info, MALLOC_CAP_INTERNAL);
  char text[96];
  snprintf(text, sizeof text, ": %u B wolne, blok %u B, bloki zajęte %u", static_cast<unsigned>(info.total_free_bytes),
           static_cast<unsigned>(info.largest_free_block), static_cast<unsigned>(info.allocated_blocks));
  startStages[startStageCount++] = std::string(name) + text;
}

// Odpowiedź wysyłana kawałkami po 1 KB (kodowanie chunked), bez kopii całości w pamięci wewnętrznej.
void sendText(int code, const char* type, const std::string& body, bool page = false) {
  httpd_resp_set_status(req, statusLine(code));
  httpd_resp_set_type(req, type);
  securityHeaders(page);
  constexpr size_t kChunk = 1024;
  if (body.size() <= kChunk) {
    httpd_resp_send(req, body.data(), static_cast<ssize_t>(body.size()));
    return;
  }
  for (size_t at = 0; at < body.size(); at += kChunk) {
    if (httpd_resp_send_chunk(req, body.data() + at, static_cast<ssize_t>(body.size() - at < kChunk ? body.size() - at : kChunk)) != ESP_OK) return;
  }
  httpd_resp_send_chunk(req, nullptr, 0);
}

void sendJson(int code, const std::string& body) { sendText(code, "application/json; charset=utf-8", body); }
// Stałe teksty bez tymczasowego std::string (dłuższe niż 15 znaków alokowałyby przy każdej odpowiedzi).
void sendJson(int code, const char* body) {
  httpd_resp_set_status(req, statusLine(code));
  httpd_resp_set_type(req, "application/json; charset=utf-8");
  securityHeaders(false);
  httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

// Adres, dla poleceń nagłówki przeciw cudzym stronom, a przy needsAuth także ciasteczko parowania. Nagłówki idą do
// buforów na stosie, werdykt wydaje przenośna logika (fw::judgeRequest, ta sama w teście pamięci). false: odpowiedź
// już wysłana.
bool admit(bool post, bool needsAuth) {
  requestsHandled = requestsHandled + 1;
  char host[64], origin[160], cookie[704];
  const int hostLen = headerInto("Host", host, sizeof host);
  const int originLen = post ? headerInto("Origin", origin, sizeof origin) : 0;
  const int cookieLen = needsAuth ? headerInto("Cookie", cookie, sizeof cookie) : 0;
  const bool pilotHeader = post && hasHeader("X-Pilot");
  // Zbyt długi Origin nie może uchodzić za brak Origin: wpisujemy wartość, która nigdy nie jest tą tablicą.
  const std::string_view originView = originLen < 0 ? std::string_view("?") : std::string_view(origin, originLen > 0 ? static_cast<size_t>(originLen) : 0);
  fw::RequestVerdict verdict;
  {
    Guard guard;
    verdict = fw::judgeRequest(auth, std::string_view(host, hostLen > 0 ? static_cast<size_t>(hostLen) : 0), originView, pilotHeader,
                               std::string_view(cookie, cookieLen > 0 ? static_cast<size_t>(cookieLen) : 0), post, needsAuth);
  }
  switch (verdict) {
    case fw::RequestVerdict::kOk: return true;
    case fw::RequestVerdict::kWrongHost: sendJson(421, "{\"blad\":\"zly adres\"}"); return false;
    case fw::RequestVerdict::kRejected: sendJson(403, "{\"blad\":\"odrzucone\"}"); return false;
    case fw::RequestVerdict::kNotPaired: sendJson(401, "{\"blad\":\"nie sparowano\"}"); return false;
  }
  return false;
}

// Dziennik awarii z pamięci nieulotnej: czytany tylko po zmianie (wpis dopisuje pilotLogEvent), nie przy zapytaniu.
fw::LineList crashLogCached;
volatile bool crashLogDirty = true;

void sendStatusOrDiagnostics(bool diagnostics) {
  if (!admit(false, true)) return;
  if (statusBuffer == nullptr) {
    sendJson(503, "{\"blad\":\"brak stanu\"}");
    return;
  }
  // Wszystko poniżej używa stałych buforów (stan, JSON, listy wierszy): zapytanie nie alokuje, więc nie rozdrabnia
  // pamięci wewnętrznej. Wartości chwilowe zbieramy poza blokadą, JSON budujemy pod nią, wysyłamy bez niej.
  fw::LiveFields live;
  live.nowMs = utcNowMs();
  live.freeHeap = ESP.getFreeHeap();
  live.minFreeInternal = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
  live.wifiRssi = WiFi.RSSI();
  const std::string ip = wifiIpText();
  live.ip = ip;
  {
    const WifiEvents events = wifiEvents();
    fw::LinkStats link;
    {
      Guard guard;
      link = supervisor.stats();
    }
    live.wifiDisconnects = events.disconnects;
    live.wifiLastReason = events.lastReason;
    live.wifiLastDisconnectAgoS =
        events.disconnects == 0 ? -1 : esp_timer_get_time() / 1000000 - static_cast<int64_t>(events.lastDisconnectS);
    live.wifiDownS = link.downSinceMs < 0 ? 0 : (monotonicMs() - link.downSinceMs) / 1000;
    live.wifiLongestDownS = link.longestDownMs / 1000;
    live.wifiReconnectTries = link.reconnectTries;
    // Dwie znane sieci: numer, nazwy (nigdy hasła) i chwila ostatniego przełączenia (z czasu pracy na UTC).
    {
      const WifiNetInfo net = wifiNetInfo();
      live.wifiNetCount = net.count;
      live.wifiNetNumber = wifiConnected() && net.active >= 0 ? net.active + 1 : 0;
      live.wifiNetName = live.wifiNetNumber > 0 ? std::string_view(fw::wifiNetworkName(*config, net.active)) : std::string_view();
      live.wifiNet1 = config->wifiName;
      live.wifiNet2 = config->wifi2Name;
      live.wifiSwitches = net.switches;
      for (int i = 0; i < 2; ++i) {
        live.wifiNetResult[i] = static_cast<int>(net.attempts.net[i].result);
        live.wifiNetCode[i] = net.attempts.net[i].reasonCode;
      }
      const int64_t upS = esp_timer_get_time() / 1000000;
      live.wifiSwitchMs = net.hasSwitch && live.nowMs > 0 ? live.nowMs - (upS - static_cast<int64_t>(net.lastSwitchUptimeS)) * 1000 : 0;
    }
    live.serverRestarts = link.serverRestarts;
    live.serverProbeFails = link.serverProbeFails;
    live.serverRequests = requestsHandled;
    live.mdnsRunning = mdnsRunning;
    live.mdnsRestarts = link.mdnsRestarts;
  }
  if (crashLogDirty) {
    crashLogDirty = false;
    crashLogCached = fw::crashLogLines(loadCrashLog());
  }
  live.crashLog = &crashLogCached;
  static fw::LineList memoryLines;  // wiersze "pamięć pilota": start i zapytania, stała pojemność
  memoryLines.clear();
  for (int i = 0; i < startStageCount; ++i) memoryLines.push_back(startStages[i]);
  {
    char text[560];
    // Netto po ciszy tylko przy wszystkich gniazdach zamkniętych: przy otwartych pomiar jest niemożliwy (nie ma liczby).
    char closedText[64] = "jeszcze nie było";
    if (silence.blockedSockets > 0) {
      snprintf(closedText, sizeof closedText, "pomiar niemożliwy: %u gniazd otwartych", static_cast<unsigned>(silence.blockedSockets));
    } else if (silence.count > 0) {
      snprintf(closedText, sizeof closedText, "%d B (serii %u)", static_cast<int>(silence.net), static_cast<unsigned>(silence.count));
    }
    snprintf(text, sizeof text,
             "zapytania %u w %u seriach; netto po pauzie 2 s: ostatnia seria %d B, od pierwszego zapytania %d B, najgorsza seria %d B; "
             "po 130 s ciszy (przy wszystkich gniazdach zamkniętych): %s; w trakcie zapytania najwięcej %d B, spadek bloku %u B; stos serwera wolny min %u B; "
             "gniazda otwarte teraz %u, najwięcej %u",
             static_cast<unsigned>(requestMemory.count), static_cast<unsigned>(requestMemory.bursts),
             static_cast<int>(requestMemory.lastNet), static_cast<int>(requestMemory.sinceStartNet),
             static_cast<int>(requestMemory.worstNet), closedText, static_cast<int>(requestMemory.worstDrop),
             static_cast<unsigned>(requestMemory.worstBlockLoss),
             static_cast<unsigned>(requestMemory.stackFree == 0xffffffffu ? 0 : requestMemory.stackFree),
             static_cast<unsigned>(requestMemory.openSockets), static_cast<unsigned>(requestMemory.peakSockets));
    memoryLines.push_back(text);
    snprintf(text, sizeof text,
             "zamknięcia połączeń pilota: przez klienta %u (po naszej stronie bez TIME_WAIT), przez serwer %u (TIME_WAIT 120 s po naszej "
             "stronie), reset albo błąd %u; po serii zapytań pamięć wraca dopiero po %u s ciszy",
             static_cast<unsigned>(closedByClient), static_cast<unsigned>(closedByServer),
             static_cast<unsigned>(closedOther), static_cast<unsigned>(kSettleMs / 1000));
    memoryLines.push_back(text);
    snprintf(text, sizeof text,
             "mDNS: ponowne uruchomienia zmierzone %d, razem wolna pamięć wewnętrzna %+d B, zajęte %+d B (po krótkich zerwaniach WiFi, do %u s, mDNS nie jest restartowany)",
             static_cast<int>(mdnsMeasuredRestarts > 0 ? mdnsMeasuredRestarts - 1 : 0), static_cast<int>(mdnsRestartFreeDelta),
             static_cast<int>(mdnsRestartBlockDelta), static_cast<unsigned>(fw::kMdnsRestartMinDownMs / 1000));
    memoryLines.push_back(text);
  }
  live.pilotMemory = &memoryLines;
  live.uptimeS = esp_timer_get_time() / 1000000;
  live.resetReason = resetReasonName(esp_reset_reason());
  const PlanesDiag planes = planesDiag();
  live.planesMs = planes.lastMs;
  live.planesStatus = planes.lastStatus;
  live.planesErrorMs = planes.errorMs;
  live.planesErrorStatus = planes.errorStatus;
  const std::string* json = nullptr;
  {
    Guard guard;
    json = diagnostics ? &statusBuffer->buildDiagnostics(live) : &statusBuffer->build(live);
  }
  sendJson(200, *json);  // tekst w buforze czyta tylko zadanie serwera (jedno); pilotReport dotyka stanu, nie tekstu
}

void handleStatus() { sendStatusOrDiagnostics(false); }
void handleDiagnostics() { sendStatusOrDiagnostics(true); }

// Ustawienia z planem i treściami zapisanymi na tablicy (scratch: bez kopii na stosie zadania serwera).
const Settings& liveSettingsCopy() {
  planScratch = config->settings;
  Guard guard;
  planScratch.schedule.plan = livePlan;
  planScratch.custom = liveContent;
  return planScratch;
}

// Napis i odliczania (C5): polecenie w całości w adresie (logika/napis_zapis). false: to inne polecenie.
bool handleContentCommand(const char* query) {
  CustomContent next;
  {
    Guard guard;
    next = liveContent;
  }
  const int64_t now = utcNowMs();
  const char* reason = "";
  const fw::ContentChange change = fw::applyContentCommand(query, now, next, reason);
  if (change == fw::ContentChange::kNotMine) return false;
  if (change == fw::ContentChange::kError || now < 0) {
    char text[160];
    snprintf(text, sizeof text, "{\"blad\":\"zle polecenie\",\"powod\":\"%s\"}", now < 0 ? "brak czasu" : reason);
    sendJson(400, text);
    return true;
  }
  const bool saved = change == fw::ContentChange::kText ? saveCustomText(next.text) : saveCountdowns(next);
  if (!saved) {
    sendJson(500, "{\"blad\":\"zapis sie nie udal\"}");
    return true;
  }
  {
    Guard guard;
    liveContent = next;
    if (next.text.text[0] == '\0') remote.textStripUntilMs = 0;
  }
  sendJson(200, "{\"ok\":true}");
  return true;
}

// Alarmy cen (C6): polecenie w całości w adresie (logika/alarmy_zapis). false: to inne polecenie.
bool handleAlarmCommand(const char* query) {
  if (alarmEngine == nullptr) return false;
  const char* reason = "";
  AlarmConfig toSave;
  fw::AlarmCommand result = fw::AlarmCommand::kNotMine;
  {
    Guard guard;
    result = fw::applyAlarmCommand(query, alarmEngine->config, alarmEngine->state, reason);
    if (result == fw::AlarmCommand::kDone || result == fw::AlarmCommand::kSave) alarmEngine->dirty = true;
    toSave = alarmEngine->config;
  }
  if (result == fw::AlarmCommand::kNotMine) return false;
  if (result == fw::AlarmCommand::kError) {
    char text[160];
    snprintf(text, sizeof text, "{\"blad\":\"zle polecenie\",\"powod\":\"%s\"}", reason);
    sendJson(400, text);
  } else if (result == fw::AlarmCommand::kSave && !saveAlarms(toSave)) {
    sendJson(500, "{\"blad\":\"zapis sie nie udal\"}");
  } else {
    sendJson(200, "{\"ok\":true}");
  }
  return true;
}

void handleAlarmsGet() {
  if (!admit(false, true)) return;
  {
    Guard guard;
    if (alarmEngine != nullptr) fw::alarmsJsonInto(alarmJson, alarmEngine->config, alarmEngine->state);
  }
  sendJson(200, alarmJson);  // bufor zapisuje tylko to zadanie serwera
}

// Aktualizacja programu (C2): polecenia aktsprawdz, aktkod, aktinstaluj, aktprzerwij. Odpowiedzi 2xx i 4xx.
bool handleUpdateCommand(const char* query) {
  fw::UpdateReply reply = fw::UpdateReply::kOk;
  if (!updateCommand(query, reply)) return false;
  char text[64];
  snprintf(text, sizeof text, "{\"ok\":%s,\"kod\":\"%s\"}", reply == fw::UpdateReply::kOk ? "true" : "false",
           fw::updateReplyCode(reply));
  sendJson(fw::updateReplyHttp(reply), text);
  return true;
}

// Stan aktualizacji pod osobnym adresem: /api/stan nie rośnie ani o bajt.
void handleUpdateGet() {
  if (!admit(false, true)) return;
  sendJson(200, updateStatusJson());
}

// "Test po wgraniu" (samotest.js): liczby o pamięci i połączeniach pod osobnym adresem. Bufor na stosie, bez alokacji.
void handleSelfTest() {
  if (!admit(false, true)) return;
  fw::SelfTestSample sample;
  sample.freeInternal = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  sample.largestBlock = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  sample.minFreeInternal = static_cast<uint32_t>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
  if (statusBuffer != nullptr) {
    Guard guard;
    const fw::ResponseBufferStats& stats = statusBuffer->stats();
    sample.bufferCapacity = stats.capacity;
    sample.bufferChanges = stats.capacityChanges;
    sample.bufferPeak = stats.peakBytes;
    sample.bufferBuilds = stats.builds;
  }
  int fds[kMaxSockets];
  size_t clients = kMaxSockets;
  if (httpServer != nullptr && httpd_get_client_list(httpServer, &clients, fds) == ESP_OK) {
    sample.openSockets = static_cast<uint32_t>(clients);
  }
  sample.peakSockets = requestMemory.peakSockets > sample.openSockets ? requestMemory.peakSockets : sample.openSockets;
  sample.closedByClient = closedByClient;
  sample.closedByServer = closedByServer;
  sample.closedOther = closedOther;
  sample.requests = requestsHandled;
  sample.uptimeS = esp_timer_get_time() / 1000000;
  static const uint32_t bootId = esp_random();
  sample.bootId = bootId;
  sample.version = WERSJA;
  sample.resetReason = resetReasonName(esp_reset_reason());
  char text[fw::kSelfTestJsonCapacity];
  if (fw::selfTestJson(text, sizeof text, sample) == 0) {
    sendJson(500, "{\"blad\":\"za duzy\"}");
    return;
  }
  sendJson(200, text);
}

void handleCommand() {
  if (!admit(true, true)) return;
  Command command;
  char query[200], nameBuf[80], valueBuf[80], minBuf[80];
  if (httpd_req_get_url_query_str(req, query, sizeof query) != ESP_OK) query[0] = '\0';
  if (handleContentCommand(query)) return;
  if (handleAlarmCommand(query)) return;
  if (handleUpdateCommand(query)) return;
  if (!fw::commandFromArgs(queryArg(query, "c", nameBuf, sizeof nameBuf), queryArg(query, "v", valueBuf, sizeof valueBuf),
                           queryArg(query, "min", minBuf, sizeof minBuf), command)) {
    sendJson(400, "{\"blad\":\"zle polecenie\"}");
    return;
  }
  const int64_t now = utcNowMs();
  if (now < 0 || !remoteApply(command, now, liveSettingsCopy())) {
    sendJson(400, "{\"blad\":\"zle polecenie\"}");
    return;
  }
  if (command.kind == CommandKind::kChangeColors) saveChangePalette(command.value);  // wybór kolorów jest trwały
  // Wybór ekranu na stałe jest trwały (zostaje po restarcie); "wróć do planu" też go kończy. Wybór na czas (minuty > 0)
  // nie jest zapisywany: po restarcie znika.
  if ((command.kind == CommandKind::kPinScreen && command.minutes <= 0) || command.kind == CommandKind::kResume) remoteSaveChoice();
  sendJson(200, "{\"ok\":true}");
}

// Treść polecenia planu (ładunek w zapisie szesnastkowym) do bufora na stosie. false: brak, za długa albo błąd odczytu.
bool readBody(char* buffer, size_t capacity, size_t& length) {
  const size_t total = req->content_len;
  length = 0;
  if (total == 0 || total > capacity) return false;
  int timeouts = 0;
  while (length < total) {
    const int got = httpd_req_recv(req, buffer + length, total - length);
    if (got == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 3) continue;
    if (got <= 0) return false;
    length += static_cast<size_t>(got);
  }
  return true;
}

// Odpowiedź planu: plan z `settings` (zapisany albo szkic) i to, co plan pokazuje teraz, za godzinę i kiedy się zmieni.
void sendPlan(const Settings& settings, bool preview) {
  const int64_t now = utcNowMs();
  if (now < 0) {
    sendJson(503, "{\"blad\":\"brak czasu\"}");
    return;
  }
  ChoiceAvailability avail;
  uint32_t version;
  {
    Guard guard;
    avail = choiceAvail;
    version = planVersion;
  }
  fw::planJsonInto(planJson, settings, preview, version, now, avail);
  sendJson(200, planJson);
}


void sendPlanError(const char* reason) {
  char text[200];
  snprintf(text, sizeof text, "{\"blad\":\"zly plan\",\"powod\":\"%s\"}", reason);
  sendJson(400, text);
}

void handlePlanGet() {
  if (!admit(false, true)) return;
  sendPlan(liveSettingsCopy(), false);
}

// Zapis planu z pilota. Walidacja w rdzeniu (planValid): niedozwolony ekran, granice, liczba przedziałów. Zapis do flash
// najwyżej co 2 s (jeden blob ok. 80 B).
void handlePlanSave() {
  if (!admit(true, true)) return;
  char body[fw::kPlanBodyMax];
  size_t length = 0;
  if (!readBody(body, sizeof body, length)) {
    sendPlanError("brak tresci albo za dluga");
    return;
  }
  const fw::PlanDecode decoded = fw::decodePlanHex(std::string_view(body, length), planDraft);
  if (decoded != fw::PlanDecode::kOk) {
    sendPlanError(fw::planDecodeText(decoded));
    return;
  }
  if (monotonicMs() - lastPlanSaveMs < 2000) {
    sendJson(429, "{\"blad\":\"za czesto\"}");
    return;
  }
  lastPlanSaveMs = monotonicMs();
  if (!saveUserPlan(planDraft)) {
    sendJson(500, "{\"blad\":\"zapis planu sie nie udal\"}");
    return;
  }
  {
    Guard guard;
    livePlan = planDraft;
    planVersion = planVersion + 1;
  }
  sendPlan(liveSettingsCopy(), false);
}

// Podgląd szkicu bez zapisu: to samo co GET, ale dla planu z treści polecenia.
void handlePlanPreview() {
  if (!admit(true, true)) return;
  char body[fw::kPlanBodyMax];
  size_t length = 0;
  if (!readBody(body, sizeof body, length)) {
    sendPlanError("brak tresci albo za dluga");
    return;
  }
  const fw::PlanDecode decoded = fw::decodePlanHex(std::string_view(body, length), planDraft);
  if (decoded != fw::PlanDecode::kOk) {
    sendPlanError(fw::planDecodeText(decoded));
    return;
  }
  planScratch = config->settings;
  planScratch.schedule.plan = planDraft;
  sendPlan(planScratch, true);
}

void handlePlanDefault() {
  if (!admit(true, true)) return;
  clearUserPlan();
  {
    Guard guard;
    livePlan = UserPlan();
    planVersion = planVersion + 1;
  }
  sendPlan(liveSettingsCopy(), false);
}

// Rysowanie z telefonu (C11, docs/18_rysowanie.md)
// Wszystkie zapytania niosą numer strony (?o=, losowy, z localStorage). Usługa (logika/rysunki.h) stoi pod mutexem
// DrawingLock; odpowiedzi to krótkie JSON-y z polem "kod" (strona tłumaczy je na polski), a numer ostatniej paczki
// ("seq") pozwala stronie zsynchronizować licznik po błędzie.
struct DrawReply {
  int http;
  const char* kod;
};

DrawReply drawReply(fw::DrawStatus status) {
  switch (status) {
    case fw::DrawStatus::kOk: return {200, "ok"};
    case fw::DrawStatus::kDuplicate: return {200, "powtorka"};
    case fw::DrawStatus::kBusy: return {409, "zajete"};
    case fw::DrawStatus::kNoSession: return {409, "brak_sesji"};
    case fw::DrawStatus::kBadPacket: return {400, "paczka"};
    case fw::DrawStatus::kBadSeq: return {409, "seq"};
    case fw::DrawStatus::kTooMany: return {429, "za_czesto"};
    case fw::DrawStatus::kNoMemory: return {503, "pamiec"};
    case fw::DrawStatus::kBadName: return {400, "nazwa"};
    case fw::DrawStatus::kBadSlot: return {400, "numer"};
    case fw::DrawStatus::kFull: return {409, "pelne"};
    case fw::DrawStatus::kNoSpace: return {503, "miejsce"};
    case fw::DrawStatus::kIo: return {500, "zapis"};
    case fw::DrawStatus::kNotFound: return {404, "brak"};
    case fw::DrawStatus::kCorrupt: return {500, "uszkodzony"};
  }
  return {500, "blad"};
}

void sendDrawReply(fw::DrawStatus status, unsigned seq, int slot) {
  const DrawReply reply = drawReply(status);
  char text[112];
  std::snprintf(text, sizeof text, "{\"ok\":%s,\"kod\":\"%s\",\"seq\":%u,\"n\":%d}", reply.http == 200 ? "true" : "false", reply.kod, seq, slot);
  sendJson(reply.http, text);
}

// Liczba dziesiętna z parametru adresu. -1: nie liczba albo za duża.
int64_t drawNumber(std::string_view text) {
  if (text.empty()) return -1;
  int64_t value = 0;
  for (const char c : text) {
    if (c < '0' || c > '9') return -1;
    value = value * 10 + (c - '0');
    if (value > 0xffffffffll) return -1;
  }
  return value;
}

// Numer strony (?o=, niezerowy) i numer rysunku (?n=, brak: 0). false: odpowiedź już wysłana.
bool drawArgs(uint32_t& owner, int& slot) {
  char query[96], a[24], b[16];
  if (httpd_req_get_url_query_str(req, query, sizeof query) != ESP_OK) query[0] = '\0';
  const int64_t o = drawNumber(queryArg(query, "o", a, sizeof a));
  const std::string_view n = queryArg(query, "n", b, sizeof b);
  const int64_t number = n.empty() ? 0 : drawNumber(n);
  if (o <= 0) {
    sendDrawReply(fw::DrawStatus::kNoSession, 0, 0);
    return false;
  }
  if (number < 0 || number > 1000) {
    sendDrawReply(fw::DrawStatus::kBadSlot, 0, 0);
    return false;
  }
  owner = static_cast<uint32_t>(o);
  slot = static_cast<int>(number);
  return true;
}

// POST /api/rysuj: jedna paczka (do 256 B, rdzeń sprawdza format i numer kolejny).
void handleDrawPacket() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  if (req->content_len > kDrawPacketMax) {
    sendJson(413, "{\"ok\":false,\"kod\":\"za_duze\"}");
    return;
  }
  uint8_t body[kDrawPacketMax];
  size_t length = 0;
  if (!readBody(reinterpret_cast<char*>(body), sizeof body, length)) {
    sendDrawReply(fw::DrawStatus::kBadPacket, 0, 0);
    return;
  }
  fw::DrawStatus status;
  unsigned seq;
  {
    DrawingLock drawing;
    status = drawing.service().packet(owner, body, length, monotonicMs());
    seq = drawing.service().lastSeq();
  }
  sendDrawReply(status, seq, 0);
}

// POST /api/rysuj/sesja?o=&k=start|stop
void handleDrawSession() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  char query[96], kind[12];
  if (httpd_req_get_url_query_str(req, query, sizeof query) != ESP_OK) query[0] = '\0';
  const std::string_view k = queryArg(query, "k", kind, sizeof kind);
  fw::DrawStatus status;
  unsigned seq;
  {
    DrawingLock drawing;
    const int64_t wall = utcNowMs();
    if (k == "start") {
      status = drawing.service().start(owner, monotonicMs());
    } else if (k == "stop") {
      status = drawing.service().stop(owner, monotonicMs(), wall > 0 ? static_cast<uint32_t>(wall / 1000) : 0);
    } else {
      status = fw::DrawStatus::kBadPacket;
    }
    seq = drawing.service().lastSeq();
  }
  sendDrawReply(status, seq, 0);
}

// GET /api/plotno?o=: surowe płótno (128x64 RGB, 24 576 B) dla strony właściciela, po kawałkach (mutex tylko na czas
// kopiowania kawałka do bufora na stosie). Nagłówek X-Seq: numer ostatniej paczki.
void handleCanvas() {
  if (!admit(false, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  unsigned seq = 0;
  fw::DrawStatus status;
  {
    DrawingLock drawing;
    status = drawing.service().touch(owner, monotonicMs());
    seq = drawing.service().lastSeq();
    if (status == fw::DrawStatus::kOk && drawing.service().livePixels() == nullptr) status = fw::DrawStatus::kNoSession;
  }
  if (status != fw::DrawStatus::kOk) {
    sendDrawReply(status, seq, 0);
    return;
  }
  char seqText[12];
  std::snprintf(seqText, sizeof seqText, "%u", seq);
  httpd_resp_set_type(req, "application/octet-stream");
  httpd_resp_set_hdr(req, "X-Seq", seqText);
  securityHeaders(false);
  constexpr size_t kPart = 1536;
  uint8_t part[kPart];
  const size_t total = kDrawCanvasBytes;
  for (size_t at = 0; at < total; at += kPart) {
    const size_t count = total - at < kPart ? total - at : kPart;
    {
      DrawingLock drawing;
      const Rgb* pixels = drawing.service().livePixels();
      if (pixels == nullptr) return;
      std::memcpy(part, reinterpret_cast<const uint8_t*>(pixels) + at, count);
    }
    if (httpd_resp_send_chunk(req, reinterpret_cast<const char*>(part), static_cast<ssize_t>(count)) != ESP_OK) return;
  }
  httpd_resp_send_chunk(req, nullptr, 0);
}

// GET /api/rysunki: lista zapisanych (tylko nazwy i liczniki, bez numeru strony).
void handleDrawList() {
  if (!admit(false, true)) return;
  {
    DrawingLock drawing;
    drawing.service().listJson(drawJson);
  }
  sendJson(200, drawJson);  // tekst w buforze czyta tylko zadanie serwera
}

// POST /api/rysunki/zapisz?o=&n=: nazwa w treści (UTF-8, do 24 B). n=0: pierwszy wolny numer.
void handleDrawSave() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  char raw[kRysNameBytes * 2];
  size_t length = 0;
  if (!readBody(raw, sizeof raw, length)) {
    sendDrawReply(fw::DrawStatus::kBadName, 0, 0);
    return;
  }
  char name[kRysNameBytes + 1];
  const size_t cleaned = rysNameClean(raw, length, name, sizeof name);
  name[cleaned] = '\0';
  fw::DrawStatus status;
  int saved = 0;
  unsigned seq;
  {
    DrawingLock drawing;
    const int64_t wall = utcNowMs();
    status = drawing.service().save(owner, slot, name, wall > 0 ? static_cast<uint32_t>(wall / 1000) : 0, monotonicMs(), &saved);
    seq = drawing.service().lastSeq();
  }
  sendDrawReply(status, seq, saved);
}

// POST /api/rysunki/otworz?o=&n=: wczytuje rysunek na płótno sesji (strona potem pobiera /api/plotno).
void handleDrawOpen() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  fw::DrawStatus status;
  unsigned seq;
  {
    DrawingLock drawing;
    status = drawing.service().open(owner, slot, monotonicMs());
    seq = drawing.service().lastSeq();
  }
  sendDrawReply(status, seq, slot);
}

// POST /api/rysunki/usun?o=&n=
void handleDrawDelete() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  fw::DrawStatus status;
  unsigned seq;
  bool wasPinned = false;
  {
    DrawingLock drawing;
    wasPinned = drawing.service().pinnedSlot() == slot;
    status = drawing.service().remove(owner, slot);
    seq = drawing.service().lastSeq();
  }
  if (status == fw::DrawStatus::kOk && wasPinned) {
    Guard guard;  // plik zniknął: wybór na stałe traci rysunek, pętla rysowania go anuluje (validateChoice)
    choiceAvail.drawingPinned = 0;
  }
  sendDrawReply(status, seq, slot);
}

// POST /api/rysunki/stale?o=&n=: n>0 wczytuje rysunek do pokazywania na stałe, n=0 zwalnia bufor. Samo przypięcie ekranu
// robi potem zwykłe polecenie "wybor" (minuty 0), które sprawdza, że rysunek jest gotowy.
void handleDrawPin() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  fw::DrawStatus status = fw::DrawStatus::kOk;
  bool pinned = false;
  {
    DrawingLock drawing;
    if (slot == 0) {
      drawing.service().unpin();
    } else {
      status = drawing.service().pin(slot);
    }
    pinned = drawing.service().pinnedSlot() >= 0;
  }
  if (status == fw::DrawStatus::kOk) {
    Guard guard;
    choiceAvail.drawingPinned = pinned ? 1 : 0;
  }
  sendDrawReply(status, 0, slot);
}

void handleFrame() {
  if (!admit(false, true)) return;
  if (frameSource == nullptr) {
    sendJson(503, "{\"blad\":\"brak klatki\"}");
    return;
  }
  httpd_resp_set_type(req, "application/octet-stream");
  securityHeaders(false);
  httpd_resp_send(req, reinterpret_cast<const char*>(frameSource->data()), static_cast<ssize_t>(kWidth) * kHeight * 3);
}

void handleRefresh() {
  if (!admit(true, true)) return;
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
  if (!admit(true, false)) return;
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
  if (!admit(true, false)) return;
  const uint32_t random[4] = {esp_random(), esp_random(), esp_random(), esp_random()};
  char query[200], pinBuf[80];
  if (httpd_req_get_url_query_str(req, query, sizeof query) != ESP_OK) query[0] = '\0';
  const std::string_view pin = queryArg(query, "pin", pinBuf, sizeof pinBuf);
  std::string token;
  fw::PairResult result;
  std::string saved;
  {
    Guard guard;
    result = auth.tryPin(pin, monotonicMs(), random, token);
    if (result == fw::PairResult::kOk) saved = auth.serialize();
  }
  switch (result) {
    case fw::PairResult::kOk:
      savePilotTokens(saved);
      {
        const std::string cookie = fw::cookieHeaderValue(token);  // musi żyć do końca wysyłania
        httpd_resp_set_type(req, "application/json; charset=utf-8");
        securityHeaders(false);
        httpd_resp_set_hdr(req, "Set-Cookie", cookie.c_str());
        httpd_resp_send(req, "{\"ok\":true}", HTTPD_RESP_USE_STRLEN);
      }
      Serial.println("pilot: sparowano telefon");
      return;
    case fw::PairResult::kWrongPin: sendJson(403, "{\"blad\":\"zly pin\"}"); return;
    case fw::PairResult::kNoPin: sendJson(410, "{\"blad\":\"najpierw pokaz pin\"}"); return;
    case fw::PairResult::kLocked: sendJson(429, "{\"blad\":\"przerwa\"}"); return;
  }
}

void handleLogoutAll() {
  if (!admit(true, true)) return;
  {
    Guard guard;
    auth.revokeAll();
  }
  savePilotTokens("");
  sendJson(200, "{\"ok\":true}");
}

void servePage(const char* type, const char* body, bool page) {
  if (!admit(false, false)) return;
  httpd_resp_set_type(req, type);
  securityHeaders(page);
  httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

void handleDrawJs() { servePage("text/javascript; charset=utf-8", kPilotDrawJs, false); }
void handlePlanJs() { servePage("text/javascript; charset=utf-8", kPilotPlanJs, false); }
void handleTextJs() { servePage("text/javascript; charset=utf-8", kPilotTextJs, false); }
void handleAlarmsJs() { servePage("text/javascript; charset=utf-8", kPilotAlarmsJs, false); }
void handleUpdateJs() { servePage("text/javascript; charset=utf-8", kPilotUpdateJs, false); }
void handleSelfTestJs() { servePage("text/javascript; charset=utf-8", kPilotSelfTestJs, false); }
void handlePage() { servePage("text/html; charset=utf-8", kPilotIndex, true); }
void handleCss() { servePage("text/css; charset=utf-8", kPilotCss, false); }
void handleJs() { servePage("text/javascript; charset=utf-8", kPilotJs, false); }
void handleManifest() { servePage("application/manifest+json; charset=utf-8", kPilotManifest, false); }
void handleIcon() {
  if (!admit(false, false)) return;
  httpd_resp_set_type(req, "image/png");
  securityHeaders(false);
  httpd_resp_send(req, reinterpret_cast<const char*>(kPilotIcon), static_cast<ssize_t>(kPilotIconSize));
}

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
