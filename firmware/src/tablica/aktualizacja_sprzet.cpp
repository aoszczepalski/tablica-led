#include "aktualizacja_sprzet.h"

#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_ota_ops.h>
#include <esp_random.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <cstdio>
#include <cstring>

#include "lacze.h"
#include "pamiec_modelu.h"
#include "pilot_serwer.h"
#include "siec.h"

#ifndef NUMER_WERSJI
#define NUMER_WERSJI 0
#endif

namespace fw = tablica::fw;

namespace {

SemaphoreHandle_t stateLock = nullptr;
fw::UpdateController* controller = nullptr;  // w PSRAM
std::string json;                            // stały bufor GET /api/akt (od progu PSRAM)
void (*wakeHook)() = nullptr;

int64_t monotonicMs() { return esp_timer_get_time() / 1000; }

struct StateGuard {
  StateGuard() { xSemaphoreTake(stateLock, portMAX_DELAY); }
  ~StateGuard() { xSemaphoreGive(stateLock); }
};

bool runningPendingVerify() {
  esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
         state == ESP_OTA_IMG_PENDING_VERIFY;
}

class BoardPort : public fw::UpdatePort {
 public:
  explicit BoardPort(bool wifi) : wifi_(wifi) {}
  ~BoardPort() override { close(); }

  void lock() override { xSemaphoreTake(stateLock, portMAX_DELAY); }
  void unlock() override { xSemaphoreGive(stateLock); }
  int64_t nowMs() override { return monotonicMs(); }
  bool online() override { return wifi_ && wifiConnected() && utcNowMs() >= 0; }
  bool pendingVerify() override { return runningPendingVerify(); }
  size_t largestInternalBlock() override { return heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL); }
  uint8_t* allocate(size_t bytes, bool internal) override {
    return static_cast<uint8_t*>(
        heap_caps_malloc(bytes, (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM) | MALLOC_CAP_8BIT));
  }
  void release(uint8_t* buffer) override { heap_caps_free(buffer); }

  // Bez przekierowań: adres wydań jest jeden i odpowiada wprost; cokolwiek innego niż 200 to błąd.
  bool open(const char* url, int64_t& contentLength) override {
    close();
    contentLength = 0;
    esp_http_client_config_t http = {};
    http.url = url;
    http.crt_bundle_attach = esp_crt_bundle_attach;
    http.timeout_ms = 20000;
    http.buffer_size = static_cast<int>(fw::kOtaBufferBytes);  // powyżej progu 2048 B, więc w PSRAM
    client_ = esp_http_client_init(&http);
    if (client_ == nullptr) return false;
    if (esp_http_client_open(client_, 0) != ESP_OK) return false;
    const int64_t length = esp_http_client_fetch_headers(client_);
    if (length < 0 || esp_http_client_get_status_code(client_) != 200) return false;
    contentLength = length;
    return true;
  }
  int read(uint8_t* dst, size_t capacity) override {
    if (client_ == nullptr) return kReadError;
    const int got = esp_http_client_read(client_, reinterpret_cast<char*>(dst), static_cast<int>(capacity));
    if (got == -ESP_ERR_HTTP_EAGAIN) return kReadTimeout;
    return got < 0 ? kReadError : got;
  }
  void close() override {
    if (client_ != nullptr) esp_http_client_cleanup(client_);
    client_ = nullptr;
  }

  uint32_t slotBytes() override {
    const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
    return next == nullptr ? 0 : next->size;
  }
  // Zapis sektor po sektorze (bez długiego kasowania całego slotu na początku). Zawsze do NIEaktywnego slotu.
  bool otaBegin() override {
    slot_ = esp_ota_get_next_update_partition(nullptr);
    return slot_ != nullptr && esp_ota_begin(slot_, OTA_WITH_SEQUENTIAL_WRITES, &handle_) == ESP_OK;
  }
  bool otaWrite(const uint8_t* data, size_t size) override { return esp_ota_write(handle_, data, size) == ESP_OK; }
  bool otaEnd() override { return esp_ota_end(handle_) == ESP_OK; }
  void otaAbort() override { esp_ota_abort(handle_); }
  bool otaActivate() override { return slot_ != nullptr && esp_ota_set_boot_partition(slot_) == ESP_OK; }

