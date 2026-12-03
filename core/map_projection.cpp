#include "map_projection.h"

#include <cmath>

#include "framebuffer.h"

namespace tablica {

MapPoint projectToMap(double lonDeg, double latDeg) {
  const double t = std::fmod(std::fmod(lonDeg + 180, 360) + 360, 360);
  return {t / 360 * kWidth, (90 - latDeg) / (180.0 / kHeight)};
}

bool unprojectFromMap(double x, double y, double& lonDeg, double& latDeg) {
  lonDeg = x / kWidth * 360 - 180;
  latDeg = 90 - y * (180.0 / kHeight);
  return true;
}

}  // namespace tablica
