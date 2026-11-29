#pragma once
// Kalendarz i czas warszawski liczone z UTC, bez bibliotek systemowych: tak samo na tablicy,
// w symulatorze i w testach. Czas letni według reguł UE (obowiązują od 1996).
#include <cstdint>

namespace tablica {

constexpr int64_t kMinuteMs = 60 * 1000;
constexpr int64_t kDayMs = 24 * 60 * kMinuteMs;

struct LocalTime {
  int year, month, day;  // miesiąc i dzień od 1
  int hour, minute, second;
  int weekday;        // 0 = poniedziałek
  int dayOfYear;      // 1 = 1 stycznia
  int offsetMinutes;  // 60 zimą, 120 latem
};

// Dni od 1.01.1970. Dzień spoza miesiąca przechodzi na sąsiedni (32 stycznia to 1 lutego).
int64_t daysFromCivil(int year, int month, int day);
void civilFromDays(int64_t days, int& year, int& month, int& day);

// Ile dni od poniedziałku do piątku leży po dniu `from` aż do dnia `to` włącznie (dni od 1.01.1970).
// Świąt nie zna. 0, gdy `to` nie jest późniejszy.
int64_t weekdaysAfter(int64_t from, int64_t to);

int64_t utcMsFromCivil(int year, int month, int day, int hour = 0, int minute = 0, int second = 0);

int warsawOffsetMinutes(int64_t utcMs);
LocalTime toWarsaw(int64_t utcMs);

// Czas warszawski na UTC. Godzina powtórzona jesienią: pierwsze wystąpienie (czas letni).
// Godzina nieistniejąca wiosną: liczona jak w czasie zimowym (02:30 daje 03:30 czasu letniego).
int64_t fromWarsaw(int year, int month, int day, int hour, int minute);

}  // namespace tablica
