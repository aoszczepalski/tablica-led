#include "market_clock.h"

#include "civil_time.h"

namespace tablica {
namespace {
bool contains(const Interval& i, int64_t t) { return t >= i.startMs && t < i.endMs; }
}  // namespace

GpwPhase gpwPhaseAt(const BoardData& data, int64_t nowMs) {
  for (const PhaseSpan& span : data.gpwPhases) {
    if (contains(span.time, nowMs)) return span.phase;
  }
  return GpwPhase::kClosed;
}

bool gpwSessionDay(const BoardData& data, int64_t nowMs) {
  const LocalTime now = toWarsaw(nowMs);
  for (const PhaseSpan& span : data.gpwPhases) {
    const LocalTime start = toWarsaw(span.time.startMs);
    if (start.year == now.year && start.month == now.month && start.day == now.day) return true;
  }
  return false;
}

bool gpwBlockTradesOpen(const BoardData& data, int64_t nowMs, bool fx) {
  if (!data.loaded || !gpwSessionDay(data, nowMs)) return false;
  const LocalTime t = toWarsaw(nowMs);
  const int minute = t.hour * 60 + t.minute;
  return fx ? minute >= kBlockTradesFxStartMin && minute < kBlockTradesFxEndMin
            : minute >= kBlockTradesStartMin && minute < kBlockTradesEndMin;
}

MarketState marketStateAt(const CountryData* country, int64_t nowMs) {
  if (country == nullptr || !country->hasCalendar) return MarketState::kUnknown;
  for (const Interval& session : country->sessions) {
    if (contains(session, nowMs)) return MarketState::kOpen;
  }
  return MarketState::kClosed;
}

}  // namespace tablica
