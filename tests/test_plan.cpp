// Plan doby według docs/01_ekrany.md.
#include <cstdio>

#include "civil_time.h"
#include "scheduler.h"
#include "testing.h"

using namespace tablica;

namespace {

const Schedule kDefault;

int64_t at(int day, int hour, int minute, int second = 0) {
  return fromWarsaw(2026, 12, day, hour, minute) + second * 1000;
}

// Ekran, początek i koniec odcinka w chwili podanej czasem warszawskim 1-2.12.2026.
bool is(int64_t t, Screen screen, int64_t start, int64_t end) {
  const Segment s = segmentAt(t, kDefault);
  const bool ok = s.screen == screen && s.startMs == start && s.endMs == end;
  if (!ok) {
    const LocalTime a = toWarsaw(s.startMs), b = toWarsaw(s.endMs);
    std::printf("  dostalem ekran %d %02d:%02d-%02d:%02d\n", static_cast<int>(s.screen), a.hour, a.minute, b.hour,
                b.minute);
  }
  return ok;
}

// Każda chwila należy do odcinka, a odcinek jest ten sam na całej swojej długości.
void checkRange(int64_t from, int64_t to, int64_t step, const Schedule& p) {
  for (int64_t t = from; t < to; t += step) {
    const Segment s = segmentAt(t, p);
    if (!CHECK(s.startMs <= t && t < s.endMs)) return;
    const Segment first = segmentAt(s.startMs, p), last = segmentAt(s.endMs - 1, p);
    if (!CHECK(first.screen == s.screen && first.startMs == s.startMs && first.endMs == s.endMs)) return;
    if (!CHECK(last.screen == s.screen && last.startMs == s.startMs && last.endMs == s.endMs)) return;
  }
}

}  // namespace

TEST(dzien_z_mapa_co_pol_godziny) {
  // Grudzień: w okienkach mapy jest ekran świąteczny.
  CHECK(is(at(1, 7, 0), Screen::kXmas, at(1, 7, 0), at(1, 7, 2)));
  CHECK(is(at(1, 7, 1, 59), Screen::kXmas, at(1, 7, 0), at(1, 7, 2)));
  CHECK(is(at(1, 7, 2), Screen::kDay, at(1, 7, 2), at(1, 7, 30)));
  CHECK(is(at(1, 15, 30, 5), Screen::kXmas, at(1, 15, 30), at(1, 15, 32)));
  CHECK(is(at(1, 15, 42), Screen::kDay, at(1, 15, 32), at(1, 16, 0)));
  CHECK(is(at(1, 21, 59, 59), Screen::kDay, at(1, 21, 32), at(1, 22, 0)));
  CHECK(!segmentAt(at(1, 21, 59), kDefault).night);
}

TEST(sezon_swiateczny_od_1_12_do_6_01) {
  const auto shown = [](int year, int month, int day, int hour, int minute) {
    return segmentAt(fromWarsaw(year, month, day, hour, minute), kDefault).screen;
  };
  CHECK(shown(2026, 11, 30, 21, 30) == Screen::kMap);
  CHECK(shown(2026, 12, 1, 7, 0) == Screen::kXmas);
  CHECK(shown(2026, 12, 24, 12, 31) == Screen::kXmas);
  CHECK(shown(2026, 12, 31, 21, 30) == Screen::kXmas);
  CHECK(shown(2027, 1, 1, 7, 1) == Screen::kXmas);
  CHECK(shown(2027, 1, 6, 21, 31) == Screen::kXmas);
  CHECK(shown(2027, 1, 7, 7, 0) == Screen::kMap);
  CHECK(shown(2027, 7, 15, 12, 0) == Screen::kMap);
  // Poza okienkami ekran dzienny, a w nocy bez F5 (cykl nocny bez zmian).
  CHECK(shown(2026, 12, 24, 12, 32) == Screen::kDay);
  CHECK(shown(2026, 12, 24, 22, 35) == Screen::kMap);
  CHECK(shown(2027, 1, 6, 6, 59) != Screen::kXmas);
  Segment night[256];
  const int n = daySegments(2026, 12, 24, kDefault, night, 256);
  for (int i = 0; i < n; ++i) CHECK(!(night[i].night && night[i].screen == Screen::kXmas));
}

