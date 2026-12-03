#include "map_projection.h"

#include <cmath>

#include "framebuffer.h"

namespace tablica {

namespace {
// Tabela wiersz <-> szerokość (te same węzły co tools/mapy/rzut.py): góra mapy 84 N, do 56 S liniowo 2,8125 stopnia
// na wiersz, Ocean Południowy (56-66 S) w 1,5 wiersza, Antarktyda w pozostałych wierszach.
constexpr double kDegPerRow = 2.8125;
constexpr double kY[4] = {0.0, 140.0 / kDegPerRow, 140.0 / kDegPerRow + 1.5, static_cast<double>(kHeight)};
constexpr double kLat[4] = {84.0, -56.0, -66.0, -90.0};
}  // namespace

MapPoint projectToMap(double lonDeg, double latDeg) {
  const double t = std::fmod(std::fmod(lonDeg + 180, 360) + 360, 360);
  double y;
  if (latDeg > kLat[0]) {
    y = (kLat[0] - latDeg) / kDegPerRow;  // powyżej 84 N: poza mapą (ujemny wiersz)
  } else {
    int i = 0;
    while (i < 2 && latDeg < kLat[i + 1]) ++i;
    y = kY[i] + (kLat[i] - latDeg) / (kLat[i] - kLat[i + 1]) * (kY[i + 1] - kY[i]);
  }
  return {t / 360 * kWidth, y};
}

bool unprojectFromMap(double x, double y, double& lonDeg, double& latDeg) {
  lonDeg = x / kWidth * 360 - 180;
  int i = 0;
  while (i < 2 && y > kY[i + 1]) ++i;
  latDeg = kLat[i] + (y - kY[i]) / (kY[i + 1] - kY[i]) * (kLat[i + 1] - kLat[i]);
  return true;
}

}  // namespace tablica
