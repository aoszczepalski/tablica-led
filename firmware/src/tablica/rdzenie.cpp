#include "rdzenie.h"

#include <Arduino.h>

#include "stosy.h"

namespace {
tablica::MandelbrotJob pending = nullptr;
void* pendingContext = nullptr;
SemaphoreHandle_t go = nullptr;
SemaphoreHandle_t done = nullptr;

// Rdzeń 0 dzieli się z pobieraniem danych i WiFi; między klatkami zadanie śpi.
void worker(void*) {
  for (;;) {
    xSemaphoreTake(go, portMAX_DELAY);
    pending(pendingContext, 1, 2);
    xSemaphoreGive(done);
  }
}
}  // namespace

bool beginSecondCore() {
  go = xSemaphoreCreateBinary();
  done = xSemaphoreCreateBinary();
  if (go == nullptr || done == nullptr) return false;
  return xTaskCreatePinnedToCore(worker, "liczenie", tablica::fw::kStackCompute, nullptr, 1, nullptr, 0) == pdPASS;
}

void runOnBothCores(tablica::MandelbrotJob job, void* context) {
  pending = job;
  pendingContext = context;
  xSemaphoreGive(go);
  job(context, 0, 2);
  xSemaphoreTake(done, portMAX_DELAY);
}
