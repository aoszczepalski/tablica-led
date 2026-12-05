// Pomiar rdzenia do audytu E (astronomia, zegary). Kodu rdzenia nie zmienia: wywoluje jego funkcje.
// Wejscie: argumenty. Wyjscie: linie tekstu "ZNACZNIK pola..." czytane przez e_astronomia.py.
//   --daty 2026-12-21,2027-03-20,...   --tle LINIA1 LINIA2   --iss ms,ms,...   --voy ms,ms,...   --strefy   --mapa-slonca
// Kompilacja: patrz e_astronomia.py (pakiet ziglang, te same flagi co tools/testy.py).
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../core/astro.h"
#include "../../core/civil_time.h"
#include "../../core/sgp4.h"
#include "../../core/sky_view.h"
#include "../../core/world_time.h"

using namespace tablica;

namespace {
constexpr double kLat = 52.23, kLon = 21.01;
constexpr double kDeg = 180.0 / kPi;

std::vector<std::string> split(const std::string& s, char sep) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == sep) {
      out.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

// Przejscia funkcji przez prog w ciagu doby UTC: krok 1 minuta, potem polowienie do 1 ms.
template <typename F>
void crossings(const char* tag, const std::string& date, int64_t start, F f, double threshold) {
  double prev = f(start) - threshold;
  for (int m = 1; m <= 1440; ++m) {
    const int64_t t1 = start + m * kMinuteMs;
    const double cur = f(t1) - threshold;
    if ((prev < 0) != (cur < 0)) {
      int64_t lo = t1 - kMinuteMs, hi = t1;
      for (int i = 0; i < 20; ++i) {
        const int64_t mid = (lo + hi) / 2;
        if (((f(mid) - threshold) < 0) == (prev < 0)) lo = mid; else hi = mid;
      }
      std::printf("CROSS %s %s %s %lld\n", tag, date.c_str(), prev < 0 ? "UP" : "DOWN", static_cast<long long>(hi));
    }
    prev = cur;
  }
}

double elongationOf(int64_t ms) {
  const Equatorial moon = moonPosition(ms), sun = sunPosition(ms);
  double c = std::sin(sun.dec) * std::sin(moon.dec) + std::cos(sun.dec) * std::cos(moon.dec) * std::cos(sun.ra - moon.ra);
  c = c < -1 ? -1 : c > 1 ? 1 : c;
  return std::acos(c);
}

void dayReport(const std::string& date) {
  const auto p = split(date, '-');
  const int64_t start = utcMsFromCivil(std::atoi(p[0].c_str()), std::atoi(p[1].c_str()), std::atoi(p[2].c_str()));
  // Progi jak w ekranie nieba (sky_screen.cpp): Slonce -0,833 st., Ksiezyc +0,13 st. (wysokosc geocentryczna).
  crossings("SUN", date, start, [](int64_t t) { return sunAltitude(kLat, kLon, t); }, -0.833);
  crossings("MOON", date, start, [](int64_t t) { return moonAltitude(kLat, kLon, t); }, 0.13);

  const int64_t noon = start + 12 * 60 * kMinuteMs;
  const double elong = elongationOf(noon);
  const double illumScreen = (1 + std::cos(kPi - elong)) / 2;  // moonState() w sky_screen.cpp
  const double phase = moonPhase(noon);
  const double illumMap = (1 - std::cos(2 * kPi * phase)) / 2;  // moonLight() w map_screen.cpp
  const Equatorial moon = moonPosition(noon), sun = sunPosition(noon);
  std::printf("ILLUM %s %.6f %.6f %.6f\n", date.c_str(), illumScreen * 100, illumMap * 100, phase);
  std::printf("MOONEQ %s %.6f %.6f\n", date.c_str(), moon.ra * kDeg, moon.dec * kDeg);
  std::printf("SUNEQ %s %.6f %.6f\n", date.c_str(), sun.ra * kDeg, sun.dec * kDeg);

  // Planety: heliocentrycznie w poludnie UTC (ekran Uklad), kierunek geocentryczny J2000, a nizej niebo F5 o 20:00 UTC.
  const Heliocentric earth = planetPosition(Planet::kEarth, noon);
  for (int i = 0; i < kPlanetCount; ++i) {
    const Heliocentric h = planetPosition(static_cast<Planet>(i), noon);
    std::printf("HELIO %s %d %.8f %.8f %.8f %.8f\n", date.c_str(), i, h.x, h.y, h.z, h.a);
    if (i != static_cast<int>(Planet::kEarth)) {
      const Equatorial e = seenFromEarth(h, earth);
      double ra = e.ra * kDeg;
      if (ra < 0) ra += 360;
      std::printf("RADEC %s %d %.6f %.6f\n", date.c_str(), i, ra, e.dec * kDeg);
    }
  }
  const int64_t evening = start + 20 * 60 * kMinuteMs;
  const SkyView v = computeSkyView(evening, kLat, kLon);
  std::printf("SKYSUN %s %.5f %.5f\n", date.c_str(), v.sunAz, v.sunAlt);
  std::printf("SKYMOON %s %.5f %.5f %.5f\n", date.c_str(), v.moonAz, v.moonAlt, v.moonLit * 100);
  const char* names[4] = {"VENUS", "MARS", "JUPITER", "SATURN"};
  for (int i = 0; i < 4; ++i) {
    std::printf("SKYPL %s %s %.5f %.5f\n", date.c_str(), names[i], v.objects[i].az, v.objects[i].alt);
  }
}

void zones() {
  const int64_t from = utcMsFromCivil(2026, 12, 5), to = utcMsFromCivil(2028, 1, 1);
  const auto offsetOf = [](int city, int64_t t) {
    return city < 0 ? warsawOffsetMinutes(t) : utcOffsetMinutes(kCities[city].zone, t);
  };
  for (int city = -1; city < kCityCount; ++city) {
    const char* name = city < 0 ? "WAW" : kCities[city].name;
    int prev = offsetOf(city, from);
    for (int64_t t = from + 30 * kMinuteMs; t <= to; t += 30 * kMinuteMs) {
      const int cur = offsetOf(city, t);
      if (cur != prev) {
        int64_t lo = t - 30 * kMinuteMs, hi = t;
        while (hi - lo > 1) {
          const int64_t mid = (lo + hi) / 2;
          if (offsetOf(city, mid) == prev) lo = mid; else hi = mid;
        }
        std::printf("ZONE %s %d %d %lld\n", name, prev, cur, static_cast<long long>(hi));
        prev = cur;
      }
    }
    std::printf("ZONEOFF %s %d\n", name, offsetOf(city, from));
  }
}

void sunMap() {
  // Wzor Slonca z map_screen.cpp (bez rownania czasu) i Slonce z astro.cpp, w poludnie UTC kazdego dnia 2027.
  for (int day = 0; day < 365; ++day) {
    const int64_t ms = utcMsFromCivil(2027, 1, 1, 12) + day * kDayMs;
    const LocalTime t = toWarsaw(ms);
    const double utcMin =
        std::floor(static_cast<double>(ms - utcMsFromCivil(t.year, t.month, t.day) + t.offsetMinutes * kMinuteMs) / kMinuteMs) -
        t.offsetMinutes;
    const double sunLat = -23.44 * std::cos(2 * kPi / 365 * (t.dayOfYear + 10));
    double sunLon = std::fmod(-(utcMin / 60 - 12) * 15 + 540, 360);
    if (sunLon < 0) sunLon += 360;
    sunLon -= 180;
    const Equatorial sun = sunPosition(ms);
    const double illumScreen = (1 + std::cos(kPi - elongationOf(ms))) / 2 * 100;
    const double illumMap = (1 - std::cos(2 * kPi * moonPhase(ms))) / 2 * 100;
    std::printf("MAPSUN %lld %.5f %.5f %.6f %.6f %.5f %.5f\n", static_cast<long long>(ms), sunLat, sunLon, sun.ra * kDeg,
                sun.dec * kDeg, illumScreen, illumMap);
  }
}
}  // namespace

