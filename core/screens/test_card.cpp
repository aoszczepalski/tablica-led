#include "test_card.h"

#include "../fonts/fonts_gen.h"
#include "../symbols.h"
#include "../text.h"

namespace tablica {

void drawTestCard(Canvas& frame) {
  struct Swatch {
    const char* label;
    Rgb c;
  };
  // Kolory bazowe z docs/01_ekrany.md.
  const Swatch base[] = {{"BL", color::kBlue},   {"WH", color::kWhite},  {"AM", color::kAmber},
                         {"GR", color::kGreen},  {"RD", color::kRed},    {"YE", color::kYellow},
                         {"OR", color::kOrange}, {"GY", color::kGray},   {"AU", color::kGold}};
  int x = 1;
  for (const Swatch& s : base) {
    frame.rect(x, 0, 12, 5, s.c);
    drawText(frame, x + 2, 6, s.label, kF3, s.c);
    x += 14;
  }

  // Najciemniejsze kolory z makiet: czy widać je przy jasności nocnej.
  const Rgb dim[] = {rgb(0x050505), rgb(0x1c2026), rgb(0x1e1e28), rgb(0x1a2440),
                     color::kSep,   rgb(0x3a3a3a), rgb(0x4a4a4a), rgb(0x5a3a00)};
  drawText(frame, 0, 13, "CIEMNE", kF3, color::kGray);
  for (int i = 0; i < 8; ++i) frame.rect(28 + i * 12, 13, 10, 5, dim[i]);

  // Gradienty od zera do pełna.
  for (int i = 0; i < kWidth; ++i) {
    const auto v = static_cast<uint32_t>(i * 255 / (kWidth - 1));
    frame.rect(i, 20, 1, 3, rgb((v << 16) | (v << 8) | v));
    frame.rect(i, 24, 1, 3, rgb(v << 16));
    frame.rect(i, 28, 1, 3, rgb(v << 8));
    frame.rect(i, 32, 1, 3, rgb(v));
  }

  const char* flags[] = {"PL", "US", "GB", "JP", "DE", "FR", "SE", "CH", "KR", "IT", "TR", "IS"};
  for (int i = 0; i < 12; ++i) drawFlag(frame, 1 + i * 10, 38, flags[i]);

  drawText(frame, 0, 47, "15:42", kF5, color::kBlue);
  drawText(frame, 36, 47, "4.00", kF5, color::kAmber);
  drawText(frame, 66, 47, "5.21", kF5, color::kWhite);
  drawTextRight(frame, 127, 47, "-0.18", kF5, color::kRed);
  drawText(frame, 0, 57, "SZARY 7A", kF3, color::kGray);
  drawText(frame, 40, 57, "SZARY 4A", kF3, rgb(0x4a4a4a));
  drawText(frame, 80, 57, "SZARY 3A", kF3, rgb(0x3a3a3a));
}

}  // namespace tablica
