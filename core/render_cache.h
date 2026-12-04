#pragma once
// Pamięć długo liczonych części ekranów dla tablicy: linia nocy na mapie, cały ekran nieba poza
// sekundami, Układ Słoneczny poza Voyagerem i zegarem. Obraz jest taki sam jak bez niej.
// Po wczytaniu nowych danych albo zmianie ustawień trzeba wywołać invalidate().
#include <cstdint>

#include "framebuffer.h"

namespace tablica {

struct XmasLayers;  // screens/xmas_screen.h
struct MandelbrotLayers;  // screens/mandelbrot_screen.h
struct F8Layers;  // screens/f8_screen.h
struct F8View;    // f8_traffic.h
void invalidate(XmasLayers& layers);

struct RenderCache {
  static constexpr int64_t kEmpty = INT64_MIN;

  void invalidate() {
    mapMinute = skyMinute = solarEvening = issTrailKey = kEmpty;
    if (xmas != nullptr) tablica::invalidate(*xmas);
  }

  int64_t mapMinute = kEmpty;
  int64_t skyMinute = kEmpty;
  int64_t solarEvening = kEmpty;
  // Ślad ISS (diody przeszłe i przyszłe) liczony co kIssTrailRefreshMs, nie w każdej klatce: SGP4 ma ok. 30 wywołań
  // z trygonometrią w double, a ESP32 liczy double programowo.
  static constexpr int kIssTrailRefreshMs = 5000;
  static constexpr int kIssTrailMax = 40;
  struct TrailDot {
    int16_t x, y;
    uint8_t future;
  };
  int64_t issTrailKey = kEmpty;
  int issTrailCount = 0;
  TrailDot issTrail[kIssTrailMax];
  int solarListNext = 0;  // gdzie kończy się lista planet (dla zegara)
  FrameBuffer map, sky, solar;
  // Bufory ekranu świątecznego; przydziela je właściciel pamięci (na tablicy w PSRAM).
  XmasLayers* xmas = nullptr;
  // Liczby iteracji i licznik pokazów ekranu F7 (nie zależą od danych).
  MandelbrotLayers* mandelbrot = nullptr;
  // Warstwa mapy ekranu F8.
  F8Layers* f8 = nullptr;
  // Samoloty i napisy do narysowania na F8 (na tablicy z zadania "samoloty"), nullptr: samo miasto.
  const F8View* f8View = nullptr;
};

}  // namespace tablica
