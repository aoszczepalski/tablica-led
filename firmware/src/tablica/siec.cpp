#include "siec.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <sys/time.h>
#include <time.h>

#include <cstdlib>
#include <cstring>
#include <strings.h>

namespace fw = tablica::fw;

namespace {

constexpr const char* kDataUrl = "https://api.github.com/repos/aoszczepalski/tablica-led-dane/contents/dane.json";
constexpr std::size_t kMaxBody = 200 * 1024;
// Wcześniejsza chwila oznacza zegar jeszcze nieustawiony (czerwiec 2026).
constexpr time_t kEarliest = 1780000000;

struct Reply {
  std::string body;
  std::string etag;
  int rateRemaining = -1;
  bool tooLong = false;
};

esp_err_t onEvent(esp_http_client_event_t* event) {
  auto* reply = static_cast<Reply*>(event->user_data);
  if (event->event_id == HTTP_EVENT_ON_HEADER) {
    if (strcasecmp(event->header_key, "etag") == 0) reply->etag = event->header_value;
    if (strcasecmp(event->header_key, "x-ratelimit-remaining") == 0) reply->rateRemaining = atoi(event->header_value);
  } else if (event->event_id == HTTP_EVENT_ON_DATA) {
    if (reply->body.size() + static_cast<std::size_t>(event->data_len) > kMaxBody) reply->tooLong = true;
    else reply->body.append(static_cast<const char*>(event->data), static_cast<std::size_t>(event->data_len));
  }
  return ESP_OK;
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

}  // namespace

int64_t utcNowMs() {
  timeval now = {};
  gettimeofday(&now, nullptr);
  if (now.tv_sec < kEarliest) return -1;
  return static_cast<int64_t>(now.tv_sec) * 1000 + now.tv_usec / 1000;
}

bool connectWifi(const fw::DeviceConfig& config) {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("tablica");
  WiFi.begin(config.wifiName.c_str(), config.wifiPassword.empty() ? nullptr : config.wifiPassword.c_str());
  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > 25000) return false;
    delay(200);
  }
  return true;
}

void disconnectWifi() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

bool wifiConnected() { return WiFi.status() == WL_CONNECTED; }

bool syncClock() {
  configTime(0, 0, "pool.ntp.org", "time.google.com");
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
  Reply reply;
  esp_http_client_handle_t client = openClient(kDataUrl, reply);
  if (client == nullptr) return result;
  const std::string authorization = "Bearer " + token;  // tylko w nagłówku, nigdy w adresie ani dzienniku
  esp_http_client_set_header(client, "Authorization", authorization.c_str());
  esp_http_client_set_header(client, "Accept", "application/vnd.github.raw+json");
  esp_http_client_set_header(client, "X-GitHub-Api-Version", "2026-03-10");
  if (!etag.empty()) esp_http_client_set_header(client, "If-None-Match", etag.c_str());
  const esp_err_t error = esp_http_client_perform(client);
  result.status = esp_http_client_get_status_code(client);
  esp_http_client_cleanup(client);
  // Przy 401 biblioteka zgłasza błąd, ale kod odpowiedzi jest znany.
  if (error != ESP_OK && result.status <= 0) {
    Serial.printf("pobieranie: blad polaczenia %s\n", esp_err_to_name(error));
    return result;
  }
  result.outcome = fw::classifyResponse(result.status, reply.rateRemaining);
  if (result.outcome == fw::FetchOutcome::kNewData) {
    if (error != ESP_OK || reply.tooLong) result.outcome = fw::FetchOutcome::kRetry;
    else result.body = std::move(reply.body), result.etag = std::move(reply.etag);
  }
  return result;
}

std::string downloadPublic(const char* url) {
  Reply reply;
  esp_http_client_handle_t client = openClient(url, reply);
  if (client == nullptr) return {};
  const esp_err_t error = esp_http_client_perform(client);
  const int status = esp_http_client_get_status_code(client);
  esp_http_client_cleanup(client);
  return error == ESP_OK && status == 200 && !reply.tooLong ? reply.body : std::string();
}
