#pragma once
// Miasta z ramki zegarów na mapie i ich czas lokalny z regułami czasu letniego.
#include <cstdint>

namespace tablica {

// Chwila przejścia: n-ty dzień tygodnia miesiąca (5 = ostatni) o podanej minucie czasu lokalnego.
// weekday: 0 niedziela, 1 poniedziałek ... 6 sobota (Egipt: ostatni piątek kwietnia i ostatni czwartek października).
struct Transition {
  int month;
  int week;
  int minute;
  int weekday = 0;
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

constexpr int kCityCount = 18;
// Kolejność dowolna (zegary na mapie sortują się po czasie lokalnym); numery używa tests/gen/czas.js.
extern const City kCities[kCityCount];

int utcOffsetMinutes(const Zone& zone, int64_t utcMs);

}  // namespace tablica
