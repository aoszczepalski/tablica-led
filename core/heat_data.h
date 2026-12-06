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
  int64_t yellowFromMs = kNoTime; // od tej chwili o dwie sesje i więcej (krypto: po dobie): żółty napis kursów, kNoTime: nigdy
  std::vector<HeatTile> tiles;
};

struct HeatBoards {
  int64_t generatedMs = kNoTime;
  std::vector<HeatBoard> boards;
};

// Przy błędzie `out` zostaje bez zmian. Dwa przebiegi po tekście: pierwszy zlicza kafelki, drugi buduje wektory z dokładną
// rezerwacją (bez podwajania pojemności: ok. 18 B na kafelek i nic ponad to; docs/13_heat_mapy.md, "Pamięć"). Na tablicy woła się
// to pod ModelInPsram (main.cpp), więc plansze i wszystko, co ma 16 B albo więcej, lądują w PSRAM; tu nie ma innych alokacji.
ParseStatus parseHeatBoards(std::string_view json, HeatBoards& out);

constexpr int kHeatMaxBoards = 8;  // dla tylu plansz wektory mają dokładną rezerwację (ekran zna cztery)
}  // namespace tablica
