#include "scheduler.h"

#include "civil_time.h"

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

}  // namespace

Segment segmentAt(int64_t utcMs, const Schedule& p) {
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
