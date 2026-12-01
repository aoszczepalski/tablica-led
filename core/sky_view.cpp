#include "sky_view.h"

#include <cmath>

#include "astro.h"

namespace tablica {
namespace {

// Paralaksa horyzontalna Księżyca zmienia się od 0,90 do 1,02 stopnia; różnica nie jest widoczna na ekranie.
constexpr double kMoonParallax = 0.95;

struct Star {
  double raHours, dec, mag;
  uint32_t color;
};

// Katalog z geo_astro.js (J2000). Ostatnia pozycja to Plejady.
const Star kStars[] = {
    {6.7525, -16.716, -1.46, 0xcfe0ff},  {5.2782, 45.998, 0.08, 0xfff2c4},  {18.6156, 38.784, 0.03, 0xe8f0ff},
    {5.2423, -8.202, 0.13, 0xcfdcff},    {7.6550, 5.225, 0.34, 0xfff8e8},   {5.9195, 7.407, 0.50, 0xffb070},
    {19.8464, 8.868, 0.76, 0xf4f6ff},    {4.5987, 16.509, 0.86, 0xffbe84},  {7.7553, 28.026, 1.14, 0xffd8a0},
    {20.6905, 45.280, 1.25, 0xf0f4ff},   {10.1395, 11.967, 1.35, 0xdfe8ff}, {7.5767, 31.888, 1.58, 0xf0f4ff},
    {5.4189, 6.350, 1.64, 0xd8e4ff},     {5.6036, -1.202, 1.69, 0xd8e4ff},  {5.6793, -1.943, 1.77, 0xd8e4ff},
    {5.5334, -0.299, 2.23, 0xd8e4ff},    {5.7959, -9.670, 2.09, 0xd8e4ff},  {5.4382, 28.608, 1.65, 0xe8eeff},
    {5.9921, 44.947, 1.90, 0xf0f4ff},    {6.6285, 16.399, 1.93, 0xf0f4ff},  {3.4054, 49.861, 1.79, 0xfff4dc},
    {3.1361, 40.956, 2.10, 0xe8eeff},    {2.1196, 23.463, 2.00, 0xffd8a8},  {0.1398, 29.090, 2.06, 0xeef2ff},
    {1.1622, 35.621, 2.06, 0xffc890},    {0.6751, 56.537, 2.24, 0xffd8a0},  {0.1530, 59.150, 2.28, 0xfff8e8},
    {0.9451, 60.717, 2.47, 0xe8eeff},    {1.4303, 60.235, 2.68, 0xeef2ff},  {11.0621, 61.751, 1.79, 0xffd8a0},
    {11.0307, 56.382, 2.37, 0xeef2ff},   {12.9004, 55.960, 1.77, 0xeef2ff}, {13.3988, 54.925, 2.23, 0xeef2ff},
    {13.7923, 49.313, 1.86, 0xe8eeff},   {11.8972, 53.695, 2.44, 0xeef2ff}, {14.2610, 19.182, -0.05, 0xffcc90},
    {13.4199, -11.161, 0.97, 0xd8e4ff},  {22.9608, -29.622, 1.16, 0xeef2ff}, {11.8177, 14.572, 2.14, 0xeef2ff},
    {3.7914, 24.105, 2.87, 0xcfe0ff},
};
constexpr int kStarCount = static_cast<int>(sizeof(kStars) / sizeof(kStars[0]));

struct PlanetLook {
  Planet planet;
  double mag;
  uint32_t color;
};
const PlanetLook kPlanets[] = {{Planet::kVenus, -4.2, 0xfffbe6},
                               {Planet::kMars, 0.5, 0xffa070},
                               {Planet::kJupiter, -2.3, 0xfff2d8},
                               {Planet::kSaturn, 0.8, 0xffe6b0}};

static_assert(kStarCount + 4 <= kMaxSkyObjects, "za malo miejsca na obiekty nieba");

// Precesja od J2000 do daty (uproszczona, błąd poniżej 0,01 stopnia).
Equatorial precess(const Equatorial& at2000, int64_t utcMs) {
  const double centuries = daysSinceJ2000(utcMs) / 36525;
  const double m = 1.2812323 * centuries * kRad, n = 0.5567530 * centuries * kRad;
  return {at2000.ra + m + n * std::sin(at2000.ra) * std::tan(at2000.dec), at2000.dec + n * std::cos(at2000.ra)};
}

void place(const Equatorial& object, double latDeg, double lonDeg, int64_t utcMs, double& az, double& alt) {
  const Horizontal h = horizontalOf(object, latDeg, lonDeg, utcMs);
  const double lat = latDeg * kRad;
  alt = h.altitude;
  az = std::atan2(std::sin(h.hourAngle), std::cos(h.hourAngle) * std::sin(lat) - std::tan(object.dec) * std::cos(lat)) /
           kRad +
       180;
  if (az >= 360) az -= 360;
}

}  // namespace

SkyView computeSkyView(int64_t utcMs, double latDeg, double lonDeg) {
  SkyView view;
  view.latitude = latDeg;

  const Equatorial sun = sunPosition(utcMs);
  place(sun, latDeg, lonDeg, utcMs, view.sunAz, view.sunAlt);

  const Equatorial moon = moonPosition(utcMs);
  place(moon, latDeg, lonDeg, utcMs, view.moonAz, view.moonAlt);
  view.moonAlt -= kMoonParallax * std::cos(view.moonAlt * kRad);
  double cosElongation = std::sin(sun.dec) * std::sin(moon.dec) +
                         std::cos(sun.dec) * std::cos(moon.dec) * std::cos(sun.ra - moon.ra);
  cosElongation = cosElongation < -1 ? -1 : cosElongation > 1 ? 1 : cosElongation;
  view.moonElongation = std::acos(cosElongation) / kRad;
  view.moonLit = (1 - cosElongation) / 2;

  const Heliocentric earth = planetPosition(Planet::kEarth, utcMs);
  for (const PlanetLook& look : kPlanets) {
    SkyObject& o = view.objects[view.count++];
    const Equatorial direction = precess(seenFromEarth(planetPosition(look.planet, utcMs), earth), utcMs);
    place(direction, latDeg, lonDeg, utcMs, o.az, o.alt);
    o.mag = look.mag;
    o.color = rgb(look.color);
    o.planet = true;
  }
  for (int i = 0; i < kStarCount; ++i) {
    SkyObject& o = view.objects[view.count++];
    const Equatorial direction = precess({kStars[i].raHours * 15 * kRad, kStars[i].dec * kRad}, utcMs);
    place(direction, latDeg, lonDeg, utcMs, o.az, o.alt);
    o.mag = kStars[i].mag;
    o.color = rgb(kStars[i].color);
    o.pleiades = i == kStarCount - 1;
  }
  return view;
}

}  // namespace tablica
