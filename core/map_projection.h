#pragma once
// Rzut mapy świata na pełny prostokąt 128x64 diod. Tabela kolumn dla każdego wiersza (core/assets/maps_gen.*) powstaje
// w tools/mapy/rzut.py: poniżej 40 stopni N długość liniowo, na północy kolumny rozdzielane nierówno (więcej miejsca
// w oceanie). Wiersze to szerokość geograficzna liniowo. Wszystko na mapie (ląd, noc, Słońce, ISS, miasta) idzie
// przez ten rzut.
namespace tablica {

struct MapPoint {
  double x, y;  // w diodach, liczby rzeczywiste
};
MapPoint projectToMap(double lonDeg, double latDeg);
// Środek diody (x + 0.5, y + 0.5) lub dowolny punkt w diodach -> długość i szerokość. Zawsze true (mapa jest pełnym
// prostokątem); wartość zwracana zostaje dla zgodności z wywołaniami.
bool unprojectFromMap(double x, double y, double& lonDeg, double& latDeg);

}  // namespace tablica
