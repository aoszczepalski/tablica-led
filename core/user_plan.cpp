#include "user_plan.h"

#include "civil_time.h"

namespace tablica {

bool planCodeAllowed(int code) {
  if (code == kPlanCodeNight) return true;
  if (code < 0 || code >= kChoiceEntries) return false;
  const ChoiceEntry& row = choiceEntry(code);
  return row.programmed && !row.timedOnly && row.screen != Screen::kDrawing;  // rysunek poza planem doby
}

bool planValid(const UserPlan& plan) {
  if (!plan.enabled) return true;
  for (int kind = 0; kind < 2; ++kind) {
    const int n = plan.count[kind];
    if (n < 1 || n > kPlanMaxEntries) return false;
    for (int i = 0; i < n; ++i) {
      const PlanEntry& e = plan.entries[kind][i];
      if (e.start >= kPlanSlots) return false;
      if (i > 0 && e.start <= plan.entries[kind][i - 1].start) return false;
      if (!planCodeAllowed(e.code)) return false;
      if ((e.flags & ~kPlanFlagMapWindows) != 0) return false;
      if (e.flags != 0 && e.code != 0) return false;  // okienka mapy tylko przy NOTOWANIACH (wiersz 0)
    }
  }
  return true;
}

Segment planAvailable(const Segment& segment, const Settings& settings, const ChoiceAvailability& avail) {
  if (segment.choice < 0) return segment;
  Segment out = segment;
  if (choiceStatus(segment.choice, settings, avail) != ChoiceStatus::kAvailable) {
    out.screen = Screen::kDay;
    out.choice = -1;
  }
  return out;
}

int planViewBoard(const Segment& segment) {
  return segment.choice >= 0 ? choiceEntry(segment.choice).board : -1;
}

int planViewCalendar(const Segment& segment) {
  return segment.choice >= 0 && choiceEntry(segment.choice).screen == Screen::kCalendar ? choiceEntry(segment.choice).view : -1;
}

PlanMoment planMomentAt(const Settings& settings, int64_t utcMs, const ChoiceAvailability& avail) {
  const Segment segment = planAvailable(segmentAt(utcMs, settings.schedule), settings, avail);
  PlanMoment moment;
  moment.screen = segment.screen;
  moment.row = segment.choice;
  moment.startMs = segment.startMs;
  moment.endMs = segment.endMs;
  return moment;
}

bool planNextChange(const Settings& settings, int64_t nowMs, const ChoiceAvailability& avail, PlanMoment& out) {
  const PlanMoment now = planMomentAt(settings, nowMs, avail);
  int64_t at = now.endMs > nowMs ? now.endMs : nowMs + kMinuteMs;
  const int64_t limit = nowMs + 24 * 60 * kMinuteMs;
  for (int guard = 0; at < limit && guard < 400; ++guard) {
    const PlanMoment next = planMomentAt(settings, at, avail);
    if (next.screen != now.screen || next.row != now.row) {
      out = next;
      return true;
    }
    at = next.endMs > at ? next.endMs : at + kMinuteMs;
  }
  return false;
}

}  // namespace tablica
