#include "panel_model.h"

#include <cmath>

namespace tablica {

double panelDuty(uint8_t value, int bits) {
  // CIE 1931: jasność postrzegana L* (0..100) na strumień światła (0..1).
  const double lightness = value * 100.0 / 255.0;
  const double linear =
      lightness <= 8.0 ? lightness / 903.3 : std::pow((lightness + 16.0) / 116.0, 3.0);
  const int clamped = bits < 1 ? 1 : (bits > 8 ? 8 : bits);
  const double steps = (1 << clamped) - 1;
  return std::floor(linear * steps + 0.5) / steps;
}

uint8_t previewChannel(uint8_t value, int bits, double brightnessPercent) {
  const double share = brightnessPercent < 0 ? 0 : (brightnessPercent > 100 ? 1 : brightnessPercent / 100.0);
  const double linear = panelDuty(value, bits) * share;
  const double encoded = linear <= 0.0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
  return static_cast<uint8_t>(std::floor(encoded * 255.0 + 0.5));
}

}  // namespace tablica
