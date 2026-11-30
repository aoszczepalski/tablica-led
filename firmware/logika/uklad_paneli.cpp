#include "uklad_paneli.h"

namespace tablica {
namespace fw {

ChainPos chainPosition(const PanelLayout& layout, int x, int y) {
  const int place = (x >= kPanelWidth ? 1 : 0) + (y >= kPanelHeight ? 2 : 0);
  int px = x % kPanelWidth, py = y % kPanelHeight;
  if (layout.rotated[place]) {
    px = kPanelWidth - 1 - px;
    py = kPanelHeight - 1 - py;
  }
  return {layout.segment[place] * kPanelWidth + px, py};
}

bool isValid(const PanelLayout& layout) {
  unsigned seen = 0;
  for (const uint8_t s : layout.segment) {
    if (s >= kPanels || (seen & (1u << s)) != 0) return false;
    seen |= 1u << s;
  }
  return true;
}

PanelLayout layoutPreset(int number) {
  const int n = ((number % kLayoutPresets) + kLayoutPresets) % kLayoutPresets;
  const int corner = n / 2;          // 0 lewy górny, 1 prawy górny, 2 lewy dolny, 3 prawy dolny
  const bool snake = n % 2 == 0;     // wężykiem albo oba rzędy w tę samą stronę
  const bool fromRight = corner % 2 != 0;
  const bool fromBottom = corner / 2 != 0;
  PanelLayout layout;
  for (int index = 0; index < kPanels; ++index) {
    const bool second = index >= 2;  // drugi rząd w kolejności łańcucha
    bool right = (index % 2 != 0) != fromRight;
    if (second && snake) right = !right;
    const bool bottom = second != fromBottom;
    const int place = (right ? 1 : 0) + (bottom ? 2 : 0);
    layout.segment[place] = static_cast<uint8_t>(index);
    // Wężyk: rząd, w którym łańcuch wraca, ma panele obrócone, żeby taśmy sięgały.
    layout.rotated[place] = snake && second;
  }
  return layout;
}

int presetOf(const PanelLayout& layout) {
  for (int n = 0; n < kLayoutPresets; ++n) {
    const PanelLayout p = layoutPreset(n);
    bool same = true;
    for (int i = 0; i < kPanels; ++i) same = same && p.segment[i] == layout.segment[i] && p.rotated[i] == layout.rotated[i];
    if (same) return n;
  }
  return -1;
}

const char* colorOrderName(int order) {
  static const char* const names[kColorOrders] = {"RGB", "RBG", "GRB", "GBR", "BRG", "BGR"};
  return order >= 0 && order < kColorOrders ? names[order] : "RGB";
}

Rgb reorder(Rgb c, int order) {
  switch (order) {
    case 1: return {c.r, c.b, c.g};
    case 2: return {c.g, c.r, c.b};
    case 3: return {c.g, c.b, c.r};
    case 4: return {c.b, c.r, c.g};
    case 5: return {c.b, c.g, c.r};
    default: return c;
  }
}

}  // namespace fw
}  // namespace tablica
