#include "world_time.h"

#include "civil_time.h"

namespace tablica {
namespace {

constexpr Transition kNone{1, 1, 0};

constexpr Zone fixed(const char* posix, int minutes) { return {posix, minutes, minutes, kNone, kNone}; }

constexpr Zone unitedStates(const char* posix, int standard) {
  return {posix, standard, standard + 60, {3, 2, 120}, {11, 1, 120}};
}

// Chwila przejścia w UTC. offsetMin to przesunięcie obowiązujące przed zmianą.
int64_t transitionMs(int year, const Transition& t, int offsetMin) {
  const int64_t first = daysFromCivil(year, t.month, 1);
  // 1.01.1970 był czwartkiem: (dzień + 4) % 7 == 0 oznacza niedzielę.
  const int weekdayOfFirst = static_cast<int>((first + 4) % 7);
  const int toWeekday = (t.weekday - weekdayOfFirst + 7) % 7;
  int64_t day = first + toWeekday + (t.week - 1) * 7;
  const int64_t nextMonth = daysFromCivil(t.month == 12 ? year + 1 : year, t.month == 12 ? 1 : t.month + 1, 1);
  while (day >= nextMonth) day -= 7;
  return day * kDayMs + (t.minute - offsetMin) * kMinuteMs;
}

}  // namespace

const City kCities[kCityCount] = {
    {"HON", -157.9, 21.3, fixed("HST10", -600)},
    {"LA", -118.2, 34.1, unitedStates("PST8PDT,M3.2.0,M11.1.0", -480)},
    {"NY", -74, 40.7, unitedStates("EST5EDT,M3.2.0,M11.1.0", -300)},
    {"RIO", -43.2, -22.9, fixed("<-03>3", -180)},
    {"LON", -0.1, 51.5, {"GMT0BST,M3.5.0/1,M10.5.0", 0, 60, {3, 5, 60}, {10, 5, 120}}},
    {"DUB", 55.3, 25.2, fixed("<+04>-4", 240)},
    {"MALE", 73.5, 4.2, fixed("<+05>-5", 300)},
    {"BANG", 100.5, 13.8, fixed("<+07>-7", 420)},
    {"HONG", 114.2, 22.3, fixed("HKT-8", 480)},
    {"SEUL", 127, 37.6, fixed("KST-9", 540)},
    {"TOK", 139.7, 35.7, fixed("JST-9", 540)},
    {"MELB", 145, -37.8, {"AEST-10AEDT,M10.1.0,M4.1.0/3", 600, 660, {10, 1, 120}, {4, 1, 180}}},
    // Dodane 3.12.2026 (decyzja właściciela). Egipt ma od 2023 znów czas letni: od ostatniego piątku kwietnia
    // do ostatniego czwartku października (przejście o północy).
    {"KAP", 18.4, -33.9, fixed("SAST-2", 120)},
    {"M.AL", 34.9, 25.1, {"EET-2EEST,M4.5.5/0,M10.5.4/24", 120, 180, {4, 5, 0, 5}, {10, 5, 24 * 60, 4}}},
    {"AUCK", 174.8, -36.9, {"NZST-12NZDT,M9.5.0,M4.1.0/3", 720, 780, {9, 5, 120}, {4, 1, 180}}},
    {"B.AIR", -58.4, -34.6, fixed("<-03>3", -180)},
    {"MOSK", 37.6, 55.8, fixed("MSK-3", 180)},
    {"DELH", 77.2, 28.6, fixed("IST-5:30", 330)},
};

int utcOffsetMinutes(const Zone& zone, int64_t utcMs) {
  if (zone.summerMin == zone.standardMin) return zone.standardMin;
  int year = 0, month = 0, day = 0;
  civilFromDays(utcMs / kDayMs, year, month, day);
  const int64_t start = transitionMs(year, zone.start, zone.standardMin);
  const int64_t end = transitionMs(year, zone.end, zone.summerMin);
  // Na półkuli południowej lato zaczyna się pod koniec roku i trwa przez Nowy Rok.
  const bool summer = start < end ? utcMs >= start && utcMs < end : utcMs >= start || utcMs < end;
  return summer ? zone.summerMin : zone.standardMin;
}

}  // namespace tablica
