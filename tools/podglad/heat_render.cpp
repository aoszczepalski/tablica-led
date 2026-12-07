// Rysuje plansze heat map z pliku heatmapy.json rdzeniem (ten sam kod co tablica i symulator) do PPM 128x64.
//   heat_render PLIK.json KATALOG RRRR MM DD GG MM   (chwila czasu warszawskiego na zegarze ekranu)
// Buduje i uruchamia tools/podglad/heat_makieta_rdzen.py (nie wchodzi do testow).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "framebuffer.h"
#include "render.h"
#include "screens/heat_screen.h"

using namespace tablica;

int main(int argc, char** argv) {
  if (argc < 8) return 2;
  std::ifstream in(argv[1], std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  HeatBoards boards;
  if (parseHeatBoards(text, boards) != ParseStatus::kOk) {
    std::fprintf(stderr, "zly plik\n");
    return 1;
  }
  BoardData data;
  data.heat = &boards;
  Settings settings;
  FrameBuffer frame;
  const int64_t now =
      fromWarsaw(std::atoi(argv[3]), std::atoi(argv[4]), std::atoi(argv[5]), std::atoi(argv[6]), std::atoi(argv[7])) + 7000;
  for (int i = 0; i < static_cast<int>(boards.boards.size()); ++i) {
    settings.heatBoard = i;
    renderScreen(frame, Screen::kHeat, now, 0, data, settings);
    const std::string path = std::string(argv[2]) + "/heat_" + std::to_string(i) + ".ppm";
    if (FILE* out = std::fopen(path.c_str(), "wb")) {
      std::fprintf(out, "P6\n128 64\n255\n");
      std::fwrite(frame.data(), 1, 128 * 64 * 3, out);
      std::fclose(out);
    }
  }
  std::printf("%d plansz\n", static_cast<int>(boards.boards.size()));
  return 0;
}
