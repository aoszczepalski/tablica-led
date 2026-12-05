// Sekundy na ekranach mapy, nieba i Układu Słonecznego (docs/01_ekrany.md).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "colors.h"
#include "data_model.h"
#include "render.h"
#include "assets/maps_gen.h"
#include "map_projection.h"
#include "screens/day_screen.h"
#include "screens/map_screen.h"
#include "fonts/fonts_gen.h"
#include "text.h"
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

void savePpm(const std::string& path, const FrameBuffer& frame) {
  std::ofstream out(path, std::ios::binary);
  out << "P6\n" << kWidth << ' ' << kHeight << "\n255\n";
  out.write(reinterpret_cast<const char*>(frame.data()), kWidth * kHeight * 3);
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
      // Niebo z pamięcią składa nową minutę etapami w kolejnych klatkach (na ESP32 jedna klatka nie może liczyć sekundę):
      // po zakończeniu składania obraz jest taki sam jak bez pamięci i musi to nastąpić w rozsądnej liczbie klatek.
      int frames = 1;
      renderScreen(cached, screen, now, step * 250, data, settings, &cache);
      while (screen == Screen::kSky && cache.skyMinute != now - ((now % kMinuteMs) + kMinuteMs) % kMinuteMs && frames < 200) {
        renderScreen(cached, screen, now, step * 250, data, settings, &cache);
        ++frames;
      }
      CHECK(frames < 200);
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
  // Ziemia Ognista i Wyspa Stanów: prostokąt długości -74..-64, szerokości -56..-52,5 przez rzut mapy; w każdym
  // miesiącu żadna dioda tego prostokąta nie może mieć koloru tła bloków zegara.
  BoardData data = mockData();
  data.iss = Sgp4{};  // etykieta ISS ma to samo tło co bloki zegara
  static FrameBuffer frame;
  const Rgb panel = rgb(0x050505);
  const double lons[3] = {-74, -69, -64}, lats[3] = {-52.5, -54.5, -56};
  for (int month = 1; month <= 12; ++month) {
    draw(frame, Screen::kMap, fromWarsaw(2026, month, 15, 12, 0) + 11000, data);
    for (const double lon : lons) {
      for (const double lat : lats) {
        const MapPoint p = projectToMap(lon, lat);
        const int x = static_cast<int>(p.x), y = static_cast<int>(p.y);
        if (month == 1) std::printf("      Ziemia Ognista %.0f,%.1f -> %d,%d\n", lon, lat, x, y);
        CHECK(frame.get(x, y) != panel);
      }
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

TEST(dzien_data_sekundnik_i_pasek_zawsze) {
  const BoardData data = mockData();
  static FrameBuffer a, b;
  // Sobota w południe i środa po zamknięciu giełdy: poza notowaniami ciągłymi.
  const int64_t moments[2] = {fromWarsaw(2026, 12, 5, 12, 0), fromWarsaw(2026, 12, 2, 20, 30)};
  for (const int64_t now : moments) {
    renderScreen(a, Screen::kDay, now + 11000, 0, data, Settings{}), renderScreen(b, Screen::kDay, now + 12000, 0, data, Settings{});
    CHECK(has(a, 0, 10, 31, 14, color::kBeige));                        // data z dniem tygodnia w (0,10), ciepły beż (5.12.2026)
    CHECK(has(a, 30, 2, 45, 6, rgb(0x38709e)));                          // sekundnik :SS
    bool differ = false;
    for (int x = 30; x < 46; ++x) {
      for (int y = 2; y <= 6; ++y) differ = differ || a.get(x, y) != b.get(x, y);
    }
    CHECK(differ);
    int bar = 0;
    for (int x = 0; x < kWidth; ++x) bar += a.get(x, 8) != color::kSep ? 1 : 0;
    CHECK(bar > 10);                                                    // pasek minuty, nie sama linia
  }
}

// Podglad (build/wyniki): ogien ATH w kolejnych krokach, poza sesja pelna i przygaszona.
TEST(dzien_ogien_i_poza_sesja_podglad) {
  const BoardData data = mockData();
  static FrameBuffer f;
  const int64_t now = fromWarsaw(2026, 12, 2, 12, 0);
  int64_t found = -1;
  for (int64_t ms = 0; ms < 120000 && found < 0; ms += 500) {
    renderScreen(f, Screen::kDay, now, ms, data, Settings{});
    for (int x = 0; x < kWidth && found < 0; ++x) {
      if (f.get(x, 58) == rgb(0xfff3b0)) found = ms;  // biel żaru liter ATH
    }
  }
  CHECK(found >= 0);
  if (found < 0) return;
  int flameDiodes = 0;
  for (int i = 0; i < 12; ++i) {
    renderScreen(f, Screen::kDay, now, found + i * 70, data, Settings{});
    for (int y = 52; y <= 56; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        const Rgb c = f.get(x, y);
        if (c == rgb(0xff8a1a) || c == rgb(0xe05a00) || c == rgb(0xfff3b0) || c == rgb(0xffd23f)) ++flameDiodes;
      }
    }
    char name[48];
    std::snprintf(name, sizeof name, "/ogien_%02d.ppm", i);
    savePpm(testing::outputDir() + name, f);
  }
  CHECK(flameDiodes > 12);
  const int64_t offHours = fromWarsaw(2026, 12, 5, 12, 0);
  setOffSessionDim(1.0);
  renderScreen(f, Screen::kDay, offHours + 41000, 0, data, Settings{});
  savePpm(testing::outputDir() + "/poza_sesja_pelna.ppm", f);
  setOffSessionDim(0.7);
  renderScreen(f, Screen::kDay, offHours + 41000, 0, data, Settings{});
  savePpm(testing::outputDir() + "/poza_sesja_przygaszona.ppm", f);
  setOffSessionDim(1.0);
}

TEST(mapa_znane_miasta_leza_na_ladzie) {
  // Dioda wyznaczona przez rzut dla 20 miast ma być lądem (mapa lipcowa: klasa koloru to ląd albo śnieg), a przy miastach
  // nadmorskich co najmniej sąsiednia dioda. Sprawdza, że ląd i rzut liczą się z tej samej tabeli.
  struct City {
    const char* name;
    double lon, lat;
  };
  const City cities[20] = {{"Londyn", -0.1, 51.5}, {"Paryz", 2.35, 48.85}, {"Madryt", -3.7, 40.4},
                           {"Rzym", 12.5, 41.9}, {"Oslo", 10.75, 59.9}, {"Seattle", -122.3, 47.6},
                           {"San Francisco", -122.4, 37.8}, {"Vancouver", -123.1, 49.3},
                           {"Anchorage", -149.9, 61.2}, {"Moskwa", 37.6, 55.75}, {"Tokio", 139.7, 35.7},
                           {"Sydney", 151.2, -33.9}, {"Kapsztad", 18.4, -33.9}, {"Rio", -43.2, -22.9},
                           {"Nowy Jork", -74, 40.7}, {"Chicago", -87.6, 41.9}, {"Reykjavik", -21.9, 64.1},
                           {"Kair", 31.2, 30}, {"Delhi", 77.2, 28.6}, {"Pekin", 116.4, 39.9}};
  const auto isLand = [&](int x, int y) {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return false;
    const uint8_t cls = gen::kMapClass[gen::kDayMaps[6][y * kWidth + x]];
    return cls == gen::kClassLand || cls == gen::kClassSnow;
  };
  int exact = 0;
  for (const City& c : cities) {
    const MapPoint p = projectToMap(c.lon, c.lat);
    const int x = static_cast<int>(p.x), y = static_cast<int>(p.y);
    const bool hit = isLand(x, y);
    bool near = hit;
    for (int dy = -1; dy <= 1; ++dy) {
      for (int dx = -1; dx <= 1; ++dx) near = near || isLand(x + dx, y + dy);
    }
    exact += hit ? 1 : 0;
    if (!hit) std::printf("      %s (%d,%d): dioda to woda, sasiednia ladowa: %d\n", c.name, x, y, near ? 1 : 0);
    CHECK(near);
  }
  CHECK(exact >= 15);
}

// Podglad (build/wyniki): mapa w czterech momentach, ISS w trzech stylach.


namespace {
// Stacja stojąca w jednym miejscu (do sprawdzenia położenia napisu).
class FixedTrack final : public GroundTrack {
 public:
  FixedTrack(double lat, double lon) : lat_(lat), lon_(lon) {}
  bool subpoint(int64_t, double& latDeg, double& lonDeg) const override {
    latDeg = lat_;
    lonDeg = lon_;
    return true;
  }

 private:
  double lat_, lon_;
};
}  // namespace

TEST(mapa_iss_napis_zawsze_caly_i_nigdy_na_blokach) {
  const Rgb iss = rgb(0xff40d0);
  static FrameBuffer glyphs;
  glyphs.clear(color::kBlack);
  drawText(glyphs, 0, 0, "ISS", kF3, iss);
  int glyphPixels = 0;
  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 16; ++x) glyphPixels += glyphs.get(x, y) == iss;
  }
  CHECK(glyphPixels > 0);
  // Punkty w diodach: przy obu krawędziach, nad datą, zegarem i miastami oraz pod blokami.
  const int pts[][2] = {{1, 20}, {0, 10}, {126, 20}, {127, 10}, {2, 47}, {12, 48}, {30, 54}, {100, 54},
                        {125, 54}, {5, 53}, {10, 60}, {120, 60}, {64, 1}, {0, 0}, {127, 0}, {64, 31}};
  static FrameBuffer frame;
  const int64_t now = utcMsFromCivil(2027, 1, 15) + 12 * 3600000LL;
  for (const auto& pt : pts) {
    double lon = 0, lat = 0;
    unprojectFromMap(pt[0] + 0.5, pt[1] + 0.5, lon, lat);
    const FixedTrack track(lat, lon);
    drawMapScreen(frame, now, 0, &track);
    savePpm(testing::outputDir() + "/iss_napis_" + std::to_string(pt[0]) + "_" + std::to_string(pt[1]) + ".ppm", frame);
    // Piksele w kolorze ISS poza kropką 3x3: napis, w całości albo wcale.
    int labelPixels = 0;
    bool inBlock = false;
    for (int y = 0; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        if (frame.get(x, y) != iss) continue;
        const bool nearDot = std::abs(x - pt[0]) <= 1 && std::abs(y - pt[1]) <= 1;
        if (!nearDot) ++labelPixels;
        const bool block = (y >= 50 && y < 56 && x < 24) || (y >= 56 && x < 40) || (y >= 57 && x >= 90);
        inBlock = inBlock || (block && !nearDot);
      }
    }
    // Wszystkie piksele śladu to ta sama stacja w tym samym miejscu, więc poza kropką zostaje tylko napis.
    if (!CHECK(labelPixels == glyphPixels || labelPixels == 0)) std::printf("      punkt %d,%d: %d\n", pt[0], pt[1], labelPixels);
    CHECK(!inBlock);
    // Tło bloków nienaruszone: narożniki schodka daty i zegara.
    CHECK(frame.get(0, 50) == rgb(0x050505) && frame.get(0, 63) == rgb(0x050505));
    CHECK(frame.get(127, 63) == rgb(0x050505));
    // Napis nie może zasłonić bloków: żaden piksel koloru ISS w bloku zegara (kolory zegara są inne).
    for (int y = 56; y < 64; ++y) {
      for (int x = 0; x < 6; ++x) CHECK(frame.get(x, y) != iss);
    }
    if (pt[1] < 45) CHECK(labelPixels == glyphPixels);  // z dala od bloków napis jest zawsze
  }
}