TEST(przelacznik_tylko_mandelbrot) {
  Settings s;
  s.schedule.onlyMandelbrot = true;
  const Schedule p = sanitized(s).schedule;
  // Jeden odcinek na cały dzień i jeden na noc, żeby zoom nie zaczynał się od nowa co chwilę.
  const Segment day = segmentAt(fromWarsaw(2026, 12, 24, 12, 0), p);
  CHECK(day.screen == Screen::kMandelbrot && !day.night);
  CHECK(day.startMs == fromWarsaw(2026, 12, 24, 7, 0) && day.endMs == fromWarsaw(2026, 12, 24, 22, 0));
  const Segment night = segmentAt(fromWarsaw(2026, 12, 25, 3, 0), p);
  CHECK(night.screen == Screen::kMandelbrot && night.night);
  CHECK(night.startMs == fromWarsaw(2026, 12, 24, 22, 0) && night.endMs == fromWarsaw(2026, 12, 25, 7, 0));
  checkRange(fromWarsaw(2026, 12, 1, 0, 0), fromWarsaw(2026, 12, 3, 0, 0), 31000, p);
  // Bez przełącznika Mandelbrot jest poza planem.
  Segment all[256];
  const int n = daySegments(2026, 12, 24, kDefault, all, 256);
  for (int i = 0; i < n; ++i) CHECK(all[i].screen != Screen::kMandelbrot);
}

TEST(przelacznik_tylko_notowania) {
  Settings s;
  s.schedule.onlyQuotes = true;
  const Schedule p = sanitized(s).schedule;
  const Segment day = segmentAt(fromWarsaw(2026, 12, 24, 12, 0), p);  // także w sezonie świątecznym: bez F5 i mapy o :00
  CHECK(day.screen == Screen::kDay && !day.night);
  CHECK(day.startMs == fromWarsaw(2026, 12, 24, 7, 0) && day.endMs == fromWarsaw(2026, 12, 24, 22, 0));
  const Segment night = segmentAt(fromWarsaw(2026, 12, 25, 3, 0), p);  // w nocy Notowania, jasność nocna
  CHECK(night.screen == Screen::kDay && night.night);
  CHECK(night.startMs == fromWarsaw(2026, 12, 24, 22, 0) && night.endMs == fromWarsaw(2026, 12, 25, 7, 0));
  CHECK(brightnessAt(night, fromWarsaw(2026, 12, 25, 3, 0), s) == s.brightnessNight);
  checkRange(fromWarsaw(2026, 12, 1, 0, 0), fromWarsaw(2026, 12, 3, 0, 0), 31000, p);
  s.schedule.onlyMandelbrot = true;  // Mandelbrot ma pierwszeństwo
  CHECK(segmentAt(fromWarsaw(2026, 12, 24, 12, 0), sanitized(s).schedule).screen == Screen::kMandelbrot);
}

TEST(noc_wstep_i_cykl) {
  CHECK(is(at(1, 22, 0), Screen::kSky, at(1, 22, 0), at(1, 22, 30)));
  CHECK(is(at(1, 22, 30), Screen::kSolar, at(1, 22, 30), at(1, 22, 35)));
  CHECK(is(at(1, 22, 35), Screen::kMap, at(1, 22, 35), at(1, 22, 50)));
  CHECK(is(at(1, 22, 50), Screen::kSky, at(1, 22, 50), at(1, 22, 55)));
  CHECK(is(at(1, 22, 55), Screen::kMap, at(1, 22, 55), at(1, 23, 10)));
  CHECK(is(at(1, 23, 10), Screen::kSolar, at(1, 23, 10), at(1, 23, 15)));
  // Po północy cykl biegnie dalej od 22:30 poprzedniego dnia; o 7:00 się urywa.
  CHECK(is(at(2, 0, 30), Screen::kSolar, at(2, 0, 30), at(2, 0, 35)));
  CHECK(is(at(2, 6, 59, 59), Screen::kMap, at(2, 6, 55), at(2, 7, 0)));  // mapa urwana po 5 z 15 minut
  CHECK(is(at(2, 7, 0), Screen::kXmas, at(2, 7, 0), at(2, 7, 2)));
  CHECK(segmentAt(at(2, 3, 0), kDefault).night);
}

TEST(plan_spojny_przez_dwa_lata) {
  checkRange(fromWarsaw(2026, 12, 1, 0, 0), fromWarsaw(2028, 12, 1, 0, 0), 7 * kMinuteMs + 11000, kDefault);
}

TEST(noce_ze_zmiana_czasu) {
  // Noc wiosenna trwa 8 godzin, jesienna 10; odcinki nadal stykają się bez dziur.
  checkRange(fromWarsaw(2027, 3, 27, 21, 0), fromWarsaw(2027, 3, 28, 9, 0), 13000, kDefault);
  checkRange(fromWarsaw(2027, 10, 30, 21, 0), fromWarsaw(2027, 10, 31, 9, 0), 13000, kDefault);
  int64_t t = fromWarsaw(2027, 10, 30, 22, 30);
  const int64_t end = fromWarsaw(2027, 10, 31, 7, 0);
  CHECK(end - t == 9 * 60 * kMinuteMs + 30 * kMinuteMs);
  while (t < end) {
    const Segment s = segmentAt(t, kDefault);
    if (!CHECK(s.startMs == t && s.night)) break;
    t = s.endMs;
  }
}

