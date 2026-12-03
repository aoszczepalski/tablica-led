// WYGENEROWANE przez tools/zasoby/mapy.py z katalogu assets/.
// Nie edytować ręcznie.
#pragma once
#include <cstdint>

#include "../colors.h"

namespace tablica {
namespace gen {

constexpr int kMapPixels = 128 * 64;
constexpr int kMapVariants = 3;
// Wspólna paleta wszystkich map.
extern const Rgb kMapPalette[];
extern const int kMapPaletteSize;
// Warianty rzutu, mapy dzienne od stycznia do grudnia i mapa nocna: numery kolorów wiersz po wierszu od góry.
extern const uint8_t kDayMaps[kMapVariants][12][kMapPixels];
extern const uint8_t kNightMap[kMapVariants][kMapPixels];
// Lewe górne rogi dwóch bloków zegara (godzina i data: x, y; dwa miasta: x, y) dla każdego wariantu.
extern const int kMapFrame[kMapVariants][4];

}  // namespace gen
}  // namespace tablica
