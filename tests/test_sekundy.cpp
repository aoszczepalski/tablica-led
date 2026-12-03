// Sekundy na ekranach mapy, nieba i Układu Słonecznego (docs/01_ekrany.md).
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "colors.h"
#include "data_model.h"
#include "render.h"
#include "assets/maps_gen.h"
#include "map_projection.h"
#include "testing.h"

using namespace tablica;

namespace {

BoardData mockData() {
  std::ifstream in("mock/dane.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  BoardData data;
  CHECK(parseBoardData(text, data) == ParseStatus::kOk);
  return data;
}

void draw(FrameBuffer& frame, Screen screen, int64_t nowMs, const BoardData& data) {
  renderScreen(frame, screen, nowMs, 0, data, Settings{});
}

// Czy kolor występuje w prostokącie.
bool has(const FrameBuffer& frame, int x0, int y0, int x1, int y1, Rgb c) {
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      if (frame.get(x, y) == c) return true;
    }
  }
  return false;
}

}  // namespace

TEST(niebo_sekundy_zmieniaja_tylko_swoje_miejsce) {
  BoardData data = mockData();
  static FrameBuffer a, b;
  const int64_t start = fromWarsaw(2026, 11, 29, 23, 14);
  draw(a, Screen::kSky, start + 7000, data);
  int changed = 0;
  for (int s = 8; s < 60; s += 17) {
    draw(b, Screen::kSky, start + s * 1000, data);
    for (int y = 0; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        if (a.get(x, y) == b.get(x, y)) continue;
        ++changed;
        // Zegar HH:MM kończy się w kolumnie 61, sekundy zajmują 64-72 w wierszach 2-6.
        if (!CHECK(x >= 64 && x <= 72 && y >= 2 && y <= 6)) return;
      }
    }
  }
  CHECK(changed > 0);
}

TEST(niebo_sekundy_nie_dotykaja_ikony_temperatury) {
  BoardData data = mockData();
  for (NightPoint& p : data.weather.night) p.temp = -28;  // najszersza temperatura
  static FrameBuffer frame;
  draw(frame, Screen::kSky, fromWarsaw(2026, 12, 1, 23, 14) + 38000, data);
  CHECK(has(frame, 108, 0, 127, 6, color::kWhite));  // temperatura z prognozy jest narysowana
  for (int y = 0; y < 8; ++y) {
    for (int x = 73; x < 80; ++x) {
      if (!CHECK(frame.get(x, y) == color::kBlack)) return;
    }
  }
  CHECK(has(frame, 64, 2, 72, 6, color::kSeconds));
}

TEST(pamiec_ekranow_daje_te_same_diody) {
  const BoardData data = mockData();
  static FrameBuffer plain, cached;
  static RenderCache cache;
  cache.invalidate();
  const Settings settings;
  // Przez minuty, północ i zmianę wieczoru, dla mapy, nieba i Układu na przemian.
  const int64_t start = fromWarsaw(2026, 12, 1, 22, 58) + 31000;
  for (int step = 0; step < 90; ++step) {
    const int64_t now = start + step * 7300 + (step > 60 ? 14 * 60 * kMinuteMs : 0);
    for (const Screen screen : {Screen::kMap, Screen::kSky, Screen::kSolar}) {
      renderScreen(plain, screen, now, step * 250, data, settings);
      renderScreen(cached, screen, now, step * 250, data, settings, &cache);
      for (int i = 0; i < kWidth * kHeight; ++i) {
        if (!CHECK(plain.data()[i] == cached.data()[i])) return;
      }
    }
  }
}

TEST(niebo_ikona_burzy_z_kodu_pogody) {
  BoardData data = mockData();
  static FrameBuffer calm, storm;
  const int64_t now = fromWarsaw(2026, 12, 1, 23, 14);  // noc z prognozą w danych przykładowych
  draw(calm, Screen::kSky, now, data);
  for (NightPoint& p : data.weather.night) p.code = 95;
  draw(storm, Screen::kSky, now, data);
  // Zmienia się tylko ikona przed termometrem; błyskawica jest żółta.
  int changed = 0;
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      if (calm.get(x, y) == storm.get(x, y)) continue;
      ++changed;
      if (!CHECK(y < 7 && x >= 80 && x < 120)) return;
    }
  }
  CHECK(changed > 5);
}

TEST(mapa_ma_sekundy_w_poszerzonej_ramce) {
  const BoardData data = mockData();
  static FrameBuffer a, b;
  const int64_t now = fromWarsaw(2026, 11, 29, 12, 0);
  draw(a, Screen::kMap, now + 11000, data);
  draw(b, Screen::kMap, now + 12000, data);
  // Sekundnik F3 stoi w wierszach 59-63 zaraz za godziną (2 diody odstępu), zmienia się co sekundę.
  CHECK(has(a, 20, 59, 45, 63, color::kSeconds));
  bool differ = false;
  for (int y = 59; y <= 63; ++y) {
    for (int x = 20; x <= 45; ++x) differ = differ || a.get(x, y) != b.get(x, y);
  }
  CHECK(differ);
  // Schodek: wyżej tło daty (wiersze 50-55), niżej zegara (56-63); nad sekundnikiem mapa.
  const Rgb panel = rgb(0x050505);
  CHECK(a.get(0, 50) == panel && a.get(0, 63) == panel && a.get(1, 56) == panel);
  CHECK(a.get(0, 49) != panel);
  // Miasta: blok w wierszach 57-63 przy prawej krawędzi.
  CHECK(a.get(127, 57) == panel && a.get(127, 63) == panel && a.get(127, 56) != panel);
}

TEST(mapa_zegar_nie_zaslania_ziemi_ognistej) {
  // Ziemia Ognista i Wyspa Stanów: prostokąt długości -74..-64, szerokości -56..-52,5 przez rzut mapy.
  const double lons[2] = {-74, -64}, lats[2] = {-52.5, -56};
  for (const double lon : lons) {
    for (const double lat : lats) {
      const MapPoint p = projectToMap(lon, lat);
      const int x = static_cast<int>(p.x), y = static_cast<int>(p.y);
      const bool inDate = y >= 50 && y < 56 && x < 40;
      const bool inClock = y >= 56 && x < 50;
      std::printf("      Ziemia Ognista %.0f,%.1f -> %d,%d\n", lon, lat, x, y);
      CHECK(!inDate && !inClock);
    }
  }
}

TEST(uklad_zegar_ustepuje_liscie_planet) {
  const BoardData data = mockData();
  static FrameBuffer frame;
  int withSeconds = 0, without = 0;
  // Dwa lata co 3 dni: różne zestawy widocznych planet.
  for (int day = 0; day < 730; day += 3) {
    const int64_t now = fromWarsaw(2026, 11, 29, 23, 0) + day * kDayMs + 45000;
    draw(frame, Screen::kSolar, now, data);
    const bool seconds = has(frame, 100, 59, 127, 63, color::kSeconds);
    (seconds ? withSeconds : without) += 1;
    // Przed zegarem zawsze co najmniej dwie puste kolumny.
    const int start = seconds ? 101 : 111;
    for (int y = 59; y < kHeight; ++y) {
      if (!CHECK(frame.get(start - 1, y) == color::kBlack && frame.get(start - 2, y) == color::kBlack)) return;
    }
    CHECK(has(frame, start, 59, 127, 63, color::kBlue));
  }
  CHECK(withSeconds > 0);
  std::printf("      zegar z sekundami: %d dni, bez sekund: %d\n", withSeconds, without);
}
