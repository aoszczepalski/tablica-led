#include "symbols.h"

#include "assets/symbols_gen.h"

namespace tablica {
namespace {

const Sprite* find(const Sprite* sprites, int count, std::string_view name) {
  for (int i = 0; i < count; ++i) {
    if (name == sprites[i].name) return &sprites[i];
  }
  return nullptr;
}

void drawSprite(Canvas& canvas, int x, int y, const Sprite& sprite, const PaletteEntry* palette, int colors) {
  for (int row = 0; row < sprite.height; ++row) {
    for (int col = 0; col < sprite.width; ++col) {
      const char key = sprite.pixels[row * sprite.width + col];
      for (int i = 0; i < colors; ++i) {
        if (palette[i].key == key) {
          canvas.set(x + col, y + row, palette[i].color);
          break;
        }
      }
    }
  }
}

}  // namespace

void drawFlag(Canvas& canvas, int x, int y, std::string_view code) {
  const Sprite* flag = find(gen::kFlags, gen::kFlagCount, code);
  if (flag == nullptr) flag = find(gen::kFlags, gen::kFlagCount, "EZ");
  if (flag != nullptr) drawSprite(canvas, x, y, *flag, gen::kFlagPalette, gen::kFlagPaletteSize);
}

bool drawIcon(Canvas& canvas, int x, int y, std::string_view name) {
  const Sprite* icon = find(gen::kIcons, gen::kIconCount, name);
  if (icon == nullptr) return false;
  drawSprite(canvas, x, y, *icon, gen::kIconPalette, gen::kIconPaletteSize);
  return true;
}

}  // namespace tablica
