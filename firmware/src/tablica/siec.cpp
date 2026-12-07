#include "siec.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <sys/time.h>
#include <time.h>

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <esp_timer.h>

#include "odpowiedz_http.h"
#include "wifi_sieci.h"
#include "wspolne/pamiec.h"

namespace fw = tablica::fw;

namespace {

// Dwie znane sieci: decyzje w firmware/logika/wifi_sieci, tutaj tylko jedna próba połączenia przez Arduino WiFi.
// Kod powodu ostatniego rozłączenia STA w bieżącej próbie (ESP-IDF wifi_err_reason_t). Zdarzenie przychodzi z zadania
// systemowego WiFi; zapisujemy tylko liczbę. Własnego rozłączenia (ASSOC_LEAVE, wołamy WiFi.disconnect między próbami)
// nie liczymy: to nie jest przyczyna porażki.
std::atomic<int> attemptReason{0};
bool reasonCallbackRegistered = false;

void onAttemptEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event != ARDUINO_EVENT_WIFI_STA_DISCONNECTED) return;
  const int reason = static_cast<int>(info.wifi_sta_disconnected.reason);
  if (reason != fw::kReasonAssocLeave) attemptReason = reason;
}

class ArduinoRadio : public fw::WifiRadio {
 public:
  // keepAccessPoint: tryb ustawień (portal) zostawia punkt dostępu tablicy włączony.
  explicit ArduinoRadio(bool keepAccessPoint) : keepAp_(keepAccessPoint) {}
  bool tryConnect(const std::string& name, const std::string& password, uint32_t timeoutMs, int& reasonCode) override {
    WiFi.mode(keepAp_ ? WIFI_AP_STA : WIFI_STA);
    WiFi.setHostname("tablica");
    WiFi.setAutoReconnect(true);
    if (!first_) WiFi.disconnect(false, false);  // zostawia radio włączone, kończy poprzednią (nieudaną) próbę
    first_ = false;
    attemptReason = 0;
    WiFi.begin(name.c_str(), password.empty() ? nullptr : password.c_str());
    const uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED) {
      if (millis() - start > timeoutMs) {
        reasonCode = attemptReason.load();
        return false;
      }
      delay(200);
    }
    reasonCode = 0;
    return true;
  }

 private:
  bool keepAp_;
  bool first_ = true;
};

fw::WifiNetworks networks;  // dotykane tylko pod blokadą WiFi (lacze.cpp: wifiAcquire, wifiEnsure)
bool networksStarted = false;
std::atomic<int> netCount{0};
std::atomic<int> netActive{-1};
std::atomic<uint32_t> netSwitches{0};
std::atomic<bool> netHasSwitch{false};
std::atomic<uint32_t> netSwitchUptimeS{0};
std::atomic<uint32_t> netAttempt[fw::kWifiAttemptSlots] = {};  // wynik | kod << 8 (tylko RAM)

uint32_t uptimeSeconds() { return static_cast<uint32_t>(esp_timer_get_time() / 1000000); }

constexpr const char* kDataUrl = "https://api.github.com/repos/aoszczepalski/tablica-led-dane/contents/dane.json";
constexpr std::size_t kMaxBody = 200 * 1024;
// Wcześniejsza chwila oznacza zegar jeszcze nieustawiony (czerwiec 2026).
constexpr time_t kEarliest = 1780000000;

// Treść i nagłówki odpowiedzi: pojemność treści rezerwowana jednym blokiem (PSRAM), bez podwajania od pustego napisu
// (firmware/logika/odpowiedz_http.h, testy: tests/test_pobieranie_pamiec.cpp).
using Reply = fw::BodyCollector;

esp_err_t onEvent(esp_http_client_event_t* event) {
  auto* reply = static_cast<Reply*>(event->user_data);
  if (event->event_id == HTTP_EVENT_ON_HEADER) {
    if (event->header_key != nullptr && event->header_value != nullptr) reply->header(event->header_key, event->header_value);
  } else if (event->event_id == HTTP_EVENT_ON_DATA) {
    reply->data(static_cast<const char*>(event->data), static_cast<std::size_t>(event->data_len));
  }
  return ESP_OK;
}

// Nagłówek "Authorization: Bearer <token>" z bufora na stosie (bez tymczasowego napisu w pamięci wewnętrznej).
// Token nigdy w adresie ani dzienniku. Zbyt długi token (ponad bufor) to odmowa, nie obcięcie: obcięty dawałby 401.
bool setAuthorization(esp_http_client_handle_t client, const std::string& token) {
  char authorization[320];
  const int length = snprintf(authorization, sizeof authorization, "Bearer %s", token.c_str());
  if (length < 0 || static_cast<std::size_t>(length) >= sizeof authorization) return false;
  esp_http_client_set_header(client, "Authorization", authorization);
  return true;
}

