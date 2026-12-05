#include "licznik_pobran.h"

#include "civil_time.h"

namespace tablica {
namespace fw {

int64_t FetchCounter::dayKeyOf(int64_t nowMs) {
  if (nowMs < 0) return -1;
  const LocalTime t = toWarsaw(nowMs);
  return daysFromCivil(t.year, t.month, t.day);
}

void FetchCounter::roll(int64_t dayKey) {
  if (dayKey < 0 || dayKey == day_) return;
  if (day_ < 0) {  // pierwszy znany dzień: wcześniejsze zapisy (bez zegara) zostają w bieżącej dobie
    day_ = dayKey;
    return;
  }
  yesterday_ = dayKey == day_ + 1 ? today_ : FetchDayTotals();
  today_ = FetchDayTotals();
  day_ = dayKey;
}

void FetchCounter::record(FetchOutcome outcome, int64_t nowMs) {
  roll(dayKeyOf(nowMs));
  if (outcome == FetchOutcome::kNewData) ++today_.ok;
  else if (outcome == FetchOutcome::kNotModified) ++today_.notModified;
  else ++today_.errors;
}

FetchDayTotals FetchCounter::today(int64_t nowMs) const {
  FetchCounter copy = *this;
  copy.roll(dayKeyOf(nowMs));
  return copy.today_;
}

FetchDayTotals FetchCounter::yesterday(int64_t nowMs) const {
  FetchCounter copy = *this;
  copy.roll(dayKeyOf(nowMs));
  return copy.yesterday_;
}

}  // namespace fw
}  // namespace tablica
