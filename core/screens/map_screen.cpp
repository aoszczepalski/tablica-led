#include "map_screen.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "../assets/maps_gen.h"
#include "../astro.h"
#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../map_projection.h"
#include "../text.h"
#include "../world_time.h"

namespace tablica {
namespace {

constexpr Rgb kPanel = rgb(0x050505);
constexpr Rgb kIss = rgb(0x7fe7ff);

struct Led {
  int x, y;
};

// Dioda, w której leży punkt (przez wspólny rzut mapy).
Led ledAt(double lon, double lat) {
  const MapPoint p = projectToMap(lon, lat);
  return {static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.y))};
}

void drawMap(Canvas& frame, int month, double sunLat, double sunLon) {
  const int variant = mapVariant();
  const uint8_t* day = gen::kDayMaps[variant][month - 1];
  const uint8_t* night = gen::kNightMap[variant];
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const int i = y * kWidth + x;
      const Daylight light = daylightAt(x, y, sunLat, sunLon);
      Rgb c = gen::kMapPalette[light == Daylight::kNight ? night[i] : day[i]];
      // Zmierzch: kolor dnia przyciemniony o połowę, z lekkim niebieskim.
      if (light == Daylight::kTwilight) {
        c = Rgb{static_cast<uint8_t>(c.r / 2), static_cast<uint8_t>(c.g / 2), static_cast<uint8_t>(c.b / 2 + 6)};
      }
      frame.set(x, y, c);
    }
  }
}

void drawStation(Canvas& frame, int64_t nowMs, const GroundTrack& track) {
  double lat = 0, lon = 0;
  // Ślad: przeszłe 45 minut co 2 minuty, przyszłe 30 minut co 4 minuty.
  for (int m = 2; m <= 45; m += 2) {
    if (!track.subpoint(nowMs - m * kMinuteMs, lat, lon)) continue;
    const Led p = ledAt(lon, lat);
    frame.set(p.x, p.y, rgb(0x1f6f8b));
  }
  for (int m = 4; m <= 30; m += 4) {
    if (!track.subpoint(nowMs + m * kMinuteMs, lat, lon)) continue;
    const Led p = ledAt(lon, lat);
    frame.set(p.x, p.y, rgb(0x174a5c));
  }
  if (!track.subpoint(nowMs, lat, lon)) return;
  const Led p = ledAt(lon, lat);
  frame.rect(p.x - 1, p.y - 1, 3, 3, kIss);
  frame.set(p.x, p.y, rgb(0xffffff));
  const int labelX = p.x + 3 + 13 > 127 ? p.x - 3 - 11 : p.x + 3;
  frame.rect(labelX - 1, p.y - 3, 13, 7, kPanel);
  drawText(frame, labelX, p.y - 2, "ISS", kF3, kIss);
}

}  // namespace

Daylight daylightAt(int x, int y, double sunLatDeg, double sunLonDeg) {
  double lon = 0, latDeg = 0;
  // Poza mapą (przy biegunach w wariantach zwężonych) wygląda jak noc, ale nic tam nie jest rysowane.
  if (!unprojectFromMap(x + 0.5, y + 0.5, lon, latDeg)) return Daylight::kNight;
  const double hourAngle = (lon - sunLonDeg) * kRad;
  const double lat = latDeg * kRad;
  const double sine = std::sin(lat) * std::sin(sunLatDeg * kRad) +
                      std::cos(lat) * std::cos(sunLatDeg * kRad) * std::cos(hourAngle);
  if (sine < std::sin(-6 * kRad)) return Daylight::kNight;
  return sine < 0 ? Daylight::kTwilight : Daylight::kDay;
}

void drawMapScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const GroundTrack* iss, RenderCache* cache) {
  const LocalTime t = toWarsaw(nowMs);
  // Zegar ekranu steruje tylko parami miast i miganiem. Mapa od pierwszej klatki pokazuje bieżącą chwilę.
  const int64_t elapsed = screenMs > 0 ? screenMs : 0;

  // Czas pokazywany przez mapę i zegary, w minutach od północy UTC.
  const int64_t sinceMidnight = nowMs - utcMsFromCivil(t.year, t.month, t.day) + t.offsetMinutes * kMinuteMs;
  // Linia nocy i zegary liczone dla pełnej minuty (jak w makiecie); sekundy i ISS idą na bieżąco.
  const double utcMin = std::floor(static_cast<double>(sinceMidnight) / kMinuteMs) - t.offsetMinutes;

  const double sunLat = -23.44 * std::cos(2 * kPi / 365 * (t.dayOfYear + 10));
  double sunLon = std::fmod(-(utcMin / 60 - 12) * 15 + 540, 360);
  if (sunLon < 0) sunLon += 360;
  sunLon -= 180;

  if (cache == nullptr) {
    drawMap(frame, t.month, sunLat, sunLon);
  } else {
    // Mapa z linią nocy zmienia się raz na minutę, a liczy się długo (8192 diody).
    const int64_t minute = nowMs / kMinuteMs;
    if (cache->mapMinute != minute) {
      drawMap(cache->map, t.month, sunLat, sunLon);
      cache->mapMinute = minute;
    }
    frame.copy(cache->map);
  }
  if (iss != nullptr) drawStation(frame, nowMs, *iss);

  const Led sun = ledAt(sunLon, sunLat);
  frame.rect(sun.x - 1, sun.y - 1, 3, 3, color::kGold);

  // Miasta parami, od najwcześniejszej godziny lokalnej do najpóźniejszej.
  int local[kCityCount];
  int order[kCityCount];
  for (int i = 0; i < kCityCount; ++i) {
    int minute = static_cast<int>(std::floor(utcMin + utcOffsetMinutes(kCities[i].zone, nowMs))) % 1440;
    local[i] = minute < 0 ? minute + 1440 : minute;
    order[i] = i;
  }
  std::sort(order, order + kCityCount,
            [&local](int a, int b) { return local[a] != local[b] ? local[a] < local[b] : a < b; });
  const int step = static_cast<int>(elapsed / kCityPairMs % (kCityCount / 2));
  const int shown[2] = {order[2 * step], order[2 * step + 1]};
  const Rgb blink = elapsed / kBlinkMs % 2 != 0 ? rgb(0xffffff) : color::kGold;
  for (int i = 0; i < kCityCount; ++i) {
    const Led p = ledAt(kCities[i].lon, kCities[i].lat);
    frame.set(p.x, p.y, i == shown[0] || i == shown[1] ? blink : rgb(0x8a8a8a));
  }

  // Zegar w lewym dolnym rogu: tlo w ksztalcie schodka (data wyzej, zegar z sekundnikiem nizej).
  static const char* const weekdays[7] = {"PN", "WT", "SR", "CZ", "PT", "SB", "ND"};
  const std::string date = std::string(weekdays[t.weekday]) + " " + static_cast<char>('0' + t.day / 10) +
                           static_cast<char>('0' + t.day % 10) + "." + static_cast<char>('0' + t.month / 10) +
                           static_cast<char>('0' + t.month % 10);
  const std::string hm = fmtHm(std::floor(utcMin + t.offsetMinutes));
  const std::string sec = fmtSeconds(t.second);
  const int clockW = textWidth(hm, kF5);
  const int secW = textWidth(sec, kF3);
  frame.rect(0, 50, textWidth(date, kF3) + 3, 6, kPanel);
  frame.rect(0, 56, clockW + 2 + secW + 3, 8, kPanel);
  drawText(frame, 1, 51, date, kF3, rgb(0x6a6a6a));
  drawText(frame, 1, 57, hm, kF5, color::kBlue);
  drawText(frame, 1 + clockW + 2, 59, sec, kF3, color::kSeconds);

  // Dwa miasta obok siebie w prawym dolnym rogu, wyrownane do prawej krawedzi.
  std::string names[2], hours[2];
  int widths[2];
  for (int i = 0; i < 2; ++i) {
    names[i] = kCities[shown[i]].name;
    hours[i] = fmtHm(local[shown[i]]);
    widths[i] = textWidth(names[i], kF3) + 2 + textWidth(hours[i], kF3);
  }
  const int total = 1 + widths[0] + 5 + widths[1] + 1;
  int x = 128 - total;
  frame.rect(x, 57, total, 7, kPanel);
  x += 1;
  for (int i = 0; i < 2; ++i) {
    drawText(frame, x, 58, names[i], kF3, color::kAmber);
    drawText(frame, x + textWidth(names[i], kF3) + 2, 58, hours[i], kF3, color::kWhite);
    x += widths[i] + 5;
  }
}

}  // namespace tablica
