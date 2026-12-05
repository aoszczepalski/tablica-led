// docs/F8_warszawa.md, punkty 6.1-6.2 i 7. Nie sprawdzone na sprzęcie: certyfikaty obu serwerów,
// pamięć wewnętrzna w czasie pokazu i stabilność WiFi obok paneli.
#include "samoloty.h"

#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>

#include <cstring>
#include <new>
#include <string>
#include <string_view>

#include "f8_data.h"
#include "f8_siec.h"
#include "lacze.h"
#include "siec.h"
#include "stosy.h"

using namespace tablica;

namespace {

PlanesDiag diag;  // pisze tylko zadanie "samoloty"; odczyt pod blokadą

struct Planes {
  F8Traffic traffic;
  fw::F8RouteCache routes;
  F8Snapshot snapshot;  // świeżo wczytany odczyt, zanim trafi do modelu
  F8View view;          // do wyboru tras (osobny od widoku pętli programu)
  char reply[fw::kF8MaxReply];
  std::size_t length = 0;
  bool tooLong = false;
};

const fw::DeviceConfig* config = nullptr;
Planes* planes = nullptr;
SemaphoreHandle_t lock = nullptr;
volatile bool wanted = false;

esp_err_t onData(esp_http_client_event_t* event) {
  if (event->event_id != HTTP_EVENT_ON_DATA) return ESP_OK;
  Planes& p = *static_cast<Planes*>(event->user_data);
  const auto size = static_cast<std::size_t>(event->data_len);
  // Ponad limit nic więcej nie zapisujemy; cała odpowiedź będzie potraktowana jak błąd.
  if (p.tooLong || p.length + size > sizeof p.reply) {
    p.tooLong = true;
  } else {
    std::memcpy(p.reply + p.length, event->data, size);
    p.length += size;
  }
  return ESP_OK;
}

esp_http_client_handle_t openClient(const char* url) {
  esp_http_client_config_t c = {};
  c.url = url;
  c.crt_bundle_attach = esp_crt_bundle_attach;  // weryfikacja certyfikatu serwera
  c.timeout_ms = 8000;
  c.buffer_size = 4096;
  c.user_agent = "tablica-led-esp32";  // bez danych właściciela; bez prośby o gzip
  c.keep_alive_enable = true;
  c.event_handler = onData;
  c.user_data = planes;
  return esp_http_client_init(&c);
}

// Jedno zapytanie. Zwraca kod HTTP albo -1; treść w planes->reply. Wołać pod blokadą TLS.
int get(esp_http_client_handle_t client) {
  planes->length = 0;
  planes->tooLong = false;
  const esp_err_t error = esp_http_client_perform(client);
  const int status = esp_http_client_get_status_code(client);
  if (error != ESP_OK) {
    esp_http_client_close(client);
    return status >= 300 ? status : -1;
  }
  return status;
}

void askRoute(const char* callsign, fw::F8RouteBudget& budget) {
  const std::string url = std::string(fw::kF8RouteUrl) + callsign;
  tlsLock();  // zamyka połączenie z samolotami: jedna sesja TLS naraz
  const esp_http_client_handle_t client = openClient(url.c_str());
  int status = -1;
  if (client != nullptr) {
    status = get(client);
    esp_http_client_cleanup(client);
  }
  tlsUnlock();
  budget.asked(utcNowMs());
  F8Route route;
  const bool found = status == 200 && !planes->tooLong &&
                     parseF8RouteReply(std::string_view(planes->reply, planes->length), route);
  if (status == 403 || status == 429) budget.stop();
  if (found || status == 404 || status == 200) {
    xSemaphoreTake(lock, portMAX_DELAY);
    planes->routes.store(callsign, found ? &route : nullptr, utcNowMs());
    xSemaphoreGive(lock);
  }
  Serial.printf("samoloty: trasa HTTP %d\n", status);
}

bool lookup(const void* cache, const char* callsign, F8Route& out) {
  return static_cast<const fw::F8RouteCache*>(cache)->find(callsign, utcNowMs(), out);
}

void task(void*) {
  fw::F8PollPlan plan;
  fw::F8RouteBudget budget;
  esp_http_client_handle_t client = nullptr;
  bool showing = false, onSpare = false, memoryLow = false;
  uint32_t polls = 0;
  const auto close = [&client]() {
    if (client == nullptr) return;
    tlsLock(client);
    esp_http_client_cleanup(client);
    client = nullptr;
    tlsKeeping(nullptr);
    tlsUnlock();
  };
  for (;;) {
    if (!wanted || utcNowMs() < 0) {
      if (showing) {
        close();
        wifiRelease();
        showing = false;
      }
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    if (!showing) {
      if (!wifiAcquire(*config)) {
        vTaskDelay(pdMS_TO_TICKS(fw::kF8PollSeconds * 1000));
        continue;
      }
      showing = true;
      onSpare = false;
      plan.beginShow(utcNowMs());
      budget.beginShow();
      xSemaphoreTake(lock, portMAX_DELAY);
      f8Clear(planes->traffic);
      xSemaphoreGive(lock);
    }
    // Pamięć sprawdzamy tylko przed otwarciem nowego połączenia i według bieżących wartości (audyt C-01).
    // Brak pamięci to czekanie, nie trwałe wyłączenie: po pobraniu danych pamięć wraca.
    if (client == nullptr) {
      const size_t freeNow = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
      const size_t blockNow = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
      const bool allowed = fw::f8MemoryAllowsConnect(freeNow, blockNow);
      if (allowed == memoryLow) {  // zmiana stanu: jedna linia w dzienniku, nie co sekundę
        memoryLow = !allowed;
        if (memoryLow) {
          Serial.printf("samoloty: za malo pamieci wewnetrznej (wolne %u B, blok %u B), czekam\n", static_cast<unsigned>(freeNow),
                        static_cast<unsigned>(blockNow));
        } else {
          Serial.println("samoloty: pamiec wewnetrzna wrocila, F8 na zywo dziala");
        }
      }
      if (memoryLow) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        continue;
      }
    }
    const int64_t now = utcNowMs();
    if (plan.due(now)) {
      if (plan.spare() != onSpare) {
        close();
        onSpare = plan.spare();
      }
      if (!wifiAcquire(*config)) {  // sprawdza i w razie potrzeby wznawia połączenie
        plan.result(-1, false, now);
        continue;
      }
      wifiRelease();
      tlsLock(client);
      if (client == nullptr) client = openClient(onSpare ? fw::kF8SpareUrl : fw::kF8MainUrl);
      int status = -1;
      if (client != nullptr) {
        tlsKeeping(client);
        status = get(client);
      }
      const bool usable =
          status == 200 && !planes->tooLong &&
          parseF8Reply(std::string_view(planes->reply, planes->length), utcNowMs(), planes->snapshot);
      tlsUnlock();
      plan.result(status, usable, now);
      xSemaphoreTake(lock, portMAX_DELAY);
      diag.lastMs = utcNowMs();
      diag.lastStatus = status;
      if (!usable) {
        diag.errorMs = diag.lastMs;
        diag.errorStatus = status;
      }
      xSemaphoreGive(lock);
      if (usable) {
        xSemaphoreTake(lock, portMAX_DELAY);
        f8Add(planes->traffic, planes->snapshot);
        xSemaphoreGive(lock);
      }
      if (++polls % 6 == 1 || status != 200) {
        Serial.printf("samoloty: HTTP %d, %d samolotow, %u B, najmniej wolnej pamieci %u B\n", status,
                      usable ? planes->snapshot.count : 0, static_cast<unsigned>(planes->length),
                      static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
      }
      if (plan.stopped()) close();
      continue;
    }
    if (budget.mayAsk(now)) {
      char callsign[kF8CallSize] = {};
      xSemaphoreTake(lock, portMAX_DELAY);
      f8Evaluate(planes->traffic, now, &lookup, &planes->routes, planes->view);
      for (int i = 0; i < planes->view.count; ++i) {
        const F8Plane& p = planes->view.planes[i];
        if (p.wantsRoute && fw::f8SafeCallsign(p.name) && !planes->routes.known(p.name, now)) {
          std::memcpy(callsign, p.name, kF8CallSize);
          break;
        }
      }
      xSemaphoreGive(lock);
      // Trasa tylko, gdy do następnego zapytania o samoloty zostało dość czasu.
      if (callsign[0] != 0 && plan.nextMs() - now > 4000) askRoute(callsign, budget);
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

}  // namespace

bool beginPlanes(const fw::DeviceConfig& deviceConfig) {
  void* memory = ps_malloc(sizeof(Planes));
  if (memory == nullptr) return false;
  planes = new (memory) Planes();
  config = &deviceConfig;
  lock = xSemaphoreCreateMutex();
  return lock != nullptr && xTaskCreatePinnedToCore(task, "samoloty", fw::kStackPlanes, nullptr, 1, nullptr, 0) == pdPASS;
}

void planesWanted(bool value) { wanted = value; }

PlanesDiag planesDiag() {
  PlanesDiag out;
  if (planes == nullptr) return out;
  xSemaphoreTake(lock, portMAX_DELAY);
  out = diag;
  xSemaphoreGive(lock);
  return out;
}

void planesView(int64_t nowMs, F8View& out) {
  out.count = out.labelCount = 0;
  out.lastDataMs = -1;
  if (planes == nullptr) return;
  xSemaphoreTake(lock, portMAX_DELAY);
  f8Evaluate(planes->traffic, nowMs, &lookup, &planes->routes, out);
  xSemaphoreGive(lock);
}
