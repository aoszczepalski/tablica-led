#pragma once
// Orbita satelity z dwóch linii TLE, model SGP4 dla niskich orbit (okres poniżej 225 minut, jak ISS).
// Wzory: Spacetrack Report #3 w wersji poprawionej przez Vallado i in. (2006), stałe WGS-72.
#include <cstdint>
#include <string_view>

namespace tablica {

class Sgp4 {
 public:
  // false, gdy linie są uszkodzone (długość, suma kontrolna, zakresy) albo orbita jest zbyt wysoka.
  bool init(std::string_view line1, std::string_view line2);
  bool valid() const { return valid_; }
  // Chwila, dla której podano elementy orbity (UTC).
  int64_t epochMs() const { return epochMs_; }

  // Położenie w km w układzie TEME, minuty liczone od epoki. false, gdy model się rozsypał.
  bool positionTeme(double minutes, double out[3]) const;
  // Punkt na Ziemi pod satelitą: szerokość i długość geograficzna w stopniach.
  bool subpoint(int64_t utcMs, double& latDeg, double& lonDeg) const;

 private:
  bool valid_ = false;
  int64_t epochMs_ = 0;
  // Elementy z TLE.
  double bstar_ = 0, ecco_ = 0, argpo_ = 0, inclo_ = 0, mo_ = 0, no_ = 0, nodeo_ = 0;
  // Stałe policzone raz przy wczytaniu.
  bool simple_ = false;
  double aycof_ = 0, con41_ = 0, cc1_ = 0, cc4_ = 0, cc5_ = 0, d2_ = 0, d3_ = 0, d4_ = 0, delmo_ = 0,
         eta_ = 0, argpdot_ = 0, omgcof_ = 0, sinmao_ = 0, t2cof_ = 0, t3cof_ = 0, t4cof_ = 0, t5cof_ = 0,
         x1mth2_ = 0, x7thm1_ = 0, mdot_ = 0, nodedot_ = 0, xlcof_ = 0, xmcof_ = 0, nodecf_ = 0;
};

}  // namespace tablica
