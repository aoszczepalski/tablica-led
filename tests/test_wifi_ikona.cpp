// Ikona braku WiFi: czas pojawienia się, pulsowanie i podgląd na każdym ekranie.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "colors.h"
#include "data_model.h"
#include "render.h"
#include "testing.h"
#include "wifi_icon.h"

using namespace tablica;

namespace {

BoardData mockData() {
  std::ifstream in("mock/dane.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  BoardData data;
  CHECK(parseBoardData(text, data) == ParseStatus::kOk);
  return data;
}

void savePpm(const std::string& path, const FrameBuffer& frame) {
  std::ofstream out(path, std::ios::binary);
  out << "P6\n" << kWidth << ' ' << kHeight << "\n255\n";
  out.write(reinterpret_cast<const char*>(frame.data()), kWidth * kHeight * 3);
}

int nonBlack(const FrameBuffer& f, int x0, int y0, int w, int h) {
  int n = 0;
  for (int y = y0; y < y0 + h; ++y) {
    for (int x = x0; x < x0 + w; ++x) n += f.get(x, y) != color::kBlack;
  }
  return n;
}

}  // namespace

TEST(wifi_ikona_dopiero_po_60_s_i_znika_po_polaczeniu) {
  NoWifiTimer t;
  CHECK(!t.update(false, 0));
  CHECK(!t.update(true, 1000));
  CHECK(!t.update(true, 1000 + kNoWifiIconDelayMs - 1));
  CHECK(t.update(true, 1000 + kNoWifiIconDelayMs));
  CHECK(!t.update(false, 100000));                              // połączono: znika od razu
  CHECK(!t.update(true, 100500));                               // nowy odliczany od zera
  CHECK(!t.update(true, 100500 + kNoWifiIconDelayMs - 1));
  CHECK(t.update(true, 100500 + kNoWifiIconDelayMs));
}

TEST(wifi_ikona_pomaranczowa_pulsuje_i_ma_czarne_tlo) {
  static FrameBuffer f;
  int minG = 255, maxG = 0;
  for (int ms = 0; ms < kWifiIconPulseMs; ms += 100) {
    f.clear(rgb(0x808080));
    drawNoWifiIcon(f, Screen::kDay, ms);
    const WifiIconSpot s = wifiIconSpot(Screen::kDay);
    CHECK(f.get(s.x - 1, s.y - 1) == color::kBlack && f.get(s.x + 5, s.y + 5) == color::kBlack);
    bool any = false;
    for (int y = 0; y < 5; ++y) {
      for (int x = 0; x < 5; ++x) {
        const Rgb c = f.get(s.x + x, s.y + y);
        if (c == color::kBlack) continue;
        any = true;
        CHECK(c.r > c.g && c.g > c.b && c.b < 40);  // pomarańcz, nie czerwień ani zieleń
        if (c.g < minG) minG = c.g;
        if (c.g > maxG) maxG = c.g;
      }
    }
    CHECK(any);
  }
  CHECK(maxG - minG > 40 && minG > 30);  // pulsuje, ale nie gaśnie
  f.clear(rgb(0x808080));
  drawNoWifiIcon(f, Screen::kTest, 0);
  CHECK(f.get(0, 0) == rgb(0x808080));  // wzornik diod bez ikony
}

TEST(wifi_ikona_podglad_na_kazdym_ekranie_i_wolny_rog) {
  const BoardData data = mockData();
  static FrameBuffer f;
  struct Case {
    const char* name;
    Screen screen;
    int64_t now;
    bool needsEmptyCorner;
  };
  const Case cases[] = {
      {"dzien", Screen::kDay, fromWarsaw(2026, 12, 1, 15, 42), true},
      {"dzien_przed_otwarciem", Screen::kDay, fromWarsaw(2026, 12, 1, 8, 45), true},
      {"mapa", Screen::kMap, fromWarsaw(2027, 1, 15, 12, 0), false},
      {"niebo", Screen::kSky, fromWarsaw(2026, 11, 29, 23, 14), true},
      {"uklad", Screen::kSolar, fromWarsaw(2026, 11, 29, 22, 0), false},
      {"f5", Screen::kXmas, fromWarsaw(2026, 12, 10, 12, 0), false},
      {"mandelbrot", Screen::kMandelbrot, fromWarsaw(2026, 12, 3, 12, 0), false},
      {"f8", Screen::kWarsaw, fromWarsaw(2026, 12, 3, 12, 0), false},
  };
  for (const Case& c : cases) {
    renderScreen(f, c.screen, c.now, 1000, data, Settings{});
    const WifiIconSpot s = wifiIconSpot(c.screen);
    // Ikona nie zakrywa niczego na ekranach z wolnym rogiem: tło 7x7 jest przed rysowaniem czarne.
    const int occupied = nonBlack(f, s.x - 1, s.y - 1, 7, 7);
    if (c.needsEmptyCorner && !CHECK(occupied == 0)) std::printf("      %s: zajete diody pod ikona: %d\n", c.name, occupied);
    drawNoWifiIcon(f, c.screen, 750);  // szczyt pulsu
    CHECK(s.x >= 1 && s.y >= 1 && s.x + 6 <= kWidth && s.y + 6 <= kHeight);
    savePpm(testing::outputDir() + "/wifi_" + c.name + ".ppm", f);
  }
}
