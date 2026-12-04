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
#include "market_clock.h"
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

TEST(wifi_ikona_mruga_pomaranczowym_i_czerwonym_i_ma_czarne_tlo) {
  static FrameBuffer f;
  bool sawOrange = false, sawRed = false;
  for (int ms = 0; ms < kWifiIconPulseMs; ms += 100) {
    f.clear(rgb(0x808080));
    drawNoWifiIcon(f, Screen::kDay, ms);
    const WifiIconSpot s = wifiIconSpot(Screen::kDay, nullptr);
    CHECK(f.get(s.x - 1, s.y - 1) == color::kBlack && f.get(s.x + kWifiIconW, s.y + kWifiIconH) == color::kBlack);
    int lit = 0;
    for (int y = 0; y < kWifiIconH; ++y) {
      for (int x = 0; x < kWifiIconW; ++x) {
        const Rgb c = f.get(s.x + x, s.y + y);
        if (c == color::kBlack) continue;
        ++lit;
        CHECK(c == rgb(0xff8a1a) || c == rgb(0xff2020));
        sawOrange = sawOrange || c == rgb(0xff8a1a);
        sawRed = sawRed || c == rgb(0xff2020);
      }
    }
    CHECK(lit == 11);  // dwa łuki i kropka, bez przekreślenia
  }
  CHECK(sawOrange && sawRed);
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
      {"dzien", Screen::kDay, fromWarsaw(2026, 12, 1, 15, 42), false},
      {"dzien_przed_otwarciem", Screen::kDay, fromWarsaw(2026, 12, 1, 8, 45), false},
      {"mapa", Screen::kMap, fromWarsaw(2027, 1, 15, 12, 0), false},
      {"niebo", Screen::kSky, fromWarsaw(2026, 11, 29, 23, 14), true},
      {"uklad", Screen::kSolar, fromWarsaw(2026, 11, 29, 22, 0), false},
      {"f5", Screen::kXmas, fromWarsaw(2026, 12, 10, 12, 0), false},
      {"mandelbrot", Screen::kMandelbrot, fromWarsaw(2026, 12, 3, 12, 0), false},
      {"f8", Screen::kWarsaw, fromWarsaw(2026, 12, 3, 12, 0), false},
  };
  for (const Case& c : cases) {
    renderScreen(f, c.screen, c.now, 1000, data, Settings{});
    const WifiIconSpot s = wifiIconSpot(c.screen, &data);
    // Ikona nie zakrywa niczego na ekranach z wolnym rogiem: tło 9x7 jest przed rysowaniem czarne.
    const int occupied = nonBlack(f, s.x - 1, s.y - 1, kWifiIconW + 2, kWifiIconH + 2);
    if (c.needsEmptyCorner && !CHECK(occupied == 0)) std::printf("      %s: zajete diody pod ikona: %d\n", c.name, occupied);
    drawNoWifiIcon(f, c.screen, 0, &data);  // faza pomarańczowa
    CHECK(s.x >= 1 && s.y >= 1 && s.x + kWifiIconW + 1 <= kWidth && s.y + kWifiIconH + 1 <= kHeight);
    savePpm(testing::outputDir() + "/wifi_" + c.name + ".ppm", f);
  }
}

TEST(dzien_pasek_znaczniki_gpw_i_ikona_wifi_podglad) {
  const BoardData data = mockData();
  static FrameBuffer f;
  const int hours[5][2] = {{8, 40}, {9, 30}, {12, 0}, {17, 10}, {18, 0}};
  for (const auto& h : hours) {
    renderScreen(f, Screen::kDay, fromWarsaw(2026, 12, 1, h[0], h[1]) + 3000, 0, data, Settings{});
    char name[64];
    std::snprintf(name, sizeof name, "/dzien_pasek_%02d%02d_plain.ppm", h[0], h[1]);
    savePpm(testing::outputDir() + name, f);
    drawNoWifiIcon(f, Screen::kDay, 0, &data);
    std::snprintf(name, sizeof name, "/dzien_pasek_%02d%02d.ppm", h[0], h[1]);
    savePpm(testing::outputDir() + name, f);
  }
}

TEST(gpw_transakcje_pakietowe_B_i_FX_godziny_i_dni_sesyjne) {
  const BoardData data = mockData();
  const auto b = [&](int d, int h, int m, bool fx) { return gpwBlockTradesOpen(data, fromWarsaw(2026, 12, d, h, m), fx); };
  CHECK(!b(1, 8, 29, false) && b(1, 8, 30, false) && b(1, 17, 19, false) && !b(1, 17, 20, false));
  CHECK(!b(1, 8, 44, true) && b(1, 8, 45, true) && b(1, 10, 29, true) && !b(1, 10, 30, true));
  CHECK(!b(5, 12, 0, false) && !b(5, 9, 0, true));  // sobota
  CHECK(!b(6, 12, 0, false));                       // niedziela
  BoardData empty;
  CHECK(!gpwBlockTradesOpen(empty, fromWarsaw(2026, 12, 1, 12, 0), false));
}
