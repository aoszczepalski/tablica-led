// WYGENEROWANE przez tools/zasoby/mapy.py z katalogu assets/.
// Nie edytować ręcznie.
#pragma once
#include <cstdint>

#include "../colors.h"

namespace tablica {
namespace gen {

constexpr int kMapPixels = 128 * 64;
// Wspólna paleta wszystkich map.
extern const Rgb kMapPalette[];
extern const int kMapPaletteSize;
// Mapy dzienne od stycznia do grudnia: numery kolorów wiersz po wierszu od góry.
extern const uint8_t kDayMaps[12][kMapPixels];
// Klasa każdego koloru palety (MapClass), dla nocy liczonej z mapy dziennej.
enum MapClass : uint8_t { kClassOcean = 0, kClassLand, kClassSnow, kClassIce, kClassVoid };
extern const uint8_t kMapClass[];
// Światła miast (NASA Black Marble 2016): poziom 0-3 na diodę, 2 bity, 4 diody w bajcie
// (najmłodsze bity pierwsze), wiersz po wierszu.
extern const uint8_t kNightLights[kMapPixels / 4];

}  // namespace gen
}  // namespace tablica
