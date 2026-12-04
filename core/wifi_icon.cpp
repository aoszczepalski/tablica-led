#include "wifi_icon.h"

#include <cmath>

#include "colors.h"

namespace tablica {
namespace {

// Łuk, kropka i ukośna kreska (przekreślenie) przez środek.
const char* const kIcon[5] = {
    ".####",
    "#..##",
    "..#..",
    ".#...",
    "#.#..",
};
constexpr Rgb kOrange = rgb(0xff8a1a);

}  // namespace

WifiIconSpot wifiIconSpot(Screen screen) {
  switch (screen) {
    case Screen::kDay: return {94, 1};        // między napisem stanu a pogodą
    case Screen::kMap: return {1, 1};         // lewy górny róg mapy
    case Screen::kSky: return {76, 1};        // między zegarem a symbolem pogody
    case Screen::kSolar: return {48, 1};      // między VOYAGER 1 a licznikiem
    case Screen::kXmas: return {1, 58};       // tam, gdzie dawniej BRAK WIFI
    case Screen::kMandelbrot: return {90, 57};  // między podpisem a zegarem
    case Screen::kWarsaw: return {1, 1};      // lewy górny róg miasta
    default: return {1, 1};
  }
}

void drawNoWifiIcon(Canvas& frame, Screen screen, int64_t monotonicMs) {
  if (screen == Screen::kTest) return;
  const WifiIconSpot spot = wifiIconSpot(screen);
  // Powolne pulsowanie 45% do 100% jasności.
  const double phase = std::fmod(static_cast<double>(monotonicMs % kWifiIconPulseMs) / kWifiIconPulseMs, 1.0);
  const double k = 0.725 + 0.275 * std::sin(phase * 2 * 3.14159265358979);
  const Rgb c{static_cast<uint8_t>(kOrange.r * k), static_cast<uint8_t>(kOrange.g * k),
              static_cast<uint8_t>(kOrange.b * k)};
  frame.rect(spot.x - 1, spot.y - 1, 7, 7, color::kBlack);
  for (int y = 0; y < 5; ++y) {
    for (int x = 0; x < 5; ++x) {
      if (kIcon[y][x] == '#') frame.set(spot.x + x, spot.y + y, c);
    }
  }
}

}  // namespace tablica
