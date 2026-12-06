#pragma once
// WiFi, czas z NTP i pobieranie dane.json. WiFi włączone tylko na czas pobierania.
#include <cstdint>
#include <string>

#include "konfiguracja.h"
#include "pliki_dodatkowe.h"
#include "pobieranie.h"

// Chwila UTC w milisekundach albo -1, dopóki zegar nie jest ustawiony.
int64_t utcNowMs();

// Włączanie i wyłączanie WiFi; w programie tablicy woła je tylko lacze.cpp i portal.
bool connectWifi(const tablica::fw::DeviceConfig& config);
void disconnectWifi();
bool wifiConnected();
bool syncClock();

struct Download {
  tablica::fw::FetchOutcome outcome = tablica::fw::FetchOutcome::kRetry;
  std::string body;  // tylko dla kNewData
  std::string etag;
  int status = 0;
  tablica::fw::FetchTrace trace;  // pamięć wewnętrzna przed, w trakcie i po pobraniu
  std::string failure;  // przyczyna nieudanego pobrania po polsku (pusta, gdy się udało)
};

// Pobiera dane.json z prywatnego repo (HTTPS z weryfikacją certyfikatu).
Download downloadData(const std::string& token, const std::string& etag);

// Plik dodatkowy (spolki.json, kalendarz.json) z prywatnego repo: ten sam token, osobne połączenie, krótszy limit treści.
// Wołać pod blokadą TLS, po sprawdzeniu zgody na połączenie według pamięci (pliki_dodatkowe.h).
struct ExtraDownload {
  tablica::fw::FileResult result = tablica::fw::FileResult::kError;
  std::string body;  // tylko dla kNew
  std::string etag;
  int status = 0;
  std::string failure;  // przyczyna po polsku, gdy się nie udało
};
ExtraDownload downloadExtra(const char* url, const std::string& token, const std::string& etag);

// Publiczny plik (instalator): treść albo pusty napis.
std::string downloadPublic(const char* url);
