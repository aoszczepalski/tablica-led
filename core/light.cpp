#include "light.h"

#include <cmath>

#include "astro.h"

namespace tablica {

namespace {
constexpr double kMaxStepSeconds = 60;  // po dłuższej przerwie w odczytach nie "doganiamy" czasu
constexpr double kStopPoints = 0.5;     // dojazd do celu kończy się o tyle punktów od niego
}  // namespace

double lightTargetPercent(double lux, const Settings& s) {
  const double lo = s.lightMinPercent, hi = s.lightMaxPercent;
  if (!(lux > s.lightDarkLux)) return lo;
  if (lux >= s.lightBrightLux) return hi;
  const double span = std::log10(s.lightBrightLux) - std::log10(s.lightDarkLux);
  if (!(span > 0)) return hi;
  return lo + (hi - lo) * (std::log10(lux) - std::log10(s.lightDarkLux)) / span;
}

double estimateSelfLux(const Canvas& frame, double brightnessPercent, const Settings& s) {
  if (!(s.lightSelfLuxFull > 0)) return 0;
  const Rgb* p = frame.data();
  const int count = frame.width() * frame.height();
  double sum = 0;
  for (int i = 0; i < count; ++i) sum += 0.2126 * p[i].r + 0.7152 * p[i].g + 0.0722 * p[i].b;
  const double luma = count > 0 ? sum / count / 255.0 : 0;
  const double share = brightnessPercent < 0 ? 0 : (brightnessPercent > 100 ? 1 : brightnessPercent / 100.0);
  return s.lightSelfLuxFull * share * luma;
}

void LightController::reset() { *this = LightController(); }

void LightController::update(int64_t nowMs, double lux, double selfLux, const Settings& s) {
  if (!s.autoBrightness || !(lux >= 0)) return;
  const double ambient = lux > selfLux ? lux - selfLux : 0;
  const double target = std::log10(1 + ambient);
  double seconds = have_ ? static_cast<double>(nowMs - lastMs_) / 1000 : 0;
  if (seconds < 0) seconds = 0;
  if (seconds > kMaxStepSeconds) seconds = kMaxStepSeconds;
  if (!have_) {
    filteredLog_ = target;
  } else {
    filteredLog_ += (1 - std::exp(-seconds / s.lightSmoothSec)) * (target - filteredLog_);
  }
  const double goal = lightTargetPercent(std::pow(10.0, filteredLog_) - 1, s);
  if (!have_) {
    percent_ = goal;  // pierwszy odczyt: od razu właściwa jasność, bez dojazdu z zera
  } else {
    const double diff = goal - percent_;
    // Histereza dotyczy zmian w środku zakresu; do granic (minimum i maksimum) jasność dojeżdża zawsze do końca.
    const bool atLimit = goal <= s.lightMinPercent + 1e-9 || goal >= s.lightMaxPercent - 1e-9;
    if (!moving_ && (std::fabs(diff) >= s.lightHysteresis || (atLimit && std::fabs(diff) > kStopPoints))) moving_ = true;
    if (moving_) {
      const double step = s.lightSlewPerSec * seconds;
      percent_ += diff > step ? step : (diff < -step ? -step : diff);
      if (std::fabs(goal - percent_) <= kStopPoints) moving_ = false;
    }
  }
  have_ = true;
  lastMs_ = nowMs;
}

AutoLight LightController::state(int64_t nowMs, const Settings& s) const {
  AutoLight out;
  out.valid = s.autoBrightness && have_ && nowMs - lastMs_ <= kLightStaleMs;
  out.percent = out.valid ? percent_ : 0;
  return out;
}

double LightController::ambientLux() const { return have_ ? std::pow(10.0, filteredLog_) - 1 : -1; }

double sunBrightnessPercent(int64_t utcMs, const Settings& settings) {
  const double altitude = sunAltitude(settings.latitude, settings.longitude, utcMs);
  double t = (altitude - settings.sunNightAltitude) / (settings.sunDayAltitude - settings.sunNightAltitude);
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  return settings.brightnessNight + (settings.brightnessDay - settings.brightnessNight) * t;
}

}  // namespace tablica
