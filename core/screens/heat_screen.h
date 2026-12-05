#pragma once
// Ekran heat map (docs/13_heat_mapy.md, makieta heatmapy4.png): cztery plansze (S&P500, WIG, STOXX600, KRYPTO) w rotacji.
// Układ kafelków przychodzi gotowy w heatmapy.json; tablica rysuje prostokąty, kolory zmian i podpisy.
#include <cstdint>

#include "../colors.h"
#include "../data_model.h"
#include "../framebuffer.h"
#include "../heat_data.h"
#include "../settings.h"

namespace tablica {

constexpr int64_t kHeatBoardMs = 15000;  // jak długo jedna plansza w rotacji
constexpr int kHeatMapX = 0, kHeatMapY = 14, kHeatMapW = 111, kHeatMapH = 50;  // pole mapy; skala x 124-127

// Kolor kafelka dla zmiany w procentach: ciemny fiolet dla 0,0, do +-0,3% przygaszony granat albo bordo, ok. +-1,5% pastel,
// ok. +-4% nasycony, +-10% i więcej ciemny granat albo ciemna czerwień. Symetrycznie, płynnie, bez szarości.
Rgb heatColor(double changePercent);
// Czy na tym kolorze podpis ma być czarny (pastele), a nie biały.
bool heatDarkText(Rgb c);

// Którą planszę pokazać: settings.heatBoard albo rotacja po screenMs. -1, gdy nie ma żadnej.
int heatBoardIndex(const HeatBoards* heat, const Settings& settings, int64_t screenMs);

void drawHeatScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data, const Settings& settings);

}  // namespace tablica
