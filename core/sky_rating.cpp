#include "sky_rating.h"

#include <cmath>

#include "civil_time.h"

namespace tablica {
namespace {

double mix(double a, double b, double f) { return a + (b - a) * f; }

}  // namespace

double relativeHumidity(double temp, double dew) {
  const double h = 100 * std::exp(17.625 * dew / (243.04 + dew)) / std::exp(17.625 * temp / (243.04 + temp));
  return h < 100 ? h : 100;
}

bool forecastAt(const Weather& weather, int64_t eveningMs, int64_t ms, NightPoint& out) {
  // Punkty należące do tej nocy: od 16:00 do 9:00 następnego dnia.
  const int64_t from = eveningMs - 120 * kMinuteMs;
  const int64_t to = eveningMs + 15 * 60 * kMinuteMs;
  const NightPoint* before = nullptr;
  const NightPoint* after = nullptr;
  for (const NightPoint& p : weather.night) {
    if (p.timeMs < from || p.timeMs > to) continue;
    if (p.timeMs <= ms) {
      before = &p;
    } else {
      after = &p;
      break;
    }
  }
  if (before == nullptr && after == nullptr) return false;
  if (before == nullptr || after == nullptr) {
    out = before != nullptr ? *before : *after;
  } else {
    const double f = static_cast<double>(ms - before->timeMs) / static_cast<double>(after->timeMs - before->timeMs);
    out = *before;
    out.temp = mix(before->temp, after->temp, f);
    out.dew = mix(before->dew, after->dew, f);
    out.humidity = mix(before->humidity, after->humidity, f);
    out.low = mix(before->low, after->low, f);
    out.mid = mix(before->mid, after->mid, f);
    out.high = mix(before->high, after->high, f);
    out.wind = mix(before->wind, after->wind, f);
    out.gust = mix(before->gust, after->gust, f);
    out.jetWind = mix(before->jetWind, after->jetWind, f);
    out.aerosols = mix(before->aerosols, after->aerosols, f);
    out.precipitation = mix(before->precipitation, after->precipitation, f);  // kod pogody: z godziny przed
  }
  out.timeMs = ms;
  if (std::isnan(out.humidity)) out.humidity = relativeHumidity(out.temp, out.dew);
  return true;
}

SkyRating rateSky(const NightPoint& w) {
  SkyRating r{};
  const double low = w.low / 100, mid = w.mid / 100, high = w.high / 100;
  // Wysokie cirrusy przeszkadzają najmniej.
  r.effectiveClouds = 1 - (1 - low) * (1 - 0.85 * mid) * (1 - 0.45 * high);
  r.humidity = std::isnan(w.humidity) ? relativeHumidity(w.temp, w.dew) : w.humidity;
  r.dewMargin = w.temp - w.dew;
  r.fog = r.dewMargin < 1.5 && r.humidity > 90;
  const double eff = r.effectiveClouds;
  r.cloudScore = eff < 0.1 ? 5 : eff < 0.25 ? 4 : eff < 0.45 ? 3 : eff < 0.7 ? 2 : 1;

  int transparency = 5;
  if (r.humidity > 90) transparency -= 2;
  else if (r.humidity > 80) transparency -= 1;
  if (high > 0.3) transparency -= 1;
  if (w.aerosols > 0.5) transparency -= 2;
  else if (w.aerosols > 0.25) transparency -= 1;
  r.transparency = transparency > 1 ? transparency : 1;

  int seeing = w.jetWind > 45 ? 2 : w.jetWind > 35 ? 3 : w.jetWind > 25 ? 4 : 5;
  if (w.gust > 10) seeing -= 1;
  if (w.wind > 6) seeing -= 1;
  r.seeing = seeing > 1 ? seeing : 1;

  double points = r.cloudScore * 1.2 + (r.transparency - 1) / 4.0 * 2 + (r.seeing - 1) / 4.0 * 2;
  if (r.dewMargin < 1.5) points -= 3;
  else if (r.dewMargin < 3) points -= 1.5;
  if ((eff >= 0.7 || r.fog) && points > 2) points = 2;
  r.points = points < 0 ? 0 : points > 10 ? 10 : points;
  return r;
}

}  // namespace tablica
