#pragma once
// Plan doby: co pokazać o danej chwili i z jaką jasnością.
#include <cstdint>

#include "settings.h"

namespace tablica {

enum class Screen : uint8_t {
  kDay = 0,    // ekran dzienny
  kMap = 1,    // mapa świata
  kSky = 2,    // Księżyc i niebo
  kSolar = 3,  // Układ Słoneczny
  kTest = 4,   // wzornik diod (poza planem)
};
constexpr int kScreenCount = 5;

// Nieprzerwany pokaz jednego ekranu: startMs <= t < endMs (UTC).
struct Segment {
  Screen screen;
  bool night;  // jasność nocna
  int64_t startMs;
  int64_t endMs;
};

// Odcinek planu obejmujący chwilę utcMs. `schedule` musi być po sanitized().
Segment segmentAt(int64_t utcMs, const Schedule& schedule);

// Kolejne odcinki doby warszawskiej, przycięte do jej granic. Zwraca ich liczbę (najwyżej maxCount).
int daySegments(int year, int month, int day, const Schedule& schedule, Segment* out, int maxCount);

// Jasność w procentach w chwili utcMs należącej do odcinka, z wygaszeniem na jego brzegach.
double brightnessAt(const Segment& segment, int64_t utcMs, const Settings& settings);

}  // namespace tablica
