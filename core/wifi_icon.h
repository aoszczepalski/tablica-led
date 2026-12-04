#pragma once
// Mała przekreślona ikona WiFi (5x5 diod) w rogu, w którym dany ekran nic nie ma. Pomarańczowa, nie czerwona
// (właściciel słabo odróżnia czerwień od zieleni), wolno pulsuje.
#include <cstdint>

#include "framebuffer.h"
#include "scheduler.h"

namespace tablica {

// Ile milisekund bez WiFi, zanim ikona się pojawi.
constexpr int64_t kNoWifiIconDelayMs = 60 * 1000;
constexpr int kWifiIconPulseMs = 3000;

struct WifiIconSpot {
  int x, y;  // lewy górny róg ikony 5x5; wokół niej czarne tło 1 dioda
};
WifiIconSpot wifiIconSpot(Screen screen);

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

void drawNoWifiIcon(Canvas& frame, Screen screen, int64_t monotonicMs);

}  // namespace tablica
