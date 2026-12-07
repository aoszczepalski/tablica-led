#include "wifi_icon.h"

#include "colors.h"
#include "screens/day_screen.h"
#include "screens/spolki_screen.h"

namespace tablica {
namespace {

// Zwykła ikona WiFi: dwa łuki i kropka (przy 7x5 diod trzy łuki zlewają się w plamę).
const char* const kIcon[kWifiIconH] = {
    ".#####.",
    "#.....#",
    "..###..",
    ".......",
    "...#...",
};
constexpr Rgb kOrange = rgb(0xff8a1a);
constexpr Rgb kRed = rgb(0xff2020);

}  // namespace

WifiIconSpot wifiIconSpot(Screen screen, const BoardData* data) {
  switch (screen) {
    case Screen::kDay: return {(data != nullptr ? dayWeatherIconX(*data) : 100) + 1, 1};  // w miejscu ikony pogody
    case Screen::kMap: return {1, 1};         // lewy górny róg mapy
    case Screen::kSky: return {76, 1};        // między zegarem a symbolem pogody
    case Screen::kSolar: return {48, 1};      // między VOYAGER 1 a licznikiem
    case Screen::kXmas: return {1, 58};       // tam, gdzie dawniej BRAK WIFI
    case Screen::kMandelbrot: return {90, 57};  // między podpisem a zegarem
    case Screen::kWarsaw: return {1, 1};      // lewy górny róg miasta
    case Screen::kHeat: return {112, 22};     // wolna kolumna między mapą a skalą
    case Screen::kWig20:
    case Screen::kMag7: return {kSpolkiWifiX, kSpolkiWifiY};  // wolny odcinek nagłówka przed zegarem
    case Screen::kCalendar: return {84, 1};   // między widokiem a zegarem
    case Screen::kDrawing: return {1, 1};     // rysunek: lewy górny róg (ikona i tak pojawia się dopiero po 60 s bez WiFi)
    case Screen::kText: return {40, 1};       // między zegarem a napisem WRACA ZA
    default: return {1, 1};
  }
}

void drawNoWifiIcon(Canvas& frame, Screen screen, int64_t monotonicMs, const BoardData* data) {
  if (screen == Screen::kTest) return;
  const WifiIconSpot spot = wifiIconSpot(screen, data);
  // Mruga na przemian pomarańczowym i czerwonym (pół okresu każdy).
  const Rgb c = monotonicMs % kWifiIconPulseMs < kWifiIconPulseMs / 2 ? kOrange : kRed;
  frame.rect(spot.x - 1, spot.y - 1, kWifiIconW + 2, kWifiIconH + 2, color::kBlack);
  for (int y = 0; y < kWifiIconH; ++y) {
    for (int x = 0; x < kWifiIconW; ++x) {
      if (kIcon[y][x] == '#') frame.set(spot.x + x, spot.y + y, c);
    }
  }
}

}  // namespace tablica
