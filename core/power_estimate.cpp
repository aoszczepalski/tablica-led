#include "power_estimate.h"

#include <cmath>
#include <cstdint>

#include "panel_model.h"

namespace tablica {

double estimateAmps(const Canvas& frame, int bits, double brightnessPercent, const PowerModel& model) {
  // Tablica wypełnień i histogram wartości zamiast tysięcy działań w podwójnej precyzji:
  // na tablicy liczymy to dla każdej klatki.
  static double duty[256];
  static int dutyBits = 0;
  if (bits != dutyBits) {
    for (int v = 0; v < 256; ++v) duty[v] = panelDuty(static_cast<uint8_t>(v), bits);
    dutyBits = bits;
  }
  uint32_t count[256] = {};
  const Rgb* p = frame.data();
  for (int i = 0; i < frame.width() * frame.height(); ++i) {
    ++count[p[i].r];
    ++count[p[i].g];
    ++count[p[i].b];
  }
  double sum = 0.0;
  for (int v = 0; v < 256; ++v) {
    if (count[v] != 0) sum += count[v] * duty[v];
  }
  const double share = brightnessPercent < 0 ? 0 : (brightnessPercent > 100 ? 1 : brightnessPercent / 100.0);
  return model.idleAmps + sum / (kWidth * kHeight * 3) * model.fullWhiteAmps * share;
}

double effectiveLimitAmps(double limitAmps) {
  // Porównanie z NaN daje false, więc zła wartość też kończy się twardym sufitem.
  return limitAmps < kHardCurrentLimitAmps ? limitAmps : kHardCurrentLimitAmps;
}

double limitedBrightness(const Canvas& frame, int bits, double requestedPercent, double limitAmpsSetting,
                         const PowerModel& model) {
  const double limitAmps = effectiveLimitAmps(limitAmpsSetting);
  if (estimateAmps(frame, bits, requestedPercent, model) <= limitAmps) return requestedPercent;
  const double idle = model.idleAmps;
  // Prąd ponad spoczynkowy rośnie proporcjonalnie do jasności.
  const double perPercent = (estimateAmps(frame, bits, 100, model) - idle) / 100;
  if (!(perPercent > 0) || !(limitAmps > idle)) return 0;
  return std::floor((limitAmps - idle) / perPercent * 10) / 10;
}

PowerModel calibratedPower(double wattsBlack, double wattsGray, int bits) {
  const PowerModel plain;
  if (!(wattsBlack >= 1 && wattsBlack <= 15 && wattsGray >= wattsBlack + 1 && wattsGray <= 80)) return plain;
  // Z gniazdka na 5 V paneli. Przyjęta wysoka sprawność zasilacza daje raczej za duży prąd,
  // więc ogranicznik pozostaje po bezpiecznej stronie.
  const double idle = wattsBlack * kSupplyEfficiency / 5;
  const double gray = wattsGray * kSupplyEfficiency / 5;
  PowerModel model;
  model.idleAmps = idle < 0.4 ? 0.4 : idle > 1.6 ? 1.6 : idle;
  const double full = (gray - idle) / panelDuty(kCalibrationGray, bits);
  model.fullWhiteAmps = full < 8 ? 8 : full > 24 ? 24 : full;
  return model;
}

}  // namespace tablica