esp_http_client_handle_t openClient(const char* url, Reply& reply) {
  esp_http_client_config_t config = {};
  config.url = url;
  config.crt_bundle_attach = esp_crt_bundle_attach;  // weryfikacja certyfikatu serwera
  config.timeout_ms = 15000;
  config.buffer_size = 4096;
  config.buffer_size_tx = 2048;
  config.user_agent = "tablica-led-esp32";
  config.event_handler = onEvent;
  config.user_data = &reply;
  return esp_http_client_init(&config);
}

fw::HeapSample heapSample() {
  fw::HeapSample s;
  s.freeBytes = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  s.largestBlock = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  s.minEver = static_cast<uint32_t>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
  return s;
}

}  // namespace

int64_t utcNowMs() {
  timeval now = {};
  gettimeofday(&now, nullptr);
  if (now.tv_sec < kEarliest) return -1;
  return static_cast<int64_t>(now.tv_sec) * 1000 + now.tv_usec / 1000;
}

bool connectWifi(const fw::DeviceConfig& config, bool keepAccessPoint) {
  if (!reasonCallbackRegistered) {
    reasonCallbackRegistered = true;
    WiFi.onEvent(onAttemptEvent);
  }
  if (!networksStarted) {
    networks.begin(config, uptimeSeconds());
    networksStarted = true;
  }
  ArduinoRadio radio(keepAccessPoint);
  const bool ok = networks.connect(config, radio, uptimeSeconds());
  const fw::WifiNetState& state = networks.state();
  netCount = config.wifiCount();
  netActive = state.active;
  netSwitches = state.switches;
  netHasSwitch = state.hasSwitch;
  netSwitchUptimeS = state.lastSwitchUptimeS;
  for (int i = 0; i < fw::kWifiAttemptSlots; ++i) {
    netAttempt[i] = static_cast<uint32_t>(state.last.net[i].result) | static_cast<uint32_t>(state.last.net[i].reasonCode) << 8;
  }
  int preferred = 0;
  if (networks.takePersist(preferred)) saveLastNetwork(preferred);  // tylko numer sieci, nigdy hasło
  if (ok) {
    // Tylko nazwa sieci (nie hasło).
    Serial.printf("WiFi: siec %d z %d (%s)\n", state.active + 1, config.wifiCount(),
                  fw::wifiNetworkName(config, state.active).c_str());
  } else if (config.wifiCount() > 0) {
    Serial.printf("WiFi: brak polaczenia (%d sieci sprobowano, rundy nieudane: %u)\n", config.wifiCount(),
                  static_cast<unsigned>(state.failedRounds));
  }
  return ok;
}

WifiNetInfo wifiNetInfo() {
  WifiNetInfo info;
  info.count = netCount;
  info.active = netActive;
  info.switches = netSwitches;
  info.hasSwitch = netHasSwitch;
  info.lastSwitchUptimeS = netSwitchUptimeS;
  for (int i = 0; i < fw::kWifiAttemptSlots; ++i) {
    const uint32_t packed = netAttempt[i];
    info.attempts.net[i].result = static_cast<fw::WifiResult>(packed & 0xff);
    info.attempts.net[i].reasonCode = static_cast<int>(packed >> 8);
  }
  return info;
}

void disconnectWifi() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

bool wifiConnected() { return WiFi.status() == WL_CONNECTED; }

bool syncClock() {
  // configTime() zatrzymuje i uruchamia SNTP od nowa oraz ustawia zmienną TZ (setenv w newlib prawdopodobnie przy każdym
  // wywołaniu zostawia po sobie mały blok; niezmierzone na sprzęcie). Wołane przy każdym pobraniu mogło to dawać po
  // kilkadziesiąt bajtów pamięci wewnętrznej na obieg. Dlatego tylko, gdy zegar nie jest ustawiony albo od ostatniego razu minęły 2 godziny;
  // w pozostałych obiegach SNTP pracuje dalej samo (lwIP odpytuje serwer domyślnie co godzinę, gdy WiFi działa).
  static bool configured = false;
  static uint32_t configuredMs = 0;
  constexpr uint32_t kResyncMs = 2UL * 60UL * 60UL * 1000UL;
  const bool clockSet = utcNowMs() >= 0;
  if (configured && clockSet && millis() - configuredMs < kResyncMs) return true;
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  configured = true;
  configuredMs = millis();
  const uint32_t start = millis();
  while (utcNowMs() < 0) {
    if (millis() - start > 15000) return false;
    delay(200);
  }
  delay(1000);  // chwila na korektę także wtedy, gdy zegar był już ustawiony
  return true;
}

