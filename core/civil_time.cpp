#include "civil_time.h"

namespace tablica {
namespace {

int64_t floorDiv(int64_t a, int64_t b) { return a / b - ((a % b != 0 && (a < 0) != (b < 0)) ? 1 : 0); }
int64_t floorMod(int64_t a, int64_t b) { return a - floorDiv(a, b) * b; }

// 0 = poniedziałek. 1.01.1970 był czwartkiem.
int weekdayFromDays(int64_t days) { return static_cast<int>(floorMod(days + 3, 7)); }

// Ostatnia niedziela miesiąca o 01:00 UTC (marzec i październik mają po 31 dni).
int64_t lastSundayChange(int year, int month) {
  const int64_t last = daysFromCivil(year, month, 31);
  const int back = (weekdayFromDays(last) + 1) % 7;
  return (last - back) * kDayMs + 60 * kMinuteMs;
}

}  // namespace

// Algorytmy H. Hinnanta (domena publiczna).
int64_t daysFromCivil(int year, int month, int day) {
  const int64_t y = static_cast<int64_t>(year) - (month <= 2 ? 1 : 0);
  const int64_t era = floorDiv(y, 400);
  const int64_t yoe = y - era * 400;
  const int64_t doy = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
  const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

void civilFromDays(int64_t days, int& year, int& month, int& day) {
  const int64_t z = days + 719468;
  const int64_t era = floorDiv(z, 146097);
  const int64_t doe = z - era * 146097;
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  year = static_cast<int>(yoe + era * 400 + (month <= 2 ? 1 : 0));
}

int64_t utcMsFromCivil(int year, int month, int day, int hour, int minute, int second) {
  return daysFromCivil(year, month, day) * kDayMs +
         ((static_cast<int64_t>(hour) * 60 + minute) * 60 + second) * 1000;
}

int warsawOffsetMinutes(int64_t utcMs) {
  int year = 0, month = 0, day = 0;
  civilFromDays(floorDiv(utcMs, kDayMs), year, month, day);
  const bool summer = utcMs >= lastSundayChange(year, 3) && utcMs < lastSundayChange(year, 10);
  return summer ? 120 : 60;
}

LocalTime toWarsaw(int64_t utcMs) {
  LocalTime t{};
  t.offsetMinutes = warsawOffsetMinutes(utcMs);
  const int64_t local = utcMs + t.offsetMinutes * kMinuteMs;
  const int64_t days = floorDiv(local, kDayMs);
  const int seconds = static_cast<int>(floorMod(local, kDayMs) / 1000);
  civilFromDays(days, t.year, t.month, t.day);
  t.hour = seconds / 3600;
  t.minute = seconds / 60 % 60;
  t.second = seconds % 60;
  t.weekday = weekdayFromDays(days);
  t.dayOfYear = static_cast<int>(days - daysFromCivil(t.year, 1, 1)) + 1;
  return t;
}

int64_t fromWarsaw(int year, int month, int day, int hour, int minute) {
  const int64_t wall = utcMsFromCivil(year, month, day, hour, minute);
  const int64_t asSummer = wall - 120 * kMinuteMs;
  if (warsawOffsetMinutes(asSummer) == 120) return asSummer;
  return wall - 60 * kMinuteMs;
}

int64_t weekdaysAfter(int64_t from, int64_t to) {
  if (to <= from) return 0;
  const int64_t span = to - from;
  int64_t count = span / 7 * 5;  // w każdym pełnym tygodniu pięć dni roboczych
  for (int64_t day = to - span % 7 + 1; day <= to; ++day) {
    // 1.01.1970 to czwartek; 0 = poniedziałek.
    const int64_t weekday = ((day + 3) % 7 + 7) % 7;
    count += weekday < 5 ? 1 : 0;
  }
  return count;
}

}  // namespace tablica
