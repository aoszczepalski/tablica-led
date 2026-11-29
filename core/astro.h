#pragma once
// Astronomia z makiet (core.js i uklad.js): Słońce, Księżyc, planety (Kepler, JPL), Voyager 1.
// Przybliżone wzory, wystarczające dla tablicy. Czas UTC w milisekundach.
#include <cstdint>

namespace tablica {

constexpr double kPi = 3.14159265358979323846;
constexpr double kRad = kPi / 180;  // radiany na stopień

// Dni od 1.01.2000 12:00 UTC.
double daysSinceJ2000(int64_t utcMs);

struct Equatorial {
  double ra, dec;  // radiany
};

struct Horizontal {
  double altitude;   // stopnie nad horyzontem
  double hourAngle;  // radiany
};

Horizontal horizontalOf(const Equatorial& object, double latDeg, double lonDeg, int64_t utcMs);

Equatorial sunPosition(int64_t utcMs);
// Wysokość Słońca w stopniach.
double sunAltitude(double latDeg, double lonDeg, int64_t utcMs);

Equatorial moonPosition(int64_t utcMs);
double moonAltitude(double latDeg, double lonDeg, int64_t utcMs);
// Wiek Księżyca jako ułamek miesiąca synodycznego: 0 = nów, 0,5 = pełnia.
double moonPhase(int64_t utcMs);

enum class Planet : uint8_t { kMercury, kVenus, kEarth, kMars, kJupiter, kSaturn, kUranus, kNeptune };
constexpr int kPlanetCount = 8;

// Położenie heliocentryczne w jednostkach astronomicznych, w płaszczyźnie ekliptyki, i półoś a.
struct Heliocentric {
  double x, y, z, a;
};

Heliocentric planetPosition(Planet planet, int64_t utcMs);
// Punkt orbity o zadanej anomalii średniej (stopnie), do narysowania elipsy.
Heliocentric planetOrbitPoint(Planet planet, int64_t utcMs, double meanAnomalyDeg);
// Kierunek na planetę widziany z Ziemi.
Equatorial seenFromEarth(const Heliocentric& planet, const Heliocentric& earth);

// Odległość Voyagera 1 od Ziemi w km według modelu z makiety (gdy brak danych z JPL Horizons).
double voyagerModelKm(int64_t utcMs);

}  // namespace tablica
