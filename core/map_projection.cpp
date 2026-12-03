#include "map_projection.h"

#include <cmath>

#include "assets/maps_gen.h"
#include "framebuffer.h"

namespace tablica {
namespace {
constexpr double kDegPerRow = 180.0 / kHeight;
constexpr int kNodes = gen::kMapColumnNodes;

int rowOf(double y) {
  const int row = static_cast<int>(std::floor(y));
  return row < 0 ? 0 : row >= kHeight ? kHeight - 1 : row;
}
}  // namespace

MapPoint projectToMap(double lonDeg, double latDeg) {
  const double y = (90 - latDeg) / kDegPerRow;
  const uint16_t* nodes = gen::kMapColumns[rowOf(y)];
  const double t = std::fmod(std::fmod(lonDeg + 180, 360) + 360, 360);
  int i = static_cast<int>(std::floor(t));
  if (i > kNodes - 2) i = kNodes - 2;
  const double f = t - i;
  return {(nodes[i] * (1 - f) + nodes[i + 1] * f) / 256.0, y};
}

bool unprojectFromMap(double x, double y, double& lonDeg, double& latDeg) {
  latDeg = 90 - y * kDegPerRow;
  const uint16_t* nodes = gen::kMapColumns[rowOf(y)];
  const double target = x * 256;
  int lo = 0, hi = kNodes - 1;  // nodes rosną; szukamy odcinka z target
  while (hi - lo > 1) {
    const int mid = (lo + hi) / 2;
    (nodes[mid] <= target ? lo : hi) = mid;
  }
  const double span = nodes[hi] - nodes[lo];
  double f = span > 0 ? (target - nodes[lo]) / span : 0;
  f = f < 0 ? 0 : f > 1 ? 1 : f;
  lonDeg = std::fmod(std::fmod(lo + f - 180 + 540, 360) + 360, 360) - 180;
  return true;
}

}  // namespace tablica
