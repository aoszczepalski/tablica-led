#pragma once
// Pamięć długo liczonych części ekranów dla tablicy: linia nocy na mapie, cały ekran nieba poza
// sekundami, Układ Słoneczny poza Voyagerem i zegarem. Obraz jest taki sam jak bez niej.
// Po wczytaniu nowych danych albo zmianie ustawień trzeba wywołać invalidate().
#include <cstdint>

#include "framebuffer.h"

namespace tablica {

struct RenderCache {
  static constexpr int64_t kEmpty = INT64_MIN;

  void invalidate() { mapMinute = skyMinute = solarEvening = kEmpty; }

  int64_t mapMinute = kEmpty;
  int64_t skyMinute = kEmpty;
  int64_t solarEvening = kEmpty;
  int solarListNext = 0;  // gdzie kończy się lista planet (dla zegara)
  FrameBuffer map, sky, solar;
};

}  // namespace tablica
