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

// Stan licznika Voyagera 1 (core/screens/solar_screen.cpp, voyagerCounterKm): z której kotwicy liczymy i ile zostało
// z korekty po zmianie kotwicy. Dzięki temu nowy pomiar z dane.json nie cofa licznika i nie robi skoku.
// Nie jest czyszczony przez invalidate(): ciągłość musi przetrwać wczytanie nowych danych.
struct VoyagerCounter {
  bool started = false;
  bool anchored = false;  // true: liczymy z pomiaru (fix*), false: sam model
  int64_t fixTimeMs = 0;
  double fixKm = 0, fixKms = 0;
  double modelAtFix = 0, modelRateAtFix = 0;  // model w chwili pomiaru i jego prędkość (km/s)
  double carryKm = 0;                         // korekta doliczana do wyniku, maleje liniowo do zera
  int64_t carryStartMs = 0;
  double carryDurationS = 0;
  int64_t lastMs = 0;  // ostatnia chwila i pokazana wartość (strażnik monotoniczności)
  double lastKm = 0;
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
  // Mapa na następną minutę składana z wyprzedzeniem po kilka wierszy w wolnych chwilach klatek (prewarmMap), żeby wejście
  // na ekran albo zmiana minuty nie liczyły 8192 diod naraz (11.12.2026: pierwsza klatka mapy 719 ms).
  FrameBuffer mapNext;
  int64_t mapNextMinute = kEmpty;   // minuta, dla której mapNext jest gotowa w całości
  int64_t mapBuildMinute = kEmpty;  // minuta w składaniu
  int mapBuildRow = 0;
  int mapFullBuilds = 0;            // ile razy mapa poszła w całości w jednej klatce (test: po przygotowaniu nie rośnie)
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
  VoyagerCounter voyager;
};

}  // namespace tablica
