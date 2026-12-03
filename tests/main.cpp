#include <cstdio>
#include <string>

#include "testing.h"

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("uzycie: testy <katalog wektorow> <katalog wyjsciowy>\n");
    return 2;
  }
  testing::vectorsDir() = argv[1];
  testing::outputDir() = argv[2];
  const std::string only = argc > 3 ? argv[3] : "";  // opcjonalnie: tylko testy z tym fragmentem nazwy
  int failedCases = 0;
  for (const auto& c : testing::cases()) {
    if (!only.empty()) {
      testing::failures() = 0;  // przy filtrowaniu pokazujemy od razu wszystkie błędy wybranych testów
      if (std::string(c.name).find(only) == std::string::npos) continue;
    }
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
