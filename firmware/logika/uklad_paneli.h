#pragma once
// Cztery panele 64x32 w układzie 2x2: który odcinek łańcucha HUB75 leży gdzie, czy jest obrócony
// o 180 stopni i w jakiej kolejności panel przyjmuje kolory. Ustala się to programem testowym.
#include <cstdint>

#include "colors.h"

namespace tablica {
namespace fw {

constexpr int kPanelWidth = 64;
constexpr int kPanelHeight = 32;
constexpr int kPanels = 4;
constexpr int kChainWidth = kPanels * kPanelWidth;  // bufor łańcucha: 256x32

// Miejsca na tablicy, patrząc od przodu: 0 lewy górny, 1 prawy górny, 2 lewy dolny, 3 prawy dolny.
struct PanelLayout {
  uint8_t segment[kPanels] = {0, 1, 3, 2};  // który odcinek łańcucha (0 = x 0-63) jest w danym miejscu
  bool rotated[kPanels] = {false, false, true, true};
};

struct ChainPos {
  int x, y;
};

// Dioda tablicy (0-127, 0-63) w buforze łańcucha (0-255, 0-31).
ChainPos chainPosition(const PanelLayout& layout, int x, int y);

// Czy każdy odcinek łańcucha występuje dokładnie raz.
bool isValid(const PanelLayout& layout);

// Gotowe układy do przełączania w programie testowym: start w jednym z czterech rogów, wężykiem
// (drugi rząd obrócony) albo oba rzędy w tę samą stronę.
constexpr int kLayoutPresets = 8;
PanelLayout layoutPreset(int number);
// Numer gotowego układu równego `layout` albo -1.
int presetOf(const PanelLayout& layout);

// Kolejność kolorów panelu: 0 RGB, 1 RBG, 2 GRB, 3 GBR, 4 BRG, 5 BGR.
constexpr int kColorOrders = 6;
const char* colorOrderName(int order);
Rgb reorder(Rgb c, int order);

}  // namespace fw
}  // namespace tablica
