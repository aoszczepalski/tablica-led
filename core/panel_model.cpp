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

namespace {
double linearLight(uint8_t value) {
  const double lightness = value * 100.0 / 255.0;
  return lightness <= 8.0 ? lightness / 903.3 : std::pow((lightness + 16.0) / 116.0, 3.0);
}
const int kBayer4[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
}  // namespace

int ditheredCode(uint8_t value, int bits, int x, int y, bool dither) {
  static double table[256];
  static int tableBits = 0;
  const int clamped = bits < 1 ? 1 : (bits > 8 ? 8 : bits);
  if (clamped != tableBits) {
    for (int v = 0; v < 256; ++v) table[v] = linearLight(static_cast<uint8_t>(v)) * ((1 << clamped) - 1);
    tableBits = clamped;
  }
  const int max = (1 << clamped) - 1;
  // Ciemne kanały: obcięcie w dół (żadnych jasnych kropek); bez ditheringu: zwykłe zaokrąglenie.
  const double threshold =
      value < kDitherMinChannel ? 0.0 : dither ? (kBayer4[y & 3][x & 3] + 0.5) / 16.0 : 0.5;
  const int code = static_cast<int>(std::floor(table[value] + threshold));
  return code > max ? max : code;
}

uint8_t codeToPanelValue(int code, int bits) {
  const int clamped = bits < 1 ? 1 : (bits > 8 ? 8 : bits);
  return static_cast<uint8_t>(code << (8 - clamped));
}

uint8_t previewChannelDithered(uint8_t value, int bits, double brightnessPercent, int x, int y, bool dither) {
  const int clamped = bits < 1 ? 1 : (bits > 8 ? 8 : bits);
  const double share = brightnessPercent < 0 ? 0 : (brightnessPercent > 100 ? 1 : brightnessPercent / 100.0);
  const double linear = ditheredCode(value, bits, x, y, dither) / static_cast<double>((1 << clamped) - 1) * share;
  const double encoded = linear <= 0.0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
  return static_cast<uint8_t>(std::floor(encoded * 255.0 + 0.5));
}

uint8_t previewChannel(uint8_t value, int bits, double brightnessPercent) {
  const double share = brightnessPercent < 0 ? 0 : (brightnessPercent > 100 ? 1 : brightnessPercent / 100.0);
  const double linear = panelDuty(value, bits) * share;
  const double encoded = linear <= 0.0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
  return static_cast<uint8_t>(std::floor(encoded * 255.0 + 0.5));
}

}  // namespace tablica
