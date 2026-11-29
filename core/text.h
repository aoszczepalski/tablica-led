#pragma once
// Czcionki bitmapowe i napisy. Zachowanie 1:1 z textW/text/textR/textC z core.js.
// Napisy w UTF-8. Znak spoza czcionki (także mała litera) rysuje się jako spacja.
#include <cstdint>
#include <string_view>

#include "framebuffer.h"

namespace tablica {

constexpr int kMaxGlyphRows = 7;
constexpr int kFirstGlyph = 0x20;  // spacja
constexpr int kLastGlyph = 0x5A;   // 'Z'
constexpr int kGlyphCount = kLastGlyph - kFirstGlyph + 1;

struct Glyph {
  uint8_t width;  // 0 = czcionka nie ma tego znaku
  // Wiersze od góry; najstarszy z `width` bitów to lewa kolumna.
  uint8_t rows[kMaxGlyphRows];
};

struct Font {
  uint8_t height;
  Glyph degree;  // znak stopnia, poza zakresem ASCII
  Glyph glyphs[kGlyphCount];
};

// Szerokość napisu w diodach (odstęp między znakami: 1 * scale).
int textWidth(std::string_view text, const Font& font, int scale = 1);

// Rysuje od lewego górnego rogu (x, y). Zwraca szerokość napisu (dla pustego -scale, jak w makiecie).
int drawText(Canvas& canvas, int x, int y, std::string_view text, const Font& font, Rgb c, int scale = 1);

// Jak drawText, ale xRight to ostatnia kolumna napisu.
int drawTextRight(Canvas& canvas, int xRight, int y, std::string_view text, const Font& font, Rgb c,
                  int scale = 1);

// Jak drawText, ale wyśrodkowane na xCenter.
int drawTextCentered(Canvas& canvas, double xCenter, int y, std::string_view text, const Font& font, Rgb c,
                     int scale = 1);

}  // namespace tablica
