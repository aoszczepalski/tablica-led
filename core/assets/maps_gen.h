// WYGENEROWANE przez tools/zasoby/mapy.py z katalogu assets/.
// Nie edytować ręcznie.
#pragma once
#include <cstdint>

#include "../colors.h"

namespace tablica {
namespace gen {

constexpr int kMapPixels = 128 * 64;
constexpr int kMapColumnNodes = 361;
// Wspólna paleta wszystkich map.
extern const Rgb kMapPalette[];
extern const int kMapPaletteSize;
// Mapy dzienne od stycznia do grudnia i mapa nocna: numery kolorów wiersz po wierszu od góry.
extern const uint8_t kDayMaps[12][kMapPixels];
extern const uint8_t kNightMap[kMapPixels];
// Rzut: dla każdego wiersza położenie x (w diodach razy 256) długości -180 + i stopni, i = 0..360.
extern const uint16_t kMapColumns[64][kMapColumnNodes];

}  // namespace gen
}  // namespace tablica
