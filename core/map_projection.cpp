#include "map_projection.h"

#include <cmath>

#include "astro.h"
#include "framebuffer.h"

namespace tablica {

const MapProjection kMapProjections[kMapVariantCount] = {
    {0.35, false, 0.0},
    {0.35, true, -10.0},
    {0.0, true, -10.0},
};

namespace {
int gVariant = 0;

double g(double t, bool stretch) { return stretch ? 0.5 * (t + std::sin(kPi * t / 2)) : t; }

double gInverse(double value, bool stretch) {
  if (!stretch) return value;
  double lo = -1, hi = 1;
  for (int i = 0; i < 40; ++i) {
    const double mid = (lo + hi) / 2;
    (g(mid, true) < value ? lo : hi) = mid;
  }
  return (lo + hi) / 2;
}

double scale(const MapProjection& p, double latDeg) { return 1 - p.c * (1 - std::cos(latDeg * kRad)); }
}  // namespace

int mapVariant() { return gVariant; }

void setMapVariant(int variant) { gVariant = variant < 0 || variant >= kMapVariantCount ? 0 : variant; }

MapPoint projectToMap(double lonDeg, double latDeg) {
  const MapProjection& p = kMapProjections[gVariant];
  const double t = (std::fmod(std::fmod(lonDeg - p.lon0 + 540, 360) + 360, 360) - 180) / 180;
  const double u = 0.5 + 0.5 * g(t, p.stretch) * scale(p, latDeg);
  return {u * kWidth, (90 - latDeg) / (180.0 / kHeight)};
}

bool unprojectFromMap(double x, double y, double& lonDeg, double& latDeg) {
  const MapProjection& p = kMapProjections[gVariant];
  latDeg = 90 - y * (180.0 / kHeight);
  const double value = (x / kWidth - 0.5) * 2 / scale(p, latDeg);
  if (std::fabs(value) >= 1) return false;
  const double t = gInverse(value, p.stretch);
  lonDeg = std::fmod(std::fmod(p.lon0 + 180 * t + 540, 360) + 360, 360) - 180;
  return true;
}

}  // namespace tablica
