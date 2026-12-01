// WYGENEROWANE przez tools/zasoby/f8.js z design/finalna/F8_Warszawa.dc.html
// i tools/f8/lotniska_pl.csv. Nie edytować ręcznie. Mapa: (c) OpenStreetMap (ODbL), Natural Earth.
#pragma once
#include <cstdint>

#include "../colors.h"

namespace tablica {
namespace gen {

// Dioda mapy: 3 młodsze bity gęstość, reszta rodzaj terenu.
extern const uint8_t kF8Map[8192];

struct F8Point {
  int16_t x, y;
};
struct F8Line {
  uint16_t first, count;
};
extern const F8Point kF8RoadPoints[];
extern const F8Line kF8RoadLines[];
extern const int kF8RoadCount;
extern const F8Point kF8RailPoints[];
extern const F8Line kF8RailLines[];
extern const int kF8RailCount;

struct F8Palette {
  Rgb forest, forest2, field[2], house[2], roof, block[2], centre[2], glass, oldTown, river, wave, street, bridge,
      airfield, runway, rail, sand;
  double lights, night;
};
// świt, dzień, zmierzch, noc
extern const F8Palette kF8Palettes[4];

enum F8Landmark { kF8Palace, kF8Varso, kF8Zlota, kF8Spire, kF8Stadium, kF8Castle, kF8Wilanow, kF8LandmarkCount };
struct F8Place {
  double x, y;
};
extern const F8Place kF8Landmarks[kF8LandmarkCount];

struct F8Runway {
  const char* name;
  double x, y;  // próg, w diodach
};
extern const F8Runway kF8Runways[4];  // 11, 29, 15, 33

struct F8City {
  const char* icao;
  const char* name;
};
extern const F8City kF8Cities[];  // rosnąco według kodu
extern const int kF8CityCount;

}  // namespace gen
}  // namespace tablica
