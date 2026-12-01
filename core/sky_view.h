#pragma once
// Prawdziwe niebo nad miejscem obserwacji dla ekranu świątecznego: Słońce, Księżyc, cztery planety
// i jasne gwiazdy we współrzędnych horyzontalnych. Liczone funkcjami z astro.h (te same co F2-F4),
// katalog gwiazd i precesja z design/finalna/zrodla_js/geo_astro.js.
#include <cstdint>

#include "colors.h"

namespace tablica {

struct SkyObject {
  double az = 0, alt = 0;  // stopnie; azymut od północy przez wschód
  double mag = 0;          // jasność gwiazdowa
  Rgb color{0, 0, 0};
  bool planet = false;
  bool pleiades = false;  // rysowane jako trzy słabe diody
};

constexpr int kMaxSkyObjects = 48;

struct SkyView {
  double latitude = 52.23;  // miejsce obserwacji, stopnie
  double sunAz = 180, sunAlt = -30;
  double moonAz = 0, moonAlt = -30;  // wysokość topocentryczna (z paralaksą)
  double moonLit = 0;                // oświetlona część tarczy, 0-1
  double moonElongation = 0;         // odległość kątowa od Słońca, stopnie
  int count = 0;
  SkyObject objects[kMaxSkyObjects];  // najpierw planety, potem gwiazdy
};

SkyView computeSkyView(int64_t utcMs, double latDeg, double lonDeg);

}  // namespace tablica