Download downloadData(const std::string& token, const std::string& etag) {
  Download result;
  Reply reply(kMaxBody);
  result.trace.before = heapSample();
  esp_http_client_handle_t client = openClient(kDataUrl, reply);
  if (client == nullptr) return result;
  if (!setAuthorization(client, token)) {
    esp_http_client_cleanup(client);
    result.failure = "token dłuższy niż bufor nagłówka";
    return result;
  }
  esp_http_client_set_header(client, "Accept", "application/vnd.github.raw+json");
  esp_http_client_set_header(client, "X-GitHub-Api-Version", "2026-03-10");
  if (!etag.empty()) esp_http_client_set_header(client, "If-None-Match", etag.c_str());
  const esp_err_t error = esp_http_client_perform(client);
  result.status = esp_http_client_get_status_code(client);
  const int errnoValue = esp_http_client_get_errno(client);
  result.trace.during = heapSample();  // połączenie TLS jeszcze otwarte
  esp_http_client_cleanup(client);
  result.trace.after = heapSample();
  result.trace.valid = true;
  Serial.printf("pobieranie: pamiec wewnetrzna: %s\n", fw::describeHeapTrace(result.trace).c_str());
  // Pamięć wewnętrzna w chwili błędu: bez niej nie da się odróżnić braku pamięci na TLS od innych przyczyn.
  const auto describe = [&]() {
    fw::FetchFailure failure;
    failure.status = result.status;
    failure.error = static_cast<int>(error);
    failure.errnoValue = errnoValue;
    failure.freeInternal = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    failure.largestInternal = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    result.failure = fw::describeFetchFailure(failure, esp_err_to_name(error), reply.body);
    Serial.printf("pobieranie: NIEUDANE: %s\n", result.failure.c_str());
  };
  // Przy 401 biblioteka zgłasza błąd, ale kod odpowiedzi jest znany.
  if (error != ESP_OK && result.status <= 0) {
    describe();
    return result;
  }
  result.outcome = fw::classifyResponse(result.status, reply.rateRemaining);
  if (result.outcome == fw::FetchOutcome::kRetry || result.outcome == fw::FetchOutcome::kAccessDenied) describe();
  if (result.outcome == fw::FetchOutcome::kNewData) {
    if (error != ESP_OK || reply.tooLong) {
      result.outcome = fw::FetchOutcome::kRetry;
      describe();
    }
    else result.body = std::move(reply.body), result.etag = std::move(reply.etag);
  }
  return result;
}

ExtraDownload downloadExtra(const char* url, const std::string& token, const std::string& etag) {
  ExtraDownload result;
  Reply reply(fw::kExtraMaxBody);
  esp_http_client_handle_t client = openClient(url, reply);
  if (client == nullptr) {
    result.failure = "nie udało się utworzyć klienta HTTP (brak pamięci)";
    return result;
  }
  if (!setAuthorization(client, token)) {
    esp_http_client_cleanup(client);
    result.failure = "token dłuższy niż bufor nagłówka";
    return result;
  }
  esp_http_client_set_header(client, "Accept", "application/vnd.github.raw+json");
  esp_http_client_set_header(client, "X-GitHub-Api-Version", "2026-03-10");
  if (!etag.empty()) esp_http_client_set_header(client, "If-None-Match", etag.c_str());
  const esp_err_t error = esp_http_client_perform(client);
  result.status = esp_http_client_get_status_code(client);
  const int errnoValue = esp_http_client_get_errno(client);
  esp_http_client_cleanup(client);
  fw::FetchFailure failure;
  failure.status = result.status;
  failure.error = static_cast<int>(error);
  failure.errnoValue = errnoValue;
  failure.freeInternal = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  failure.largestInternal = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  if (error != ESP_OK && result.status <= 0) {
    result.result = fw::FileResult::kError;
    result.failure = fw::describeFetchFailure(failure, esp_err_to_name(error), reply.body);
    return result;
  }
  result.result = fw::classifyExtraResponse(result.status, reply.rateRemaining);
  if (result.result == fw::FileResult::kNew) {
    if (error != ESP_OK || reply.tooLong) {
      result.result = fw::FileResult::kError;
      result.failure = reply.tooLong ? "plik dłuższy niż 16 KB, odrzucony" : fw::describeFetchFailure(failure, esp_err_to_name(error), reply.body);
    } else {
      result.body = std::move(reply.body);
      result.etag = std::move(reply.etag);
    }
  } else if (result.result != fw::FileResult::kNotModified) {
    result.failure = fw::describeFetchFailure(failure, esp_err_to_name(error), reply.body);
  }
  return result;
}

std::string downloadPublic(const char* url) {
  Reply reply(kMaxBody);
  esp_http_client_handle_t client = openClient(url, reply);
  if (client == nullptr) return {};
  const esp_err_t error = esp_http_client_perform(client);
  const int status = esp_http_client_get_status_code(client);
  esp_http_client_cleanup(client);
  return error == ESP_OK && status == 200 && !reply.tooLong ? reply.body : std::string();
}