TEST(doba_pokryta_bez_dziur) {
  static Segment out[512];
  const int dates[][3] = {{2026, 12, 1}, {2027, 3, 28}, {2027, 10, 31}, {2026, 12, 31}};
  for (const auto& d : dates) {
    const int n = daySegments(d[0], d[1], d[2], kDefault, out, 512);
    CHECK(n > 60 && n < 200);
    CHECK(out[0].startMs == fromWarsaw(d[0], d[1], d[2], 0, 0));
    CHECK(out[n - 1].endMs == fromWarsaw(d[0], d[1], d[2] + 1, 0, 0));
    for (int i = 0; i < n; ++i) {
      CHECK(out[i].endMs > out[i].startMs);
      if (i > 0) CHECK(out[i].startMs == out[i - 1].endMs);
    }
  }
  CHECK(daySegments(2026, 12, 1, kDefault, out, 3) == 3);
}

TEST(inne_ustawienia_planu) {
  Settings s;
  s.schedule.dayStartMin = 6 * 60 + 15;
  s.schedule.nightStartMin = 23 * 60 + 40;
  Schedule p = sanitized(s).schedule;
  checkRange(fromWarsaw(2026, 12, 1, 0, 0), fromWarsaw(2026, 12, 4, 0, 0), 17000, p);
  // Dzień od 6:15: pierwsza mapa dopiero o 6:30.
  CHECK(segmentAt(fromWarsaw(2026, 12, 1, 6, 20), p).screen == Screen::kDay);
  CHECK(segmentAt(fromWarsaw(2026, 12, 1, 6, 30), p).screen == Screen::kXmas);

  s.schedule.mapEveryMin = 0;
  p = sanitized(s).schedule;
  CHECK(segmentAt(fromWarsaw(2026, 12, 1, 12, 0), p).screen == Screen::kDay);
  checkRange(fromWarsaw(2026, 12, 1, 0, 0), fromWarsaw(2026, 12, 3, 0, 0), 31000, p);

  s.schedule.solarMin = s.schedule.mapNightMin = s.schedule.skyMin = s.schedule.skyIntroMin = 0;
  p = sanitized(s).schedule;
  CHECK(segmentAt(fromWarsaw(2026, 12, 2, 2, 0), p).screen == Screen::kSky);
  checkRange(fromWarsaw(2026, 12, 1, 0, 0), fromWarsaw(2026, 12, 3, 0, 0), 31000, p);
}

TEST(bledne_ustawienia_sa_poprawiane) {
  Settings s;
  s.schedule.dayStartMin = 23 * 60;
  s.schedule.nightStartMin = 7 * 60;
  s.schedule.mapEveryMin = -5;
  s.schedule.solarMin = 100000;
  s.brightnessDay = 400;
  s.brightnessNight = -3;
  s.colorBits = 0;
  s.fadeMs = -1;
  const Settings out = sanitized(s);
  CHECK(out.schedule.dayStartMin == 420);
  CHECK(out.schedule.nightStartMin == 1320);
  CHECK(out.schedule.mapEveryMin == 0);
  CHECK(out.schedule.mapDayMin == 0);
  CHECK(out.schedule.solarMin == 240);
  CHECK(out.brightnessDay == 100);
  CHECK(out.brightnessNight == 0);
  CHECK(out.colorBits == 1);
  CHECK(out.fadeMs == 0);
}

TEST(jasnosc_i_wygaszenie) {
  Settings s;
  const Segment day = segmentAt(at(1, 12, 10), s.schedule);
  const Segment night = segmentAt(at(1, 22, 10), s.schedule);
  CHECK(brightnessAt(day, at(1, 12, 10), s) == 100.0);
  CHECK(brightnessAt(night, at(1, 22, 10), s) == 25.0);
  CHECK(brightnessAt(night, night.startMs, s) == 25.0);  // bez wygaszenia przełączenie jest natychmiastowe
  s.fadeMs = 300;
  CHECK(brightnessAt(night, night.startMs, s) == 0.0);
  CHECK(brightnessAt(night, night.startMs + 150, s) == 12.5);
  CHECK(brightnessAt(night, night.startMs + 300, s) == 25.0);
  CHECK(brightnessAt(night, night.endMs - 150, s) == 12.5);
}
