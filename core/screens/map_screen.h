#pragma once
// Mapa świata (makieta F2, zrodla_js/mapa.js): dzień i noc, Słońce, ISS, miasta i zegary.
#include <cstdint>

#include "../framebuffer.h"
#include "../render_cache.h"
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

// Punkt, nad którym Słońce stoi w zenicie (znacznik Słońca i linia nocy na mapie). Z sunPosition, więc z równaniem czasu
// i prawdziwą deklinacją. Długość w stopniach (-180, 180), dodatnia na wschód.
struct SubsolarPoint {
  double latDeg, lonDeg;
};
SubsolarPoint subsolarPoint(int64_t utcMs);

// Składa z wyprzedzeniem mapę na bieżącą minutę (od 15. sekundy: na następną) po `rows` wierszy na wywołanie, do bufora
// cache.mapNext. Zwraca true, gdy zrobiła kawałek pracy (false: nic do zrobienia). Ten sam obraz co bezpośrednie rysowanie.
bool prewarmMap(RenderCache& cache, int64_t nowMs, int rows);

constexpr int kCityPairMs = 10000;
constexpr int kBlinkMs = 500;

// Stopień oświetlenia diody (kolumna, wiersz) przy Słońcu w zenicie nad podanym punktem.
enum class Daylight : uint8_t { kDay = 0, kTwilight, kNight };
Daylight daylightAt(int x, int y, double sunLatDeg, double sunLonDeg);

// Bez animacji startowej. screenMs steruje tylko parami miast i miganiem.
// iss == nullptr: stacji nie rysujemy (brak orbity albo za stara).
void drawMapScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const GroundTrack* iss, RenderCache* cache = nullptr);

}  // namespace tablica
