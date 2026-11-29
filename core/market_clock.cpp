#include "market_clock.h"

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

MarketState marketStateAt(const CountryData* country, int64_t nowMs) {
  if (country == nullptr || !country->hasCalendar) return MarketState::kUnknown;
  for (const Interval& session : country->sessions) {
    if (contains(session, nowMs)) return MarketState::kOpen;
  }
  return MarketState::kClosed;
}

}  // namespace tablica
