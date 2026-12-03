// Automatyczna jasność z czujnika światła (core/light): krzywa, wygładzanie, histereza, utrata czujnika,
// korekta światła paneli, współpraca z planem, jasnością ręczną i ogranicznikiem prądu.
#include <cmath>
#include <limits>

#include "civil_time.h"
#include "framebuffer.h"
#include "light.h"
#include "power_estimate.h"
#include "remote.h"
#include "settings.h"
#include "testing.h"

using namespace tablica;

namespace {
Settings autoSettings() {
  Settings s;
  s.autoBrightness = true;
  return sanitized(s);
}
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
}  // namespace

TEST(swiatlo_domyslnie_wylaczone_i_plan_bez_zmian) {
  const Settings plain;
  CHECK(!plain.autoBrightness);
  const int64_t now = fromWarsaw(2026, 12, 3, 12, 0);
  Remote none;
  const Shown planned = resolve(none, now, plain);
  AutoLight light;
  light.valid = true;
  light.percent = 7;
  // Przy wyłączonym ustawieniu odczyt w ogóle nie wchodzi do jasności.
  CHECK(resolve(none, now, plain, light).brightness == planned.brightness);
  LightController c;
  c.update(now, 300, 0, plain);
  CHECK(!c.state(now, plain).valid);
}

TEST(swiatlo_krzywa_granice_i_monotonicznosc) {
  const Settings s = autoSettings();
  CHECK(lightTargetPercent(0, s) == s.lightMinPercent);
  CHECK(lightTargetPercent(s.lightDarkLux, s) == s.lightMinPercent);
  CHECK(lightTargetPercent(s.lightBrightLux, s) == s.lightMaxPercent);
  CHECK(lightTargetPercent(100000, s) == s.lightMaxPercent);
  // Środek w skali logarytmicznej to środek jasności.
  const double mid = std::sqrt(s.lightDarkLux * s.lightBrightLux);
  CHECK(std::fabs(lightTargetPercent(mid, s) - (s.lightMinPercent + s.lightMaxPercent) / 2.0) < 1e-9);
  double previous = -1;
  for (double lux = 0; lux < 5000; lux += 0.7) {
    const double p = lightTargetPercent(lux, s);
    CHECK(p >= s.lightMinPercent && p <= s.lightMaxPercent && p >= previous - 1e-9);
    previous = p;
  }
}

TEST(swiatlo_ustawienia_poza_zakresem_sa_poprawiane) {
  Settings s;
  s.autoBrightness = true;
  s.lightDarkLux = 500;
  s.lightBrightLux = 50;  // odwrócone progi
  s.lightMinPercent = 80;
  s.lightMaxPercent = 20;
  s.lightSmoothSec = -3;
  s.lightSlewPerSec = 0;
  s.lightHysteresis = kNaN;
  const Settings ok = sanitized(s);
  CHECK(ok.lightBrightLux > ok.lightDarkLux);
  CHECK(ok.lightMaxPercent >= ok.lightMinPercent);
  CHECK(ok.lightSmoothSec >= 1 && ok.lightSlewPerSec >= 0.1 && ok.lightHysteresis >= 0);
}

TEST(swiatlo_pierwszy_odczyt_ustawia_jasnosc_od_razu) {
  const Settings s = autoSettings();
  LightController c;
  const int64_t t0 = 1000000;
  CHECK(!c.state(t0, s).valid);
  c.update(t0, 10000, 0, s);
  CHECK(c.state(t0, s).valid && c.state(t0, s).percent == s.lightMaxPercent);
  LightController dark;
  dark.update(t0, 0.5, 0, s);
  CHECK(dark.state(t0, s).percent == s.lightMinPercent);
}

TEST(swiatlo_szum_odczytu_nie_miga) {
  const Settings s = autoSettings();
  LightController c;
  int64_t t = 5000000;
  uint32_t seed = 12345;
  const auto noise = [&seed]() {  // +-15 % wokół 60 lx
    seed = seed * 1664525u + 1013904223u;
    return 0.85 + 0.30 * (static_cast<double>(seed >> 8) / 16777216.0);
  };
  c.update(t, 60, 0, s);
  const double first = c.state(t, s).percent;
  double lo = first, hi = first;
  for (int i = 0; i < 600; ++i) {
    t += 1000;
    c.update(t, 60 * noise(), 0, s);
    const double p = c.state(t, s).percent;
    lo = p < lo ? p : lo;
    hi = p > hi ? p : hi;
  }
  CHECK(hi - lo < s.lightHysteresis);  // przy ustalonym świetle jasność stoi w miejscu
}

