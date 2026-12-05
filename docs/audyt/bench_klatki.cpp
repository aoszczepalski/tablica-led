// Audyt D, R8: pomiar czasu klatki rdzenia na komputerze. Budowa (z korzenia repo, po skompilowaniu rdzenia do obiektów):
//   c++ -std=c++17 -O1 -fno-exceptions -fno-rtti -ffp-contract=off -I core -I firmware/logika docs/audyt/bench_klatki.cpp <obiekty core i firmware/logika> -o bench
// Wymaga mock/dane.json i mock/heatmapy.json w bieżącym katalogu. Nie jest podpięty do testów.
// Pomiar czasu klatki rdzenia na komputerze, na ekran (z pamięcią podręczną jak na tablicy i bez).
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "heat_data.h"
#include "render.h"
#include "settings.h"

using namespace tablica;

static std::string slurp(const char* p) {
  std::ifstream in(p, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

int main() {
  static BoardData data;
  parseBoardData(slurp("mock/dane.json"), data);
  static HeatBoards heat;
  parseHeatBoards(slurp("mock/heatmapy.json"), heat);
  data.heat = &heat;
  static FrameBuffer f;
  Settings s;
  struct Item { const char* name; Screen sc; int h; };
  const Item items[] = {{"dzien (notowania)", Screen::kDay, 12}, {"mapa", Screen::kMap, 12}, {"mapa noc", Screen::kMap, 23},
                        {"niebo (noc)", Screen::kSky, 23}, {"uklad", Screen::kSolar, 23}, {"heat", Screen::kHeat, 12},
                        {"F5 swieta", Screen::kXmas, 12}, {"F7 mandelbrot", Screen::kMandelbrot, 12}, {"F8 warszawa", Screen::kWarsaw, 12}};
  for (int cached = 0; cached < 2; ++cached) {
    std::printf("--- %s\n", cached ? "z RenderCache (jak tablica)" : "bez pamieci podrecznej");
    static RenderCache cache;
    for (const Item& it : items) {
      const int64_t base = fromWarsaw(2026, 12, 21, it.h, 15);
      const int n = it.sc == Screen::kMandelbrot ? 30 : 300;
      cache.invalidate();
      // rozgrzewka
      for (int i = 0; i < 3; ++i) renderScreen(f, it.sc, base + i * 40, i * 40, data, s, cached ? &cache : nullptr);
      double worst = 0, sum = 0;
      for (int i = 0; i < n; ++i) {
        const int64_t now = base + 1000 + i * 125;
        const auto a = std::chrono::steady_clock::now();
        renderScreen(f, it.sc, now, 1000 + i * 125, data, s, cached ? &cache : nullptr);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
        sum += ms;
        if (ms > worst) worst = ms;
      }
      std::printf("%-20s srednio %.3f ms, najdluzsza %.3f ms\n", it.name, sum / n, worst);
    }
  }
}
