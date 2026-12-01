// Ekran F7 Mandelbrota: zgodność z wzorcami (makieta w float, tools/podglad/makieta_f7.js),
// podział na dwie części, postój bez liczenia i kolejność miejsc.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

#include "civil_time.h"
#include "render.h"
#include "screens/mandelbrot_screen.h"
#include "testing.h"

using namespace tablica;

namespace {

constexpr int kBytes = kWidth * kHeight * 3;

MandelbrotLayers& layersA() {
  static MandelbrotLayers* const layers = createMandelbrotLayers(nullptr);
  return *layers;
}
MandelbrotLayers& layersB() {
  static MandelbrotLayers* const layers = createMandelbrotLayers(nullptr);
  return *layers;
}

std::string readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

int differences(const Canvas& a, const Canvas& b) {
  int count = 0;
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) count += a.get(x, y) != b.get(x, y);
  }
  return count;
}

// Dwie części liczone osobno, w odwrotnej kolejności niż na jednym rdzeniu.
void twoParts(MandelbrotJob job, void* context) {
  job(context, 1, 2);
  job(context, 0, 2);
}

}  // namespace

TEST(mandelbrot_zgodny_z_wzorcami) {
  const std::string dir = testing::vectorsDir() + "/ekrany/";
  std::ifstream list(dir + "mandelbrot.tsv", std::ios::binary);
  CHECK(list.good());
  static FrameBuffer frame;
  int compared = 0, identical = 0;
  std::string line;
  while (std::getline(list, line)) {
    std::istringstream s(line);
    std::string name;
    long long now = 0, onScreen = 0;
    int place = 0, palette = 0;
    s >> name >> now >> onScreen >> place >> palette;
    drawMandelbrot(frame, now, onScreen, place, palette, layersA());
    const std::string expected = readFile(dir + name + ".rgb");
    if (!testing::check(expected.size() == static_cast<std::size_t>(kBytes), name.c_str(), __FILE__, __LINE__)) {
      continue;
    }
    ++compared;
    const auto* got = reinterpret_cast<const unsigned char*>(frame.data());
    std::ofstream out(testing::outputDir() + "/ekran_" + name + ".ppm", std::ios::binary);
    out << "P6\n" << kWidth << ' ' << kHeight << "\n255\n";
    out.write(reinterpret_cast<const char*>(got), kBytes);
    int different = 0;
    for (int i = 0; i < kWidth * kHeight; ++i) {
      for (int c = 0; c < 3; ++c) {
        if (got[i * 3 + c] != static_cast<unsigned char>(expected[static_cast<std::size_t>(i * 3 + c)])) {
          ++different;
          break;
        }
      }
    }
    if (different == 0) {
      ++identical;
      continue;
    }
    std::printf("  %s: rozne diody: %d\n", name.c_str(), different);
    testing::check(false, name.c_str(), __FILE__, __LINE__);
  }
  std::printf("      mandelbrot: %d wzorcow porownanych, identycznych co do diody: %d\n", compared, identical);
  CHECK(compared == 15);
}

TEST(mandelbrot_widok_i_cykl) {
  const MandelbrotView start = mandelbrotView(0, 0);
  CHECK(start.zoom == 1 && start.maxIterations == 60 && start.place == 0);
  CHECK(start.left == -0.62 - 1.6 && start.step == 3.2 / 128);
  const MandelbrotView end = mandelbrotView(110, 1);
  CHECK(end.zoom > 99999.9 && end.zoom < 100000.1 && end.maxIterations == 600 && end.place == 1);
  const MandelbrotView stop = mandelbrotView(119.9, 1);
  CHECK(stop.zoom == end.zoom && stop.left == end.left && stop.top == end.top);
  CHECK(mandelbrotView(120, 2).place == 0 && mandelbrotView(245, 0).place == 2 && mandelbrotView(-5, 0).zoom == 1);
}

TEST(mandelbrot_dwie_czesci_i_postoj_bez_liczenia) {
  static FrameBuffer one, two, still;
  const int64_t now = utcMsFromCivil(2026, 12, 1, 20, 0);
  setMandelbrotRunner(layersB(), &twoParts);
  MandelbrotStats stats;
  drawMandelbrot(one, now, 59300, 2, 0, layersA(), &stats);
  const uint32_t whole = stats.iterations;
  drawMandelbrot(two, now, 59300, 2, 0, layersB(), &stats);
  CHECK(stats.computed && stats.iterations == whole && differences(one, two) == 0);

  // Postój: liczby iteracji zostają, zmieniają się tylko kolory.
  drawMandelbrot(still, now, 111000, 0, 0, layersA(), &stats);
  CHECK(stats.computed && stats.iterations > 0);
  drawMandelbrot(still, now, 117500, 0, 0, layersA(), &stats);
  CHECK(!stats.computed);
  drawMandelbrot(two, now, 117500, 0, 0, layersB(), &stats);
  CHECK(stats.computed && differences(still, two) == 0);
  setMandelbrotRunner(layersB(), nullptr);
}

TEST(mandelbrot_najciezsze_klatki) {
  static FrameBuffer frame;
  uint32_t most = 0;
  int mostPlace = 0;
  double mostSecond = 0;
  for (int place = 0; place < kMandelbrotPlaces; ++place) {
    for (int ms = 0; ms <= 110000; ms += 500) {
      MandelbrotStats stats;
      drawMandelbrot(frame, 0, ms, place, 0, layersA(), &stats);
      if (stats.iterations > most) most = stats.iterations, mostPlace = place, mostSecond = ms / 1000.0;
    }
  }
  std::printf("      najciezsza klatka: %.2f mln krokow petli (miejsce %d, %.1f s)\n", most / 1e6, mostPlace, mostSecond);
  CHECK(most < 2500000);
}

TEST(mandelbrot_kolejne_pokazy_to_kolejne_miejsca) {
  static FrameBuffer frame, expected;
  static RenderCache cache;
  cache.mandelbrot = &layersB();
  const Settings settings;
  const BoardData data;
  const int64_t now = utcMsFromCivil(2026, 12, 1, 21, 0);
  const auto shows = [&](int64_t screenMs, int place) {
    renderScreen(frame, Screen::kMandelbrot, now, screenMs, data, settings, &cache);
    drawMandelbrot(expected, now, screenMs, place, 0, layersA());
    return differences(frame, expected) == 0;
  };
  CHECK(shows(0, 0));
  CHECK(shows(40000, 0));
  CHECK(shows(0, 1));  // nowe wejście na ekran
  CHECK(shows(40000, 1));
  CHECK(shows(100, 2));
  CHECK(shows(0, 0));
}
