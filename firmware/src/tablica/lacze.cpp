#include "lacze.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_timer.h>

#include <atomic>

#include "f8_siec.h"
#include "siec.h"

namespace {
SemaphoreHandle_t wifiMutex = nullptr;
SemaphoreHandle_t tlsMutex = nullptr;
tablica::fw::WifiUsers users;
esp_http_client_handle_t kept = nullptr;
uint32_t keptGotIp = 0;  // licznik "dostaliśmy adres" z chwili ostatniego użycia utrzymywanego połączenia

std::atomic<uint32_t> disconnects{0};
std::atomic<int> lastReason{0};
std::atomic<uint32_t> lastDisconnectS{0};
std::atomic<uint32_t> gotIp{0};

// Wywoływane z zadania systemowego WiFi: tylko liczniki, nic więcej.
void onWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    ++disconnects;
    lastReason = info.wifi_sta_disconnected.reason;
    lastDisconnectS = static_cast<uint32_t>(esp_timer_get_time() / 1000000);
  } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    ++gotIp;
  }
}
}  // namespace

WifiEvents wifiEvents() {
  WifiEvents e;
  e.disconnects = disconnects;
  e.lastReason = lastReason;
  e.lastDisconnectS = lastDisconnectS;
  e.gotIp = gotIp;
  return e;
}

uint32_t wifiIpValue() { return wifiConnected() ? static_cast<uint32_t>(WiFi.localIP()) : 0; }

std::string wifiIpText() { return wifiConnected() ? std::string(WiFi.localIP().toString().c_str()) : std::string(); }

bool beginLink() {
  WiFi.onEvent(onWifiEvent);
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
  // Po nowym połączeniu z WiFi (też z inną siecią i innym adresem) utrzymywane połączenie TLS jest martwe:
  // zamykamy je, a następne zapytanie otworzy nowe.
  else if (kept != nullptr && keptGotIp != gotIp.load()) esp_http_client_close(kept);
}

void tlsUnlock() { xSemaphoreGive(tlsMutex); }

void tlsKeeping(esp_http_client_handle_t client) {
  kept = client;
  keptGotIp = gotIp.load();
}
