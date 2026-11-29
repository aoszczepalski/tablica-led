#pragma once
// Mapa świata (makieta F2, zrodla_js/mapa.js): dzień i noc, Słońce, ISS, miasta i zegary.
#include <cstdint>

#include "../framebuffer.h"
#include "../sgp4.h"

namespace tablica {

// Skąd brać punkt pod stacją ISS. Normalnie SGP4 z TLE, w testach zgodności model z makiety.
class GroundTrack {
 public:
  virtual bool subpoint(int64_t utcMs, double& latDeg, double& lonDeg) const = 0;

 protected:
  ~GroundTrack() = default;
};

class Sgp4Track final : public GroundTrack {
 public:
  explicit Sgp4Track(const Sgp4& orbit) : orbit_(orbit) {}
  bool subpoint(int64_t utcMs, double& latDeg, double& lonDeg) const override {
    return orbit_.subpoint(utcMs, latDeg, lonDeg);
  }

 private:
  const Sgp4& orbit_;
};

// Czas animacji startowej: linia nocy "dojeżdża" z miejsca sprzed 3 godzin.
constexpr int kMapIntroMs = 3200;
constexpr int kCityPairMs = 4000;
constexpr int kBlinkMs = 500;

// Stopień oświetlenia diody (kolumna, wiersz) przy Słońcu w zenicie nad podanym punktem.
enum class Daylight : uint8_t { kDay = 0, kTwilight, kNight };
Daylight daylightAt(int x, int y, double sunLatDeg, double sunLonDeg);

// iss == nullptr: stacji nie rysujemy (brak orbity albo za stara).
void drawMapScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const GroundTrack* iss);

}  // namespace tablica
