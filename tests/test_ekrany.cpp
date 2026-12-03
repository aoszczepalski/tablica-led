// Zgodność ekranów z wzorcami golden: te same dane i czas co makieta, porównanie dioda po diodzie.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "civil_time.h"
#include "data_model.h"
#include "render.h"
#include "map_projection.h"
#include "screens/map_screen.h"
#include "testing.h"

using namespace tablica;

namespace {

constexpr int kBytes = kWidth * kHeight * 3;

// Uproszczona orbita ISS z makiety mapy (mapa.js). Rdzeń używa SGP4, ale wzorce powstały z tym
// modelem, więc test podaje go mapie i dzięki temu porównuje także rysowanie śladu i podpisu.
class MockupIss final : public GroundTrack {
 public:
  bool subpoint(int64_t utcMs, double& latDeg, double& lonDeg) const override {
    utcMs -= utcMs % kMinuteMs;  // makieta liczy stację dla pełnej minuty
    const double pi = 3.14159265358979323846, rad = pi / 180;
    const double minutes = static_cast<double>(utcMs - utcMsFromCivil(2026, 11, 29)) / 60000;
    const double u = 2 * pi * minutes / 92.9, inclination = 51.64 * rad;
    latDeg = std::asin(std::sin(inclination) * std::sin(u)) / rad;
    const double lon = (std::atan2(std::cos(inclination) * std::sin(u), std::cos(u)) / rad) -
                       360 * minutes / 1436.07 + 40;
    lonDeg = std::fmod(std::fmod(lon, 360) + 540, 360) - 180;
    return true;
  }
};

std::string readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void savePpm(const std::string& path, const unsigned char* data) {
  std::ofstream out(path, std::ios::binary);
  out << "P6\n" << kWidth << ' ' << kHeight << "\n255\n";
  out.write(reinterpret_cast<const char*>(data), kBytes);
}

}  // namespace

TEST(ekrany_zgodne_z_wzorcami) {
  const std::string dir = testing::vectorsDir() + "/ekrany/";
  std::ifstream list(dir + "przypadki.tsv", std::ios::binary);
  CHECK(list.good());
  static FrameBuffer frame;
  const Settings settings;
  const MockupIss mockupIss;
  int compared = 0, identical = 0;
  std::string line;
  while (std::getline(list, line)) {
    std::istringstream s(line);
    std::string name, file;
    int screen = 0;
    long long now = 0, onScreen = 0;
    int denied = 0;
    s >> name >> screen >> now >> onScreen >> file >> denied;

    BoardData data;
    if (!testing::check(parseBoardData(readFile(dir + file), data) == ParseStatus::kOk, name.c_str(), __FILE__,
                        __LINE__)) {
      continue;
    }
    data.accessDenied = denied != 0;  // stan po odrzuconym pobraniu nie jest częścią pliku
    if (static_cast<Screen>(screen) == Screen::kMap) {
      frame.clear();
      drawMapScreen(frame, now, onScreen, &mockupIss);
    } else {
      renderScreen(frame, static_cast<Screen>(screen), now, onScreen, data, settings);
    }

    // Obraz z rdzenia zapisujemy zawsze, także gdy brakuje wzorca: z niego powstają migawki (tools/golden/migawki.py).
    savePpm(testing::outputDir() + "/ekran_" + name + ".ppm", reinterpret_cast<const unsigned char*>(frame.data()));
    const std::string expected = readFile(dir + name + ".rgb");
    if (!testing::check(expected.size() == static_cast<std::size_t>(kBytes), name.c_str(), __FILE__, __LINE__)) {
      continue;
    }
    ++compared;
    const auto* got = reinterpret_cast<const unsigned char*>(frame.data());
    int different = 0, largest = 0, minX = kWidth, minY = kHeight, maxX = -1, maxY = -1;
    for (int i = 0; i < kWidth * kHeight; ++i) {
      int worst = 0;
      for (int c = 0; c < 3; ++c) {
        const int d = std::abs(static_cast<int>(got[i * 3 + c]) -
                               static_cast<int>(static_cast<unsigned char>(expected[static_cast<std::size_t>(i * 3 + c)])));
        if (d > worst) worst = d;
      }
      if (worst == 0) continue;
      ++different;
      if (worst > largest) largest = worst;
      const int x = i % kWidth, y = i / kWidth;
      minX = x < minX ? x : minX, minY = y < minY ? y : minY;
      maxX = x > maxX ? x : maxX, maxY = y > maxY ? y : maxY;
    }
    if (different == 0) {
      ++identical;
      continue;
    }
    std::printf("  %s: rozne diody: %d, najwieksza roznica kanalu: %d, obszar x %d-%d, y %d-%d\n", name.c_str(),
                different, largest, minX, maxX, minY, maxY);
    testing::check(false, name.c_str(), __FILE__, __LINE__);
  }
  std::printf("      %d ekranow porownanych, identycznych co do diody: %d\n", compared, identical);
  CHECK(compared == 84);
}

// Podgląd wariantów rzutu mapy (tools/testy.py składa z nich build/mapa_warianty.png).
TEST(mapa_warianty_rzutu_podglad) {
  static FrameBuffer frame;
  const MockupIss mockupIss;
  const int saved = mapVariant();
  struct Moment {
    const char* name;
    int y, m, d, h;
  };
  const Moment moments[] = {{"sty_1200", 2027, 1, 15, 12}, {"lip_0300", 2026, 7, 15, 3}, {"gru_2100", 2026, 12, 3, 21}};
  for (int v = 0; v < kMapVariantCount; ++v) {
    setMapVariant(v);
    for (const Moment& mo : moments) {
      const int64_t now = utcMsFromCivil(mo.y, mo.m, mo.d) + mo.h * 3600000LL;
      frame.clear();
      drawMapScreen(frame, now, 0, &mockupIss);
      char name[64];
      std::snprintf(name, sizeof name, "/mapa_wariant%c_%s.ppm", 'A' + v, mo.name);
      savePpm(testing::outputDir() + name, reinterpret_cast<const unsigned char*>(frame.data()));
    }
  }
  setMapVariant(saved);
}
