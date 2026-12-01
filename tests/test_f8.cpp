// Ekran F8: zgodność z makietą co do diody (samo miasto i klatki z nagrania).
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

#include "civil_time.h"
#include "f8_data.h"
#include "f8_traffic.h"
#include "screens/f8_screen.h"
#include "testing.h"

using namespace tablica;

namespace {

constexpr int kBytes = kWidth * kHeight * 3;

F8Layers& layers() {
  static F8Layers* const l = createF8Layers(nullptr);
  return *l;
}

std::string readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

bool sameAsReference(const Canvas& frame, const std::string& name) {
  const std::string expected = readFile(testing::vectorsDir() + "/ekrany/" + name + ".rgb");
  if (!testing::check(expected.size() == static_cast<std::size_t>(kBytes), name.c_str(), __FILE__, __LINE__)) {
    return false;
  }
  const auto* got = reinterpret_cast<const unsigned char*>(frame.data());
  std::ofstream out(testing::outputDir() + "/ekran_" + name + ".ppm", std::ios::binary);
  out << "P6\n" << kWidth << ' ' << kHeight << "\n255\n";
  out.write(reinterpret_cast<const char*>(got), kBytes);
  int different = 0, minX = kWidth, minY = kHeight, maxX = -1, maxY = -1;
  for (int i = 0; i < kWidth * kHeight; ++i) {
    for (int c = 0; c < 3; ++c) {
      if (got[i * 3 + c] != static_cast<unsigned char>(expected[static_cast<std::size_t>(i * 3 + c)])) {
        ++different;
        const int x = i % kWidth, y = i / kWidth;
        minX = x < minX ? x : minX, minY = y < minY ? y : minY;
        maxX = x > maxX ? x : maxX, maxY = y > maxY ? y : maxY;
        break;
      }
    }
  }
  if (different != 0) {
    std::printf("  %s: rozne diody: %d, obszar x %d-%d, y %d-%d\n", name.c_str(), different, minX, maxX, minY, maxY);
  }
  return different == 0;
}

}  // namespace

TEST(f8_miasto_zgodne_z_makieta) {
  std::ifstream list(testing::vectorsDir() + "/ekrany/f8.tsv", std::ios::binary);
  CHECK(list.good());
  static FrameBuffer frame;
  int compared = 0, identical = 0;
  std::string line;
  while (std::getline(list, line)) {
    std::istringstream s(line);
    std::string name, icon;
    int planes = 0, part = 0, homeX = 0, homeY = 0, noData = 0;
    long long now = 0, onScreen = 0;
    double temp = 0;
    s >> name >> planes >> now >> onScreen >> part >> icon >> temp >> homeX >> homeY >> noData;
    if (planes != 0) continue;
    Weather weather;
    weather.temp = temp;
    weather.icon = icon;
    F8Scene scene;
    scene.clockMs = now;
    scene.animMs = onScreen;
    scene.part = part < 0 ? f8DayPart(now) : static_cast<F8DayPart>(part);
    scene.weather = &weather;
    if (homeX >= 0) {
      scene.home.shown = true;
      scene.home.x = homeX;
      scene.home.y = homeY;
    }
    static const F8View empty;  // żadnego odczytu od wejścia na ekran
    if (noData != 0) scene.traffic = &empty;
    drawF8(frame, scene, layers());
    ++compared;
    const bool ok = sameAsReference(frame, name);
    identical += ok;
    CHECK(ok);
  }
  std::printf("      f8 miasto: %d wzorcow porownanych, identycznych co do diody: %d\n", compared, identical);
  CHECK(compared == 16);
}

TEST(f8_klatki_z_nagrania_zgodne_z_makieta) {
  static F8Recording recording;
  static F8RouteList routes;
  CHECK(parseF8Recording(readFile("tests/f8/nagranie_2026-12-01_1415.json"), recording));
  CHECK(parseF8Routes(readFile("tests/f8/trasy_mock.json"), routes));
  std::ifstream list(testing::vectorsDir() + "/ekrany/f8.tsv", std::ios::binary);
  static FrameBuffer frame;
  static F8View view;
  static F8Playback playback;
  int compared = 0, identical = 0;
  std::string line;
  while (std::getline(list, line)) {
    std::istringstream s(line);
    std::string name, icon;
    int planes = 0, part = 0, homeX = 0, homeY = 0;
    long long now = 0, onScreen = 0;
    double temp = 0;
    s >> name >> planes >> now >> onScreen >> part >> icon >> temp >> homeX >> homeY;
    if (planes == 0) continue;
    Weather weather;
    weather.temp = temp;
    weather.icon = icon;
    int64_t clock = 0;
    playback.start(&recording);
    playback.view(onScreen, routes, view, clock);
    CHECK(clock == now);
    F8Scene scene;
    scene.clockMs = clock;
    scene.animMs = onScreen;
    scene.part = static_cast<F8DayPart>(part);
    scene.weather = &weather;
    if (homeX >= 0) {
      scene.home.shown = true;
      scene.home.x = homeX;
      scene.home.y = homeY;
    }
    scene.traffic = &view;
    drawF8(frame, scene, layers());
    ++compared;
    const bool ok = sameAsReference(frame, name);
    identical += ok;
    CHECK(ok);
  }
  std::printf("      f8 z nagrania: %d wzorcow porownanych, identycznych co do diody: %d\n", compared, identical);
  CHECK(compared == 16);
}

TEST(f8_pory_dnia_i_znacznik_domu) {
  const auto part = [](int month, int hour, int minute) {
    return f8DayPart(fromWarsaw(2026, month, 15, hour, minute));
  };
  CHECK(part(12, 12, 0) == F8DayPart::kDay);
  CHECK(part(12, 7, 20) == F8DayPart::kDawn);
  CHECK(part(12, 15, 40) == F8DayPart::kDusk);
  CHECK(part(12, 23, 0) == F8DayPart::kNight && part(12, 3, 0) == F8DayPart::kNight);
  CHECK(part(6, 21, 20) == F8DayPart::kDusk && part(6, 12, 0) == F8DayPart::kDay);
  // Środek mapy to dioda (64, 32), poza mapą znacznika nie ma.
  const F8Home centre = f8HomeAt(52.215, 21.025);
  CHECK(centre.shown && centre.x == 64 && centre.y == 32);
  CHECK(!f8HomeAt(50.06, 19.94).shown && !f8HomeAt(52.215, 21.5).shown);
}
