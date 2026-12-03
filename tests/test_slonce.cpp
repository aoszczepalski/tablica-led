// Jasność według Słońca (core/light, sunBrightnessPercent i resolve): płynne przejście między nocną a dzienną
// zależnie od wysokości Słońca nad Warszawą, bez skoków, plan ekranów bez zmian, pilot i ogranicznik na wierzchu.
#include <cmath>

#include "astro.h"
#include "civil_time.h"
#include "light.h"
#include "remote.h"
#include "scheduler.h"
#include "settings.h"
#include "testing.h"

using namespace tablica;

namespace {
constexpr int64_t kMin = 60 * 1000;

Settings sunSettings() {
  Settings s;
  s.brightnessDay = 100;
  s.brightnessNight = 20;
  return sanitized(s);
}

// Największa zmiana jasności między sąsiednimi minutami w ciągu doby i najmniejsza/największa jasność.
struct DayStats {
  double maxStep = 0, lo = 1000, hi = -1000;
};

DayStats scanDay(int year, int month, int day, const Settings& s) {
  DayStats st;
  const int64_t start = fromWarsaw(year, month, day, 0, 0);
  double prev = sunBrightnessPercent(start, s);
  for (int m = 1; m <= 24 * 60; ++m) {
    const double b = sunBrightnessPercent(start + m * kMin, s);
    st.maxStep = std::fmax(st.maxStep, std::fabs(b - prev));
    st.lo = std::fmin(st.lo, b);
    st.hi = std::fmax(st.hi, b);
    prev = b;
  }
  return st;
}
}  // namespace

TEST(slonce_domyslnie_wlaczone_a_czujnik_wylaczony) {
  const Settings s = sanitized(Settings());
  CHECK(s.sunBrightness);
  CHECK(!s.autoBrightness);
  CHECK(s.sunDayAltitude == 6 && s.sunNightAltitude == -6);
}

TEST(slonce_21_czerwca_i_21_grudnia_bez_skokow) {
  const Settings s = sunSettings();
  const DayStats summer = scanDay(2027, 6, 21, s);
  const DayStats winter = scanDay(2026, 12, 21, s);
  // Lato: Słońce wysoko, noc krótka, ale nocna jasność osiągnięta (Słońce schodzi poniżej -6 st.).
  CHECK(summer.hi == 100 && summer.lo == 20);
  // Zima: południowe Słońce ledwie przekracza +6 st., więc pełna dzienna jest chwilami, noc długo.
  CHECK(winter.hi == 100 && winter.lo == 20);
  // Przejście płynne: z minuty na minutę najwyżej ułamek punktu (zmiana Słońca to ok. 0,25 st./min).
  CHECK(summer.maxStep < 2.0);
  CHECK(winter.maxStep < 2.0);
  // Wysokość Słońca 21.12 w południe nad Warszawą ok. 14 st.: pełna dzienna.
  CHECK(sunBrightnessPercent(fromWarsaw(2026, 12, 21, 12, 0), s) == 100);
  CHECK(sunBrightnessPercent(fromWarsaw(2026, 12, 21, 3, 0), s) == 20);
  CHECK(sunBrightnessPercent(fromWarsaw(2027, 6, 21, 12, 0), s) == 100);
  CHECK(sunBrightnessPercent(fromWarsaw(2027, 6, 21, 1, 0), s) == 20);
}

TEST(slonce_pomiedzy_progami_jest_liniowo_i_monotonicznie) {
  const Settings s = sunSettings();
  // Rano 21.03 Słońce rośnie: jasność nie maleje.
  const int64_t start = fromWarsaw(2027, 3, 21, 4, 0);
  double prev = sunBrightnessPercent(start, s);
  bool sawMiddle = false;
  for (int m = 1; m < 6 * 60; ++m) {
    const double b = sunBrightnessPercent(start + m * kMin, s);
    CHECK(b >= prev - 1e-9);
    if (b > 21 && b < 99) sawMiddle = true;
    prev = b;
  }
  CHECK(sawMiddle);
  // Dokładnie w połowie wysokości (0 st.) jasność jest średnią.
  Settings flat = s;
  flat.sunDayAltitude = 6;
  flat.sunNightAltitude = -6;
  const double mid = (flat.brightnessDay + flat.brightnessNight) / 2.0;
  bool found = false;
  for (int m = 0; m < 24 * 60 && !found; ++m) {
    const int64_t t = fromWarsaw(2027, 3, 21, 0, 0) + m * kMin;
    if (std::fabs(sunAltitude(flat.latitude, flat.longitude, t)) < 0.1) {
      CHECK(std::fabs(sunBrightnessPercent(t, flat) - mid) < 2.0);
      found = true;
    }
  }
  CHECK(found);
}

TEST(slonce_resolve_plan_ekranow_bez_zmian_pilot_na_wierzchu) {
  Settings sun = sunSettings();
  Settings plan = sun;
  plan.sunBrightness = false;
  const Remote none;
  const int64_t noon = fromWarsaw(2027, 6, 21, 12, 30);
  const Shown a = resolve(none, noon, sun, AutoLight());
  const Shown b = resolve(none, noon, plan, AutoLight());
  CHECK(a.screen == b.screen && a.planned == b.planned && a.startMs == b.startMs && a.endMs == b.endMs);
  CHECK(a.brightness == 100);
  // Plan nocny o północy: ekran z planu, jasność nocna z Słońca.
  const int64_t midnight = fromWarsaw(2027, 6, 21, 1, 0);
  CHECK(resolve(none, midnight, sun, AutoLight()).brightness == 20);
  // Jasność ręczna z pilota dodaje się do jasności ze Słońca.
  Remote r;
  r.brightnessDelta = -15;
  CHECK(resolve(r, noon, sun, AutoLight()).brightness == 85);
  r.brightnessDelta = 0;
  r.blank = true;
  CHECK(resolve(r, noon, sun, AutoLight()).brightness == 0);
}

TEST(slonce_czujnik_ma_pierwszenstwo_i_ustawienia_sa_poprawiane) {
  Settings s = sunSettings();
  s.autoBrightness = true;
  AutoLight light;
  light.valid = true;
  light.percent = 40;
  const int64_t noon = fromWarsaw(2027, 6, 21, 12, 30);
  const Shown shown = resolve(Remote(), noon, s, light);
  CHECK(shown.brightness < 41 && shown.brightness > 0);  // czujnik, nie Słońce (100)
  Settings bad;
  bad.sunDayAltitude = -10;
  bad.sunNightAltitude = 5;  // odwrócone progi
  const Settings fixed = sanitized(bad);
  CHECK(fixed.sunNightAltitude < fixed.sunDayAltitude);
  CHECK(fixed.sunDayAltitude == 6 && fixed.sunNightAltitude == -6);
}
