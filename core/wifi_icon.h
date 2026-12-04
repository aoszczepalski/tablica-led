#pragma once
// Mała ikona WiFi (7x5 diod) w rogu, w którym dany ekran nic nie ma. Mruga pomarańczowym `#ff8a1a`
// i czerwonym `#ff2020` (decyzja właściciela 4.12.2026).
#include <cstdint>

#include "data_model.h"
#include "framebuffer.h"
#include "scheduler.h"

namespace tablica {

// Ile milisekund bez WiFi, zanim ikona się pojawi.
constexpr int64_t kNoWifiIconDelayMs = 60 * 1000;
constexpr int kWifiIconPulseMs = 1600;  // pełny okres mrugania (pomarańcz, czerwień)

constexpr int kWifiIconW = 7;
constexpr int kWifiIconH = 5;

struct WifiIconSpot {
  int x, y;  // lewy górny róg ikony 7x5; wokół niej czarne tło 1 dioda
};
// Na ekranie Dzień ikona stoi w miejscu ikony pogody (dane o temperaturze wyznaczają jej kolumnę), bo w górnym
// pasku nie ma wolnego miejsca; na czas braku WiFi zasłania więc symbol pogody.
WifiIconSpot wifiIconSpot(Screen screen, const BoardData* data = nullptr);

// Śledzi brak WiFi: ikona dopiero po kNoWifiIconDelayMs ciągłego braku, znika od razu po połączeniu.
class NoWifiTimer {
 public:
  bool update(bool wifiLost, int64_t monotonicMs) {
    if (!wifiLost) {
      since_ = -1;
      return false;
    }
    if (since_ < 0) since_ = monotonicMs;
    return monotonicMs - since_ >= kNoWifiIconDelayMs;
  }

 private:
  int64_t since_ = -1;
};

void drawNoWifiIcon(Canvas& frame, Screen screen, int64_t monotonicMs, const BoardData* data = nullptr);

}  // namespace tablica
