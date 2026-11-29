#include "astro.h"

#include <cmath>

#include "civil_time.h"

namespace tablica {
namespace {

constexpr double kAuKm = 149597870.7;
constexpr double kObliquity = 23.4393 * kRad;

// Elementy Keplera 1800-2050 (JPL): a, e, I, L, długość peryhelium, długość węzła; i zmiana na stulecie.
struct Elements {
  double base[6];
  double rate[6];
};

const Elements kElements[kPlanetCount] = {
    {{0.38709927, 0.20563593, 7.00497902, 252.25032350, 77.45779628, 48.33076593},
     {0.00000037, 0.00001906, -0.00594749, 149472.67411175, 0.16047689, -0.12534081}},
    {{0.72333566, 0.00677672, 3.39467605, 181.97909950, 131.60246718, 76.67984255},
     {0.00000390, -0.00004107, -0.00078890, 58517.81538729, 0.00268329, -0.27769418}},
    {{1.00000261, 0.01671123, -0.00001531, 100.46457166, 102.93768193, 0},
     {0.00000562, -0.00004392, -0.01294668, 35999.37244981, 0.32327364, 0}},
    {{1.52371034, 0.09339410, 1.84969142, -4.55343205, -23.94362959, 49.55953891},
     {0.00001847, 0.00007882, -0.00813131, 19140.30268499, 0.44441088, -0.29257343}},
    {{5.20288700, 0.04838624, 1.30439695, 34.39644051, 14.72847983, 100.47390909},
     {-0.00011607, -0.00013253, -0.00183714, 3034.74612775, 0.21252668, 0.20469106}},
    {{9.53667594, 0.05386179, 2.48599187, 49.95424423, 92.59887831, 113.66242448},
     {-0.00125060, -0.00050991, 0.00193609, 1222.49362201, -0.41897216, -0.28867794}},
    {{19.18916464, 0.04725744, 0.77263783, 313.23810451, 170.95427630, 74.01692503},
     {-0.00196176, -0.00004397, -0.00242939, 428.48202785, 0.40805281, 0.04240589}},
    {{30.06992276, 0.00859048, 1.77004347, -55.12002969, 44.96476227, 131.78422574},
     {0.00026291, 0.00005105, 0.00035372, 218.45945325, -0.32241464, -0.00508664}},
};

// meanAnomaly == nullptr: położenie planety w chwili utcMs.
Heliocentric kepler(Planet planet, int64_t utcMs, const double* meanAnomaly) {
  const double centuries = daysSinceJ2000(utcMs) / 36525;
  const Elements& table = kElements[static_cast<int>(planet)];
  double el[6];
  for (int i = 0; i < 6; ++i) el[i] = table.base[i] + table.rate[i] * centuries;
  const double a = el[0], e = el[1], inclination = el[2], meanLongitude = el[3], perihelion = el[4], node = el[5];
  const double w = perihelion - node;
  double m = std::fmod(std::fmod(meanLongitude - perihelion, 360) + 540, 360) - 180;
  if (meanAnomaly != nullptr) m = *meanAnomaly;
  double big = m + (e / kRad) * std::sin(m * kRad);
  for (int k = 0; k < 8; ++k) {
    big -= (big - (e / kRad) * std::sin(big * kRad) - m) / (1 - e * std::cos(big * kRad));
  }
  const double xp = a * (std::cos(big * kRad) - e);
  const double yp = a * std::sqrt(1 - e * e) * std::sin(big * kRad);
  const double cw = std::cos(w * kRad), sw = std::sin(w * kRad);
  const double cn = std::cos(node * kRad), sn = std::sin(node * kRad);
  const double ci = std::cos(inclination * kRad), si = std::sin(inclination * kRad);
  return {(cw * cn - sw * sn * ci) * xp + (-sw * cn - cw * sn * ci) * yp,
          (cw * sn + sw * cn * ci) * xp + (-sw * sn + cw * cn * ci) * yp, (sw * si) * xp + (cw * si) * yp, a};
}

}  // namespace

double daysSinceJ2000(int64_t utcMs) {
  return static_cast<double>(utcMs - utcMsFromCivil(2000, 1, 1, 12)) / 86400000.0;
}

Horizontal horizontalOf(const Equatorial& object, double latDeg, double lonDeg, int64_t utcMs) {
  const double sidereal =
      std::fmod(std::fmod(280.46061837 + 360.98564736629 * daysSinceJ2000(utcMs) + lonDeg, 360) + 360, 360) * kRad;
  const double hourAngle = sidereal - object.ra;
  const double lat = latDeg * kRad;
  const double s = std::sin(lat) * std::sin(object.dec) + std::cos(lat) * std::cos(object.dec) * std::cos(hourAngle);
  return {std::asin(s) / kRad, hourAngle};
}

namespace {

struct SunState {
  Equatorial position;
  double siderealHours;  // czas gwiazdowy Greenwich
};

SunState sunState(int64_t utcMs) {
  const double d = daysSinceJ2000(utcMs);
  const double g = (357.529 + 0.98560028 * d) * kPi / 180;
  const double q = 280.459 + 0.98564736 * d;
  const double longitude = (q + 1.915 * std::sin(g) + 0.020 * std::sin(2 * g)) * kPi / 180;
  const double e = (23.439 - 0.00000036 * d) * kPi / 180;
  const double dec = std::asin(std::sin(e) * std::sin(longitude));
  const double ra = std::atan2(std::cos(e) * std::sin(longitude), std::cos(longitude));
  return {{ra, dec}, std::fmod(18.697374558 + 24.06570982441908 * d, 24)};
}

}  // namespace

Equatorial sunPosition(int64_t utcMs) { return sunState(utcMs).position; }

double sunAltitude(double latDeg, double lonDeg, int64_t utcMs) {
  const SunState sun = sunState(utcMs);
  const double hourAngle = ((sun.siderealHours * 15 + lonDeg) * kPi / 180) - sun.position.ra;
  const double lat = latDeg * kPi / 180;
  const double dec = sun.position.dec;
  return std::asin(std::sin(lat) * std::sin(dec) + std::cos(lat) * std::cos(dec) * std::cos(hourAngle)) * 180 / kPi;
}

Equatorial moonPosition(int64_t utcMs) {
  const double d = daysSinceJ2000(utcMs);
  const double e = 23.4397 * kRad;
  const double meanLongitude = (218.316 + 13.176396 * d) * kRad;
  const double m = (134.963 + 13.064993 * d) * kRad;
  const double f = (93.272 + 13.229350 * d) * kRad;
  const double elongation = (297.850 + 12.190749 * d) * kRad;
  const double sunAnomaly = (357.529 + 0.98560028 * d) * kRad;
  const double l = meanLongitude +
                   kRad * (6.289 * std::sin(m) + 1.274 * std::sin(2 * elongation - m) +
                           0.658 * std::sin(2 * elongation) + 0.214 * std::sin(2 * m) -
                           0.186 * std::sin(sunAnomaly) - 0.114 * std::sin(2 * f));
  const double b = kRad * 5.128 * std::sin(f);
  const double ra = std::atan2(std::sin(l) * std::cos(e) - std::tan(b) * std::sin(e), std::cos(l));
  const double dec = std::asin(std::sin(b) * std::cos(e) + std::cos(b) * std::sin(e) * std::sin(l));
  return {ra, dec};
}

double moonAltitude(double latDeg, double lonDeg, int64_t utcMs) {
  return horizontalOf(moonPosition(utcMs), latDeg, lonDeg, utcMs).altitude;
}

double moonPhase(int64_t utcMs) {
  const double synodic = 29.530588853;
  const int64_t newMoon = utcMsFromCivil(2000, 1, 6, 18, 14);
  double phase = std::fmod(static_cast<double>(utcMs - newMoon) / 86400000.0 / synodic, 1.0);
  if (phase < 0) phase += 1;
  return phase;
}

Heliocentric planetPosition(Planet planet, int64_t utcMs) { return kepler(planet, utcMs, nullptr); }

Heliocentric planetOrbitPoint(Planet planet, int64_t utcMs, double meanAnomalyDeg) {
  return kepler(planet, utcMs, &meanAnomalyDeg);
}

Equatorial seenFromEarth(const Heliocentric& planet, const Heliocentric& earth) {
  const double gx = planet.x - earth.x, gy = planet.y - earth.y, gz = planet.z - earth.z;
  const double ex = gx;
  const double ey = gy * std::cos(kObliquity) - gz * std::sin(kObliquity);
  const double ez = gy * std::sin(kObliquity) + gz * std::cos(kObliquity);
  return {std::atan2(ey, ex), std::atan2(ez, std::hypot(ex, ey))};
}

// Lot prosto od Słońca (RA 17h17m, Dec +12,42 st., 16,92 km/s), odległość liczona od Ziemi na jej orbicie.
// Kalibracja: 1 dzień świetlny od Ziemi 18.11.2026 10:16:07 UTC (NASA).
double voyagerModelKm(int64_t utcMs) {
  const double ra = (17 + 17.0 / 60) * 15 * kRad;
  const double de = 12.42 * kRad;
  const double qx = std::cos(de) * std::cos(ra), qy = std::cos(de) * std::sin(ra), qz = std::sin(de);
  const double ux = qx;
  const double uy = qy * std::cos(kObliquity) + qz * std::sin(kObliquity);
  const double uz = -qy * std::sin(kObliquity) + qz * std::cos(kObliquity);
  const double auPerDay = 16.92 * 86400 / kAuKm;
  // Ziemia w płaszczyźnie ekliptyki (bez minimalnego nachylenia), jak w makiecie.
  const auto earthAt = [](int64_t t, double& x, double& y) {
    const double centuries = daysSinceJ2000(t) / 36525;
    const Elements& table = kElements[static_cast<int>(Planet::kEarth)];
    const double a = table.base[0] + table.rate[0] * centuries;
    const double e = table.base[1] + table.rate[1] * centuries;
    const double meanLongitude = table.base[3] + table.rate[3] * centuries;
    const double perihelion = table.base[4] + table.rate[4] * centuries;
    const double m = std::fmod(std::fmod(meanLongitude - perihelion, 360) + 540, 360) - 180;
    double big = m + (e / kRad) * std::sin(m * kRad);
    for (int k = 0; k < 8; ++k) {
      big -= (big - (e / kRad) * std::sin(big * kRad) - m) / (1 - e * std::cos(big * kRad));
    }
    const double xp = a * (std::cos(big * kRad) - e);
    const double yp = a * std::sqrt(1 - e * e) * std::sin(big * kRad);
    const double w = perihelion * kRad;
    x = std::cos(w) * xp - std::sin(w) * yp;
    y = std::sin(w) * xp + std::cos(w) * yp;
  };
  const int64_t calibration = utcMsFromCivil(2026, 11, 18, 10, 16, 7);
  const double lightDayAu = 299792.458 * 86400 / kAuKm;
  double x0 = 0, y0 = 0;
  earthAt(calibration, x0, y0);
  const double b = x0 * ux + y0 * uy;
  const double c = x0 * x0 + y0 * y0 - lightDayAu * lightDayAu;
  const double atCalibration = b + std::sqrt(b * b - c);
  const double distance = atCalibration + auPerDay * static_cast<double>(utcMs - calibration) / 86400000.0;
  double x = 0, y = 0;
  earthAt(utcMs, x, y);
  const double dx = distance * ux - x, dy = distance * uy - y, dz = distance * uz;
  return std::sqrt(dx * dx + dy * dy + dz * dz) * kAuKm;
}

}  // namespace tablica
