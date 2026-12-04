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

// Postęp składania ekranu nieba (core/screens/sky_screen.cpp): całość liczy ok. tysiąca wywołań sunAltitude, a ESP32 liczy
// double programowo (ok. 1 s), więc na tablicy ekran składa się etapami, po kilkadziesiąt kroków w klatce.
struct SkyBuild {
  int64_t minute = INT64_MIN;  // pełna minuta, którą składamy; INT64_MIN: nic nie jest składane
  int stage = 0;
  int m = 0;  // postęp pętli etapu (minuty)
  int to = 0;
  double previous = 0;
  int begin = 0, end = 0;
  int runStart = 0, bestStart = 0, bestEnd = 0;
  int64_t rise = 0, set = 0;
  int labelX = 0;
  double moonIllumination = 0;
};

struct RenderCache {
  static constexpr int64_t kEmpty = INT64_MIN;

  void invalidate() {
    mapMinute = skyMinute = solarEvening = issTrailKey = kEmpty;
    skyBuild.minute = kEmpty;  // składanie nieba zaczyna się od nowa; skyValid zostaje, stary obraz widać do końca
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
  FrameBuffer skyNext;  // obraz nieba w trakcie składania
  SkyBuild skyBuild;
  bool skyValid = false;  // sky ma kompletny obraz (stary też się nadaje do pokazania w trakcie składania nowego)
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