 private:
  bool wifi_;
  esp_http_client_handle_t client_ = nullptr;
  const esp_partition_t* slot_ = nullptr;
  esp_ota_handle_t handle_ = 0;
};

}  // namespace

void updateBegin(void (*wake)()) {
  wakeHook = wake;
  stateLock = xSemaphoreCreateMutex();
  ModelInPsram inPsram;
  controller = new fw::UpdateController();
  json.reserve(fw::kOtaJsonCapacity);
  json = "{\"s\":0}";
}

bool updateCommand(const char* query, fw::UpdateReply& reply) {
  if (controller == nullptr || stateLock == nullptr) return false;
  bool wake = false;
  {
    StateGuard guard;
    if (!fw::applyUpdateCommand(query, *controller, monotonicMs(), esp_random(), runningPendingVerify(), reply)) return false;
    wake = controller->hasJob();
  }
  if (wake && wakeHook != nullptr) wakeHook();
  return true;
}

const std::string& updateStatusJson() {
  if (controller != nullptr && stateLock != nullptr) {
    StateGuard guard;
    controller->jsonInto(json, monotonicMs());
  }
  return json;
}

bool updateCode(char (&out)[5]) {
  out[0] = '\0';
  if (controller == nullptr || stateLock == nullptr) return false;
  StateGuard guard;
  std::snprintf(out, sizeof out, "%.4s", controller->codeToShow(monotonicMs()));
  return out[0] != '\0';
}

bool updateBlanking() {
  if (controller == nullptr || stateLock == nullptr) return false;
  StateGuard guard;
  return controller->blanking();
}

void updateRunPending(const fw::DeviceConfig& config) {
  if (controller == nullptr || stateLock == nullptr) return;
  fw::UpdateJob job;
  {
    StateGuard guard;
    job = controller->job();
  }
  if (job == fw::UpdateJob::kNone) return;
  const bool wifi = wifiAcquire(config);
  if (wifi) syncClock();
  tlsLock();  // jedna sesja TLS naraz: samoloty F8 czekają, dane.json pobiera to samo zadanie
  bool restart = false;
  {
    BoardPort port(wifi);
    fw::UpdateRun run(*controller, port, NUMER_WERSJI, WERSJA);
    while (run.step()) vTaskDelay(1);  // oddech dla serwera pilota i zadania bezczynności
    restart = run.restartWanted();
    fw::UpdateStage stage;
    fw::UpdateError error;
    int percent;
    char version[16];
    {
      StateGuard guard;
      stage = controller->stage();
      error = controller->error();
      percent = controller->percent();
      std::snprintf(version, sizeof version, "%s", controller->releaseKnown() ? controller->release().version : "?");
    }
    Serial.printf("aktualizacja: etap %d, blad '%s', %d%%\n", static_cast<int>(stage), fw::updateErrorCode(error), percent);
    // Wynik instalacji zostaje w dzienniku (pamięć nieulotna). Samego sprawdzenia nie zapisujemy.
    char line[120];
    if (restart) {
      std::snprintf(line, sizeof line, "aktualizacja z pilota: zapisana wersja %s, restart", version);
      pilotLogEvent(line);
    } else if (job == fw::UpdateJob::kInstall && stage == fw::UpdateStage::kFailed) {
      std::snprintf(line, sizeof line, "aktualizacja z pilota nieudana: %s przy %d%%, wersja bez zmian",
                    fw::updateErrorCode(error), percent);
      pilotLogEvent(line);
    }
  }
  tlsUnlock();
  if (wifi) wifiRelease();
  if (restart) {
    delay(2000);  // telefon zdąży przeczytać "restart"
    esp_restart();
  }
}
