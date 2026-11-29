#include "power_estimate.h"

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

}  // namespace tablica