int main(int argc, char** argv) {
  std::string l1, l2;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--daty" && i + 1 < argc) {
      for (const auto& d : split(argv[++i], ',')) dayReport(d);
    } else if (a == "--tle" && i + 2 < argc) {
      l1 = argv[++i];
      l2 = argv[++i];
    } else if (a == "--iss" && i + 1 < argc) {
      Sgp4 orbit;
      const std::string list = argv[++i];
      if (!orbit.init(l1, l2)) {
        std::printf("ISSERR init\n");
        continue;
      }
      std::printf("ISSEPOCH %lld\n", static_cast<long long>(orbit.epochMs()));
      for (const auto& s : split(list, ',')) {
        const int64_t ms = std::atoll(s.c_str());
        double lat = 0, lon = 0;
        if (orbit.subpoint(ms, lat, lon)) std::printf("ISS %lld %.6f %.6f\n", static_cast<long long>(ms), lat, lon);
        else std::printf("ISSERR %lld\n", static_cast<long long>(ms));
      }
    } else if (a == "--voy" && i + 1 < argc) {
      for (const auto& s : split(argv[++i], ',')) {
        const int64_t ms = std::atoll(s.c_str());
        std::printf("VOY %lld %.3f\n", static_cast<long long>(ms), voyagerModelKm(ms));
      }
    } else if (a == "--strefy") {
      zones();
    } else if (a == "--mapa-slonca") {
      sunMap();
    }
  }
  return 0;
}
