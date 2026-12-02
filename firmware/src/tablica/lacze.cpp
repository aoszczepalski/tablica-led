#include "lacze.h"

#include <Arduino.h>

#include "f8_siec.h"
#include "siec.h"

namespace {
SemaphoreHandle_t wifiMutex = nullptr;
SemaphoreHandle_t tlsMutex = nullptr;
tablica::fw::WifiUsers users;
esp_http_client_handle_t kept = nullptr;
}  // namespace

bool beginLink() {
  wifiMutex = xSemaphoreCreateMutex();
  tlsMutex = xSemaphoreCreateMutex();
  return wifiMutex != nullptr && tlsMutex != nullptr;
}

bool wifiAcquire(const tablica::fw::DeviceConfig& config) {
  xSemaphoreTake(wifiMutex, portMAX_DELAY);
  users.add();
  // Także kolejny użytkownik sprawdza połączenie: mogło się zerwać.
  const bool ok = wifiConnected() || connectWifi(config);
  if (!ok && users.remove()) disconnectWifi();
  xSemaphoreGive(wifiMutex);
  return ok;
}

bool wifiEnsure(const tablica::fw::DeviceConfig& config) {
  xSemaphoreTake(wifiMutex, portMAX_DELAY);
  const bool ok = wifiConnected() || connectWifi(config);
  xSemaphoreGive(wifiMutex);
  return ok;
}

void wifiRelease() {
  xSemaphoreTake(wifiMutex, portMAX_DELAY);
  if (users.remove()) disconnectWifi();
  xSemaphoreGive(wifiMutex);
}

void tlsLock(esp_http_client_handle_t keep) {
  xSemaphoreTake(tlsMutex, portMAX_DELAY);
  if (kept != nullptr && kept != keep) esp_http_client_close(kept);
}

void tlsUnlock() { xSemaphoreGive(tlsMutex); }

void tlsKeeping(esp_http_client_handle_t client) { kept = client; }
