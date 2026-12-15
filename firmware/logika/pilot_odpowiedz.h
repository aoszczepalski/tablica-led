#pragma once
// Odpowiedź /api/stan i sprawdzenie zapytania pilota w przenośnej logice: tę samą ścieżkę woła serwer na tablicy
// (pilot_serwer.cpp) i test pamięci (tests/test_wytrzymalosc.cpp, 500 zapytań z licznikiem alokacji).
// Zasada: po rozgrzewce zapytanie nie alokuje niczego; stan, bufor JSON i wiersze Diagnostyki mają stałą pojemność.
#include <cstdint>
#include <string>
#include <string_view>

#include "linie.h"
#include "pilot.h"

namespace tablica {
namespace fw {

// Werdykt sprawdzenia zapytania: kolejność jak dawniej (adres, potem nagłówki polecenia, potem parowanie).
enum class RequestVerdict : uint8_t { kOk, kWrongHost, kRejected, kNotPaired };

// Wołać pod blokadą stanu (czyta listę sparowanych telefonów). Bez alokacji.
RequestVerdict judgeRequest(const PilotAuth& auth, std::string_view host, std::string_view origin, bool hasPilotHeader,
                            std::string_view cookie, bool post, bool needsAuth);

// Wartości chwilowe wpisywane do stanu przy każdym zapytaniu o stan (czas, pamięć, WiFi, nadzór).
struct LiveFields {
  int64_t nowMs = 0;
  uint32_t freeHeap = 0;
  uint32_t minFreeInternal = 0;
  int wifiRssi = 0;
  std::string_view ip;
  uint32_t wifiDisconnects = 0;
  int wifiLastReason = 0;
  int64_t wifiLastDisconnectAgoS = -1;
  int64_t wifiDownS = 0;
  int64_t wifiLongestDownS = 0;
  uint32_t wifiReconnectTries = 0;
  int wifiNetNumber = 0;  // aktywna sieć (1 albo 2), 0: brak połączenia
  int wifiNetCount = 0;
  std::string_view wifiNetName;  // tylko nazwy sieci (SSID), nigdy hasła
  std::string_view wifiNet1;
  std::string_view wifiNet2;
  int64_t wifiSwitchMs = 0;      // ostatnie przełączenie sieci (UTC, ms), 0: nie było od startu albo zegar nieustawiony
  uint32_t wifiSwitches = 0;
  int wifiNetResult[2] = {0, 0};  // WifiResult (wifi_wynik.h) ostatniej próby każdej sieci
  int wifiNetCode[2] = {0, 0};    // kod ESP-IDF tej próby
  uint32_t serverRestarts = 0;
  uint32_t serverProbeFails = 0;
  uint32_t serverRequests = 0;
  bool mdnsRunning = false;
  uint32_t mdnsRestarts = 0;
  int64_t uptimeS = 0;
  std::string_view resetReason;
  int64_t planesMs = 0;
  int planesStatus = 0;
  int64_t planesErrorMs = 0;
  int planesErrorStatus = 0;
  const LineList* crashLog = nullptr;     // dziennik awarii (z pamięci nieulotnej, odczyt co kilka sekund)
  const LineList* pilotMemory = nullptr;  // wiersze pamięci pilota (start, zapytania)
};

struct ResponseBufferStats {
  uint32_t builds = 0;           // zbudowane odpowiedzi stanu
  uint32_t lastBytes = 0;        // rozmiar ostatniej
  uint32_t peakBytes = 0;        // największa
  uint32_t capacity = 0;         // pojemność bufora JSON teraz
  uint32_t capacityChanges = 0;  // ile razy pojemność się zmieniła po utworzeniu (rośnie: odpowiedź nie mieści się w buforze)
  uint32_t linesReserved = 0;    // bajty w rezerwowych napisach list wierszy stanu (stała pojemność, nie rośnie bez końca)
};

// Stan do pokazania i bufor JSON o stałej pojemności. Jedna instancja, używana pod jedną blokadą: pilotReport()
// (pętla rysowania, co sekundę) wpisuje stan w miejscu, zapytanie o stan dopisuje pola chwilowe i buduje JSON.
class StatusBuffer {
 public:
  StatusBuffer();
  void publish(const PilotStatus& status) { status_ = status; }
  // Zwraca JSON w stałym buforze; ważny do następnego wywołania.
  const std::string& build(const LiveFields& live);
  // Jak build, ale rzadko czytane wiersze Diagnostyki (GET /api/diagnostyka), w tym samym buforze.
  const std::string& buildDiagnostics(const LiveFields& live);
  const ResponseBufferStats& stats() const { return stats_; }

 private:
  void apply(const LiveFields& live);
  void trackCapacity();
  PilotStatus status_;
  std::string json_;
  ResponseBufferStats stats_;
};

}  // namespace fw
}  // namespace tablica
