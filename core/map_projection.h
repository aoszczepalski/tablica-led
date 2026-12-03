#pragma once
// Rzut mapy świata na pełny prostokąt 128x64 diod: liniowy (równokątny), długość 0 pośrodku, wiersze to
// szerokość geograficzna (2,8125 stopnia na diodę). Tak samo w tools/mapy/rzut.py. Wszystko na mapie (ląd, noc, Słońce,
// ISS, miasta) idzie przez ten rzut.
namespace tablica {

struct MapPoint {
  double x, y;  // w diodach, liczby rzeczywiste
};
MapPoint projectToMap(double lonDeg, double latDeg);
// Środek diody (x + 0.5, y + 0.5) lub dowolny punkt w diodach -> długość i szerokość. Zawsze true (mapa jest pełnym
// prostokątem); wartość zwracana zostaje dla zgodności z wywołaniami.
bool unprojectFromMap(double x, double y, double& lonDeg, double& latDeg);

}  // namespace tablica
