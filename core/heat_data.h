#pragma once
// Heat mapy (docs/13_heat_mapy.md): plik heatmapy.json z gotowymi prostokątami kafelków. Układ liczy automat
// (pipeline/heat.py), tablica tylko rysuje, więc plansze nie zmieniają się między odświeżeniami bez zmiany składu.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "data_model.h"

namespace tablica {

constexpr int kHeatAliasMax = 7;  // znaków skrótu spółki (bez zera)

struct HeatTile {
  int16_t x = 0, y = 0, w = 0, h = 0;  // w diodach ekranu, razem z czarną linią po prawej i na dole
  int16_t change10 = 0;                // zmiana dzienna w dziesiątych procenta
  char alias[kHeatAliasMax + 1] = {};
};

struct HeatBoard {
  std::string name;       // "S&P500"
  std::string dominance;  // "M7 32%", puste gdy plansza nie ma
  int64_t quotesMs = kNoTime;     // czas najstarszego kursu narysowanych kafelków (UTC)
  int64_t greyFromMs = kNoTime;   // od tej chwili kursy są o sesję w tyle (reguła świeżości), kNoTime: zawsze świeże
  std::vector<HeatTile> tiles;
};

struct HeatBoards {
  int64_t generatedMs = kNoTime;
  std::vector<HeatBoard> boards;
};

// Przy błędzie `out` zostaje bez zmian.
ParseStatus parseHeatBoards(std::string_view json, HeatBoards& out);

// Kolor kafelka dla zmiany w procentach: symetryczna skala do +-10% (docs/13_heat_mapy.md), dokładnie 0 ma własny kolor.
}  // namespace tablica
