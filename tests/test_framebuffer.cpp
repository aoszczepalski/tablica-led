#include "framebuffer.h"
#include "testing.h"

using namespace tablica;

namespace {
int litPixels(const Canvas& c) {
  int n = 0;
  for (int i = 0; i < c.width() * c.height(); ++i) {
    if (c.data()[i] != color::kBlack) ++n;
  }
  return n;
}
}  // namespace

TEST(nowy_bufor_jest_czarny) {
  static FrameBuffer fb;
  CHECK(fb.width() == 128);
  CHECK(fb.height() == 64);
  CHECK(litPixels(fb) == 0);
}

TEST(kolor_z_zapisu_szesnastkowego) {
  CHECK((color::kBlue == Rgb{0x5a, 0xb4, 0xff}));
  CHECK((color::kGold == Rgb{0xff, 0xd2, 0x3f}));
}

TEST(set_poza_brzegami_nic_nie_psuje) {
  // Strażnicy po obu stronach bufora wykrywają zapis poza zakresem.
  Rgb memory[6 * 4 + 2];
  for (auto& p : memory) p = color::kRed;
  Canvas c(memory + 1, 6, 4);
  c.clear();
  const int xs[] = {-1000, -1, 6, 7, 1000};
  const int ys[] = {-1000, -1, 4, 5, 1000};
  for (int x : xs) {
    for (int y : ys) c.set(x, y, color::kWhite);
  }
  for (int x : xs) c.set(x, 2, color::kWhite);
  for (int y : ys) c.set(2, y, color::kWhite);
  CHECK(litPixels(c) == 0);
  c.rect(-100, -100, 500, 500, color::kGreen);
  CHECK(litPixels(c) == 6 * 4);
  CHECK(memory[0] == color::kRed);
  CHECK(memory[6 * 4 + 1] == color::kRed);
}

TEST(get_zwraca_czern_poza_brzegami) {
  static FrameBuffer fb;
  fb.set(127, 63, color::kWhite);
  CHECK(fb.get(127, 63) == color::kWhite);
  CHECK(fb.get(128, 63) == color::kBlack);
  CHECK(fb.get(0, -1) == color::kBlack);
}

TEST(rect_przycina_i_ignoruje_puste) {
  static FrameBuffer fb;
  fb.clear();
  fb.rect(-2, -2, 4, 4, color::kWhite);
  CHECK(litPixels(fb) == 4);
  fb.rect(10, 10, 0, 3, color::kWhite);
  fb.rect(10, 10, -3, 3, color::kWhite);
  CHECK(litPixels(fb) == 4);
}

TEST(strzalka_prog_plasko) {
  static FrameBuffer fb;
  fb.clear();
  drawArrow(fb, 0, 0, 0.004, color::kGreen, color::kRed, color::kGray);
  CHECK(litPixels(fb) == 3);
  CHECK(fb.get(1, 1) == color::kGray);
  fb.clear();
  drawArrow(fb, 0, 0, 0.0041, color::kGreen, color::kRed, color::kGray);
  CHECK(litPixels(fb) == 9);
  CHECK(fb.get(2, 0) == color::kGreen);
  CHECK(fb.get(0, 2) == color::kGreen);
  fb.clear();
  drawArrow(fb, 0, 0, -0.0041, color::kGreen, color::kRed, color::kGray);
  CHECK(fb.get(0, 0) == color::kRed);
  CHECK(fb.get(2, 2) == color::kRed);
}
