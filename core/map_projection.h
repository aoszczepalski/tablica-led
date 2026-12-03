#pragma once
// Rzut mapy świata na 128x64 diod. Ta sama matematyka co tools/mapy/rzut.py (tam powstają mapy).
//   u = 0.5 + 0.5 * g(t) * k(lat),  t = (lon - lon0) / 180,  k = 1 - c (1 - cos lat)
//   g(t) = t albo 0.5 (t + sin(pi t / 2)) (rozciągnięty środek, ściśnięte brzegi mapy)
// Wiersze to szerokość geograficzna liniowo. Wszystko na mapie (ląd, noc, Słońce, ISS, miasta) idzie przez ten rzut.
namespace tablica {

struct MapProjection {
  double c;
  bool stretch;
  double lon0;
};

constexpr int kMapVariantCount = 3;
extern const MapProjection kMapProjections[kMapVariantCount];

// Aktywny wariant rzutu (domyślnie wybrany przez właściciela; przełączany tylko do podglądu i testów).
int mapVariant();
void setMapVariant(int variant);

struct MapPoint {
  double x, y;  // w diodach, liczby rzeczywiste
};
MapPoint projectToMap(double lonDeg, double latDeg);
// Środek diody (x + 0.5, y + 0.5) lub dowolny punkt w diodach -> długość i szerokość. false: poza mapą (przy biegunach).
bool unprojectFromMap(double x, double y, double& lonDeg, double& latDeg);

}  // namespace tablica
