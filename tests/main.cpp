#include <cstdio>

#include "testing.h"

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("uzycie: testy <katalog wektorow> <katalog wyjsciowy>\n");
    return 2;
  }
  testing::vectorsDir() = argv[1];
  testing::outputDir() = argv[2];
  int failedCases = 0;
  for (const auto& c : testing::cases()) {
    const int before = testing::failures();
    c.run();
    const bool ok = testing::failures() == before;
    if (!ok) ++failedCases;
    std::printf("%s  %s\n", ok ? "ok  " : "BLAD", c.name);
  }
  std::printf("\ntesty: %d, nieudane: %d, bledne sprawdzenia: %d\n", static_cast<int>(testing::cases().size()),
              failedCases, testing::failures());
  return testing::failures() == 0 && !testing::cases().empty() ? 0 : 1;
}
