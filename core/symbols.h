#pragma once
// Flagi 7x5 i ikony 7x7. Dane generowane z core.js do core/assets/.
#include <cstdint>
#include <string_view>

#include "framebuffer.h"

namespace tablica {

struct PaletteEntry {
  char key;
  Rgb color;
};

struct Sprite {
  const char* name;
  uint8_t width;
  uint8_t height;
  const char* pixels;  // width * height znaków, '.' = przezroczyste
};

// Rysuje flagę kraju (kod dwuliterowy). Nieznany kod daje flagę strefy euro, jak w makiecie.
void drawFlag(Canvas& canvas, int x, int y, std::string_view code);

// Rysuje ikonę po nazwie ("sun", "cloud", ...). Zwraca false, gdy takiej nie ma.
bool drawIcon(Canvas& canvas, int x, int y, std::string_view name);

}  // namespace tablica
