#pragma once
// Miasta z ramki zegarów na mapie i ich czas lokalny z regułami czasu letniego.
#include <cstdint>

namespace tablica {

// Chwila przejścia: n-ta niedziela miesiąca (5 = ostatnia) o podanej minucie czasu lokalnego.
struct Transition {
  int month;
  int week;
  int minute;
};

struct Zone {
  const char* posix;  // ten sam opis w zapisie POSIX TZ
  int standardMin;    // przesunięcie od UTC zimą
  int summerMin;      // latem; gdy równe standardMin, czasu letniego nie ma
  Transition start;   // początek czasu letniego (w czasie zimowym)
  Transition end;     // koniec (w czasie letnim)
};

struct City {
  const char* name;
  double lon, lat;
  Zone zone;
};

constexpr int kCityCount = 12;
// Od zachodu na wschód.
extern const City kCities[kCityCount];

int utcOffsetMinutes(const Zone& zone, int64_t utcMs);

}  // namespace tablica
