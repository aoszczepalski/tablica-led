#include "scheduler.h"

#include <initializer_list>

#include "civil_time.h"
#include "screen_choice.h"

namespace tablica {
namespace {

int64_t smaller(int64_t a, int64_t b) { return a < b ? a : b; }

// Dzień: ekran dzienny, a co mapEveryMin minut (od północy) mapa na mapDayMin.
// W sezonie świątecznym w tych okienkach jest ekran F5 (noc bez zmian).
Segment daytime(int64_t utcMs, int64_t midnightMs, int minuteOfDay, bool holidays, const Schedule& p) {
  const auto at = [midnightMs](int minute) { return midnightMs + minute * kMinuteMs; };
  if (p.mapEveryMin <= 0 || p.mapDayMin <= 0) {
    return {Screen::kDay, false, at(p.dayStartMin), at(p.nightStartMin)};
  }
  const int slot = minuteOfDay / p.mapEveryMin * p.mapEveryMin;
  const int64_t slotEnd = smaller(at(slot + p.mapEveryMin), at(p.nightStartMin));
  // Gdy dzień zaczyna się w środku przedziału, mapa czeka do następnego.
  if (slot < p.dayStartMin) return {Screen::kDay, false, at(p.dayStartMin), slotEnd};
  const int64_t mapEnd = smaller(at(slot + p.mapDayMin), at(p.nightStartMin));
  if (utcMs < mapEnd) return {holidays ? Screen::kXmas : Screen::kMap, false, at(slot), mapEnd};
  return {Screen::kDay, false, mapEnd, slotEnd};
}

// Noc: najpierw sam Księżyc, potem cykl. Liczona od rzeczywiście upływającego czasu,
// więc zmiana czasu w środku nocy nie urywa ani nie powtarza ekranów.
Segment nighttime(int64_t utcMs, int64_t nightStartMs, int64_t nightEndMs, const Schedule& p) {
  const int64_t introEnd = nightStartMs + p.skyIntroMin * kMinuteMs;
  if (utcMs < introEnd) return {Screen::kSky, true, nightStartMs, smaller(introEnd, nightEndMs)};

  struct Part {
    Screen screen;
    int minutes;
  };
  const Part parts[] = {{Screen::kSolar, p.solarMin},
                        {Screen::kMap, p.mapNightMin},
                        {Screen::kSky, p.skyMin},
                        {Screen::kMap, p.mapNightMin}};
  int64_t cycle = 0;
  for (const Part& part : parts) cycle += part.minutes * kMinuteMs;
  if (cycle == 0) return {Screen::kSky, true, introEnd, nightEndMs};

  int64_t partStart = introEnd + (utcMs - introEnd) / cycle * cycle;
  for (const Part& part : parts) {
    const int64_t partEnd = partStart + part.minutes * kMinuteMs;
    if (utcMs < partEnd) return {part.screen, true, partStart, smaller(partEnd, nightEndMs)};
    partStart = partEnd;
  }
  return {Screen::kSky, true, introEnd, nightEndMs};  // nieosiągalne: części sumują się do cyklu
}

// Plan własny (UserPlan). Granice przedziałów to chwile (fromWarsaw) dla doby kalendarzowej, a przedział wyszukuje się po
// chwili, nie po godzinie na zegarze: przy zmianie czasu plan nie ma dziur ani powtórzeń (wiosną granica w nieistniejącej
// godzinie przesuwa się o godzinę, jesienią w powtórzonej godzinie liczy się pierwsze wystąpienie).
int64_t planBoundary(int year, int month, int day, int slot) {
  return fromWarsaw(year, month, day, slot / 4, slot % 4 * kPlanSlotMin);
}

Segment userSegment(int64_t utcMs, const Schedule& p) {
  const UserPlan& u = p.plan;
  const LocalTime t = toWarsaw(utcMs);
  const int kind = t.weekday >= 5 ? 1 : 0;
  const int n = u.count[kind];
  const PlanEntry* entries = u.entries[kind];
  const int64_t midnight = planBoundary(t.year, t.month, t.day, 0);
  const int64_t nextMidnight = planBoundary(t.year, t.month, t.day + 1, 0);
  int64_t bound[kPlanMaxEntries + 1];
  for (int i = 0; i < n; ++i) bound[i] = planBoundary(t.year, t.month, t.day, entries[i].start);
  bound[n] = nextMidnight;

  int which = n - 1;
  int64_t start = midnight;
  int64_t end = bound[0];
  // Początek przedziału liczony od wczoraj, gdy bieżący kawałek jest ciągiem przedziału z poprzedniej doby.
  int64_t origin = planBoundary(t.year, t.month, t.day - 1, entries[n - 1].start);
  if (utcMs >= bound[0]) {
    for (int i = n - 1; i >= 0; --i) {
      if (utcMs >= bound[i]) {
        which = i;
        break;
      }
    }
    start = bound[which];
    end = bound[which + 1];
    origin = start;
  }
  if (end < start) end = start;  // zabezpieczenie: granice rosną, a zmiana czasu może je tylko zrównać

  const PlanEntry& entry = entries[which];
  Segment segment{Screen::kDay, false, start, end};
  if (entry.code == kPlanCodeNight) {
    segment = nighttime(utcMs, origin, end, p);
    if (segment.startMs < start) segment.startMs = start;
  } else if (entry.code < kChoiceEntries) {
    const ChoiceEntry& row = choiceEntry(entry.code);
    const bool season = isHolidaySeason(t.month, t.day);
    if (!row.programmed || row.timedOnly) {
      segment.screen = Screen::kDay;  // F8, Rysowanie: nie wchodzą do planu (sanitized odrzuca taki plan, to zabezpieczenie)
    } else if (row.screen == Screen::kXmas && !season) {
      segment.screen = Screen::kDay;  // F5 poza sezonem: Notowania
    } else if (row.group == ChoiceGroup::kQuotes) {
      if ((entry.flags & kPlanFlagMapWindows) != 0) {
        // Okienka o :00 i :30 (offset strefy to pełne godziny, więc pasują do doby UTC). Okienko liczy się, gdy zaczyna
        // się wewnątrz przedziału; przedział zaczęty w środku półgodziny czeka na następne.
        const int64_t half = 30 * kMinuteMs;
        const int64_t slotStart = utcMs - utcMs % half;
        const int64_t windowEnd = slotStart + 2 * kMinuteMs;
        const int64_t slotEnd = slotStart + half;
        if (slotStart >= start && utcMs < windowEnd) {
          segment = {(season && u.holidayF5) ? Screen::kXmas : Screen::kMap, false, slotStart, smaller(windowEnd, end)};
        } else if (slotStart >= start) {
          segment = {Screen::kDay, false, windowEnd, smaller(slotEnd, end)};
        } else {
          segment = {Screen::kDay, false, start, smaller(slotEnd, end)};
        }
      }
    } else {
      segment.screen = row.screen;
      if (row.need != ChoiceNeed::kNothing) segment.choice = entry.code;
    }
  }
  // Jasność dzienna i nocna zmienia się o godzinach dnia i nocy (jak w planie wbudowanym), więc odcinki tną się też na nich.
  const int64_t dayStartAt = fromWarsaw(t.year, t.month, t.day, p.dayStartMin / 60, p.dayStartMin % 60);
  const int64_t nightStartAt = fromWarsaw(t.year, t.month, t.day, p.nightStartMin / 60, p.nightStartMin % 60);
  for (const int64_t cut : {dayStartAt, nightStartAt}) {
    if (cut > segment.startMs && cut <= utcMs) segment.startMs = cut;
    if (cut > utcMs && cut < segment.endMs) segment.endMs = cut;
  }
  segment.night = !(utcMs >= dayStartAt && utcMs < nightStartAt);
  return segment;
}

}  // namespace

Segment segmentAt(int64_t utcMs, const Schedule& p) {
  if (p.plan.enabled && !p.onlyMandelbrot) {
    const int kind = toWarsaw(utcMs).weekday >= 5 ? 1 : 0;
    if (p.plan.count[kind] >= 1 && p.plan.count[kind] <= kPlanMaxEntries) return userSegment(utcMs, p);
  }
  const LocalTime t = toWarsaw(utcMs);
  const int minuteOfDay = t.hour * 60 + t.minute;
  if (minuteOfDay >= p.dayStartMin && minuteOfDay < p.nightStartMin) {
    // Północ czasu lokalnego wyrażona przy bieżącym przesunięciu strefy.
    const int64_t midnight = utcMsFromCivil(t.year, t.month, t.day) - t.offsetMinutes * kMinuteMs;
    if (p.onlyMandelbrot) {  // jeden odcinek na cały dzień: zoom nie zaczyna się od nowa co chwilę
      return {Screen::kMandelbrot, false, midnight + p.dayStartMin * kMinuteMs, midnight + p.nightStartMin * kMinuteMs};
    }
    if (p.onlyQuotes) return {Screen::kDay, false, midnight + p.dayStartMin * kMinuteMs, midnight + p.nightStartMin * kMinuteMs};
    return daytime(utcMs, midnight, minuteOfDay, isHolidaySeason(t.month, t.day), p);
  }
  // Przed świtem noc zaczęła się poprzedniego dnia.
  const int evening = t.day - (minuteOfDay < p.dayStartMin ? 1 : 0);
  const int64_t start = fromWarsaw(t.year, t.month, evening, p.nightStartMin / 60, p.nightStartMin % 60);
  const int64_t end = fromWarsaw(t.year, t.month, evening + 1, p.dayStartMin / 60, p.dayStartMin % 60);
  if (p.onlyMandelbrot) return {Screen::kMandelbrot, true, start, end};
  if (p.onlyQuotes) return {Screen::kDay, true, start, end};
  return nighttime(utcMs, start, end, p);
}

int daySegments(int year, int month, int day, const Schedule& schedule, Segment* out, int maxCount) {
  const int64_t from = fromWarsaw(year, month, day, 0, 0);
  const int64_t to = fromWarsaw(year, month, day + 1, 0, 0);
  int count = 0;
  for (int64_t t = from; t < to && count < maxCount;) {
    Segment s = segmentAt(t, schedule);
    const int64_t next = s.endMs > t ? s.endMs : t + kMinuteMs;
    if (s.startMs < from) s.startMs = from;
    s.endMs = smaller(next, to);
    out[count++] = s;
    t = next;
  }
  return count;
}

double brightnessAt(const Segment& segment, int64_t utcMs, const Settings& settings) {
  const double base = segment.night ? settings.brightnessNight : settings.brightnessDay;
  if (settings.fadeMs <= 0) return base;
  const int64_t edge = smaller(utcMs - segment.startMs, segment.endMs - utcMs);
  if (edge >= settings.fadeMs) return base;
  return edge <= 0 ? 0.0 : base * static_cast<double>(edge) / settings.fadeMs;
}

}  // namespace tablica
