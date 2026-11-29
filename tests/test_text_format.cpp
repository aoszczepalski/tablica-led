#include <cmath>

#include "fonts/fonts_gen.h"
#include "format.h"
#include "symbols.h"
#include "testing.h"
#include "text.h"

using namespace tablica;

TEST(szerokosci_napisow) {
  CHECK(textWidth("", kF5) == 0);
  CHECK(textWidth("0", kF5) == 5);
  CHECK(textWidth("15:42", kF5) == 5 + 1 + 5 + 1 + 1 + 1 + 5 + 1 + 5);
  CHECK(textWidth("-3°", kF5) == 3 + 1 + 5 + 1 + 3);
  CHECK(textWidth("M", kF3) == 5);
  CHECK(textWidth("AB", kF3, 2) == 14);
}

TEST(nawiasy_w_f5) {
  // Odstępstwo od makiety: tools/podglad/odstepstwa.js.
  CHECK(kF5.glyphs['(' - kFirstGlyph].width == 3);
  CHECK(kF5.glyphs[')' - kFirstGlyph].width == 3);
}

TEST(nieznany_znak_to_spacja) {
  CHECK(textWidth("a", kF5) == textWidth(" ", kF5));
  CHECK(textWidth("\xC5\x81", kF5) == textWidth(" ", kF5));  // Ł
  // Urwana sekwencja UTF-8 nie czyta poza koniec napisu.
  CHECK(textWidth("\xC5", kF5) == textWidth(" ", kF5));
  CHECK(textWidth("\xF0\x9F", kF5) == textWidth(" ", kF5));
}

TEST(ikona_o_zlej_nazwie) {
  static FrameBuffer fb;
  CHECK(drawIcon(fb, 0, 0, "sun"));
  CHECK(!drawIcon(fb, 0, 0, "nie-ma"));
}

TEST(formatowanie_przyklady) {
  CHECK(fmt2(4.0) == "4.00");
  CHECK(fmt2(-0.18) == "-0.18");
  CHECK(fmt2(-0.001) == "0.00");
  CHECK(fmt2(38.0) == "38.00");
  CHECK(fmtSigned(0.31) == "+0.31");
  CHECK(fmtSigned(-4.2, 1) == "-4.2");
  CHECK(fmtSigned(0.0) == "0.00");
  CHECK(toFixed(0.125, 2) == "0.13");  // printf dałby 0.12
  CHECK(toFixed(2.5, 0) == "3");
  CHECK(fmtHm(0) == "00:00");
  CHECK(fmtHm(-1) == "23:59");
  CHECK(fmtHm(1440 + 942) == "15:42");
}

TEST(formatowanie_zlych_liczb) {
  CHECK(fmt2(NAN) == "?");
  CHECK(fmtSigned(INFINITY) == "?" || fmtSigned(INFINITY) == "+?");
  CHECK(toFixed(1e300, 2) == "?");
  CHECK(fmtHm(NAN) == "--:--");
}
