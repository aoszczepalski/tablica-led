#include "custom_content.h"

#include <cstring>
#include <string_view>

#include "civil_time.h"

namespace tablica {
namespace {

// Długość napisu w tablicy o rozmiarze size; size, gdy brak zera.
size_t boundedLength(const char* text, size_t size) {
  size_t n = 0;
  while (n < size && text[n] != '\0') ++n;
  return n;
}

}  // namespace

Rgb customColor(int index) {
  switch (index) {
    case 1: return color::kWhite;
    case 2: return color::kBlue;
    case 3: return color::kYellow;
    default: return color::kAmber;
  }
}

int32_t warsawDay(int64_t nowMs) {
  const LocalTime t = toWarsaw(nowMs);
  return static_cast<int32_t>(daysFromCivil(t.year, t.month, t.day));
}

bool countdownActive(const Countdown& countdown, int64_t nowMs, int& days) {
  days = 0;
  if (countdown.name[0] == '\0') return false;
  const int64_t left = static_cast<int64_t>(countdown.day) - warsawDay(nowMs);
  if (left < 0 || left > kCountdownMaxDays) return false;
  days = static_cast<int>(left);
  return true;
}

int activeCountdowns(const CustomContent& content, int64_t nowMs, int* slots) {
  int count = 0;
  for (int i = 0; i < kCountdownSlots; ++i) {
    int days = 0;
    if (countdownActive(content.countdowns[i], nowMs, days)) slots[count++] = i;
  }
  return count;
}

int customPages(const CustomContent& content, int64_t nowMs) {
  int slots[kCountdownSlots] = {};
  return (content.text.text[0] != '\0' ? 1 : 0) + activeCountdowns(content, nowMs, slots);
}

bool dayFromYmd(int64_t ymd, int32_t& day) {
  if (ymd < 20000101 || ymd > 21491231) return false;
  const int year = static_cast<int>(ymd / 10000);
  const int month = static_cast<int>(ymd / 100 % 100);
  const int dayOfMonth = static_cast<int>(ymd % 100);
  if (month < 1 || month > 12 || dayOfMonth < 1 || dayOfMonth > 31) return false;
  const int64_t days = daysFromCivil(year, month, dayOfMonth);
  int y = 0, m = 0, d = 0;
  civilFromDays(days, y, m, d);
  if (y != year || m != month || d != dayOfMonth) return false;  // np. 31 kwietnia
  day = static_cast<int32_t>(days);
  return true;
}

int64_t ymdFromDay(int32_t day) {
  int y = 0, m = 0, d = 0;
  civilFromDays(day, y, m, d);
  return static_cast<int64_t>(y) * 10000 + m * 100 + d;
}

bool customTextValid(const CustomText& text) {
  const size_t n = boundedLength(text.text, sizeof text.text);
  return n < sizeof text.text && text.color < kCustomColors && isNormalizedText(std::string_view(text.text, n), kCustomTextMax);
}

bool countdownValid(const Countdown& countdown) {
  const size_t n = boundedLength(countdown.name, sizeof countdown.name);
  if (n >= sizeof countdown.name || countdown.color >= kCustomColors) return false;
  if (n == 0) return true;
  int32_t back = 0;
  return isNormalizedText(std::string_view(countdown.name, n), kCountdownNameMax) && dayFromYmd(ymdFromDay(countdown.day), back);
}

}  // namespace tablica
