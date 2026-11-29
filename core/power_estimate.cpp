#include "power_estimate.h"

#include <cmath>

#include "panel_model.h"

namespace tablica {

double estimateAmps(const Canvas& frame, int bits, double brightnessPercent) {
  double duty[256];
  for (int v = 0; v < 256; ++v) duty[v] = panelDuty(static_cast<uint8_t>(v), bits);
  double sum = 0.0;
  const Rgb* p = frame.data();
  for (int i = 0; i < frame.width() * frame.height(); ++i) sum += duty[p[i].r] + duty[p[i].g] + duty[p[i].b];
  const double share = brightnessPercent < 0 ? 0 : (brightnessPercent > 100 ? 1 : brightnessPercent / 100.0);
  return kPanelCount * kIdleAmpsPerPanel + sum / (kWidth * kHeight * 3) * kFullWhiteAmps * share;
}

double limitedBrightness(const Canvas& frame, int bits, double requestedPercent, double limitAmps) {
  if (estimateAmps(frame, bits, requestedPercent) <= limitAmps) return requestedPercent;
  const double idle = kPanelCount * kIdleAmpsPerPanel;
  // Prąd ponad spoczynkowy rośnie proporcjonalnie do jasności.
  const double perPercent = (estimateAmps(frame, bits, 100) - idle) / 100;
  if (!(perPercent > 0) || !(limitAmps > idle)) return 0;
  return std::floor((limitAmps - idle) / perPercent * 10) / 10;
}

}  // namespace tablica