TEST(swiatlo_histereza_i_ograniczona_szybkosc_zmian) {
  const Settings s = autoSettings();
  LightController c;
  int64_t t = 9000000;
  c.update(t, 100, 0, s);
  // Czas wygładzania i dłuższy ruch: po nagłym zgaszeniu światła jasność spada nie szybciej niż lightSlewPerSec.
  double previous = c.state(t, s).percent;
  double worst = 0;
  for (int i = 0; i < 120; ++i) {
    t += 1000;
    c.update(t, 2, 0, s);
    const double p = c.state(t, s).percent;
    const double drop = previous - p;
    worst = drop > worst ? drop : worst;
    CHECK(p <= previous + 1e-9);
    previous = p;
  }
  CHECK(worst <= s.lightSlewPerSec + 1e-9);
  CHECK(std::fabs(previous - s.lightMinPercent) <= 0.5 + 1e-9);  // po dwóch minutach dojechała do dołu
  // Mała zmiana światła (poniżej histerezy) nie rusza jasności.
  LightController steady;
  steady.update(t, 100, 0, s);
  const double base = steady.state(t, s).percent;
  for (int i = 0; i < 200; ++i) {
    t += 1000;
    steady.update(t, 100 * (i % 2 == 0 ? 1.08 : 0.93), 0, s);
  }
  CHECK(std::fabs(steady.state(t, s).percent - base) < s.lightHysteresis);
}

TEST(swiatlo_brak_czujnika_wraca_do_planu) {
  const Settings s = autoSettings();
  LightController c;
  int64_t t = 20000000;
  c.update(t, 300, 0, s);
  CHECK(c.state(t, s).valid);
  c.update(t + 1000, kNaN, 0, s);   // błędny odczyt jest ignorowany
  c.update(t + 2000, -1, 0, s);
  CHECK(c.state(t + 2000, s).valid);
  CHECK(c.state(t + kLightStaleMs, s).valid);
  CHECK(!c.state(t + kLightStaleMs + 1, s).valid);  // odczytów nie ma od ponad 2 minut: plan doby
  Remote none;
  const int64_t now = fromWarsaw(2026, 12, 3, 23, 0);  // noc
  const Shown fallback = resolve(none, now, s, c.state(t + kLightStaleMs + 1, s));
  CHECK(fallback.brightness == s.brightnessNight);
}

TEST(swiatlo_korekta_swiatla_paneli) {
  Settings s = autoSettings();
  s.lightSelfLuxFull = 40;  // przy pełnej bieli i jasności czujnik widzi 40 lx od samych paneli
  FrameBuffer white;
  white.rect(0, 0, kWidth, kHeight, Rgb{255, 255, 255});
  FrameBuffer black;
  CHECK(std::fabs(estimateSelfLux(white, 100, s) - 40) < 1e-6);
  CHECK(std::fabs(estimateSelfLux(white, 50, s) - 20) < 1e-6);
  CHECK(estimateSelfLux(black, 100, s) == 0);
  CHECK(estimateSelfLux(white, 100, autoSettings()) == 0);  // bez kalibracji brak korekty
  // Odczyt równy światłu paneli to ciemny pokój: jasność minimalna, a nie rosnąca spirala.
  LightController c;
  c.update(1000, 40, 40, s);
  CHECK(c.state(1000, s).percent == s.lightMinPercent);
  CHECK(c.ambientLux() < 0.01);
}

TEST(swiatlo_wspolpraca_z_pilotem_i_ogranicznikiem_pradu) {
  const Settings s = autoSettings();
  const int64_t now = fromWarsaw(2026, 12, 3, 12, 0);
  AutoLight light;
  light.valid = true;
  light.percent = 60;
  Remote r;
  CHECK(resolve(r, now, s, light).brightness == 60);
  // Jasność ręczna z pilota dodaje się do automatycznej; wygaszenie wygrywa ze wszystkim.
  applyCommand(r, Command{CommandKind::kBrighter, 0, 0}, now, s);
  CHECK(resolve(r, now, s, light).brightness == 70);
  light.percent = 95;
  CHECK(resolve(r, now, s, light).brightness == 100);  // przycięte do 100
  applyCommand(r, Command{CommandKind::kBlank, 0, 0}, now, s);
  CHECK(resolve(r, now, s, light).brightness == 0);
  // Automatyczna jasność nie omija ogranicznika prądu: biała ramka przy 100 % dalej mieści się w limicie.
  FrameBuffer white;
  white.rect(0, 0, kWidth, kHeight, Rgb{255, 255, 255});
  const double limited = limitedBrightness(white, s.colorBits, 100, s.powerLimitAmps, s.power);
  CHECK(estimateAmps(white, s.colorBits, limited, s.power) <= s.powerLimitAmps + 0.02);
  CHECK(limited < 100);
}

TEST(swiatlo_wygaszanie_na_brzegach_planu_zostaje) {
  Settings s = autoSettings();
  s.fadeMs = 2000;
  AutoLight light;
  light.valid = true;
  light.percent = 80;
  Remote none;
  const Segment segment = segmentAt(fromWarsaw(2026, 12, 3, 12, 0), s.schedule);
  const Shown atEdge = resolve(none, segment.startMs, s, light);
  CHECK(atEdge.brightness == 0);
  const Shown middle = resolve(none, segment.startMs + 1000, s, light);
  CHECK(middle.brightness > 0 && middle.brightness < 80);
}
