#include "text.h"

#include <cmath>
#include <cstddef>

namespace tablica {
namespace {

constexpr uint32_t kDegreeSign = 0x00B0;
constexpr uint32_t kReplacement = 0xFFFD;

// Czyta jeden znak UTF-8 od pozycji i, przesuwa i za niego.
uint32_t nextCodepoint(std::string_view s, std::size_t& i) {
  const auto first = static_cast<uint8_t>(s[i++]);
  if (first < 0x80) return first;
  int extra = 0;
  if ((first & 0xE0) == 0xC0) extra = 1;
  else if ((first & 0xF0) == 0xE0) extra = 2;
  else if ((first & 0xF8) == 0xF0) extra = 3;
  else return kReplacement;
  uint32_t cp = static_cast<uint32_t>(first) & (0x3Fu >> extra);
  for (int k = 0; k < extra; ++k) {
    if (i >= s.size() || (static_cast<uint8_t>(s[i]) & 0xC0) != 0x80) return kReplacement;
    cp = (cp << 6) | (static_cast<uint8_t>(s[i++]) & 0x3Fu);
  }
  return cp;
}

const Glyph& glyphFor(const Font& font, uint32_t cp) {
  if (cp == kDegreeSign) return font.degree;
  if (cp >= kFirstGlyph && cp <= kLastGlyph) {
    const Glyph& g = font.glyphs[cp - kFirstGlyph];
    if (g.width != 0) return g;
  }
  return font.glyphs[0];  // spacja
}

}  // namespace

int textWidth(std::string_view text, const Font& font, int scale) {
  int width = 0;
  for (std::size_t i = 0; i < text.size();) width += (glyphFor(font, nextCodepoint(text, i)).width + 1) * scale;
  return width > scale ? width - scale : 0;
}

int drawText(Canvas& canvas, int x, int y, std::string_view text, const Font& font, Rgb c, int scale) {
  int cx = x;
  for (std::size_t i = 0; i < text.size();) {
    const Glyph& g = glyphFor(font, nextCodepoint(text, i));
    for (int row = 0; row < font.height; ++row) {
      for (int col = 0; col < g.width; ++col) {
        if ((g.rows[row] >> (g.width - 1 - col)) & 1) {
          canvas.rect(cx + col * scale, y + row * scale, scale, scale, c);
        }
      }
    }
    cx += (g.width + 1) * scale;
  }
  return cx - x - scale;
}

int drawTextRight(Canvas& canvas, int xRight, int y, std::string_view text, const Font& font, Rgb c, int scale) {
  return drawText(canvas, xRight - textWidth(text, font, scale) + 1, y, text, font, c, scale);
}

int drawTextCentered(Canvas& canvas, double xCenter, int y, std::string_view text, const Font& font, Rgb c,
                     int scale) {
  // floor(v + 0.5) to Math.round z JavaScriptu.
  const double left = std::floor(xCenter - textWidth(text, font, scale) / 2.0 + 0.5);
  return drawText(canvas, static_cast<int>(left), y, text, font, c, scale);
}

}  // namespace tablica
