#include "map_screen.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "../assets/maps_gen.h"
#include "../astro.h"
#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../text.h"
#include "../world_time.h"

namespace tablica {
namespace {

constexpr double kDegreesPerLed = 2.8125;
constexpr Rgb kPanel = rgb(0x050505);
constexpr Rgb kIss = rgb(0x7fe7ff);

struct Led {
  int x, y;
};

Led ledAt(double lon, double lat) {
  const double wrapped = std::fmod(std::fmod(lon + 540, 360) + 360, 360);
  return {static_cast<int>(std::floor(wrapped / kDegreesPerLed)),
          static_cast<int>(std::floor((90 - lat) / kDegreesPerLed))};
}

void drawMap(Canvas& frame, int month, double sunLat, double sunLon) {
  const uint8_t* day = gen::kDayMaps[month - 1];
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const int i = y * kWidth + x;
      const Daylight light = daylightAt(x, y, sunLat, sunLon);
      Rgb c = gen::kMapPalette[light == Daylight::kNight ? gen::kNightMap[i] : day[i]];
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
  const double hourAngle = (-180 + (x + 0.5) * kDegreesPerLed - sunLonDeg) * kRad;
  const double lat = (90 - (y + 0.5) * kDegreesPerLed) * kRad;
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

  // Ramka w kształcie litery L na Pacyfiku: nie zasłania lądu.
  const std::string date = {static_cast<char>('0' + t.day / 10), static_cast<char>('0' + t.day % 10), '.',
                            static_cast<char>('0' + t.month / 10), static_cast<char>('0' + t.month % 10)};
  // Sekundy obok daty; górna część ramki rozszerza się, żeby je zmieścić.
  const int secondsX = 1 + textWidth(date, kF3) + 3;
  frame.rect(0, 29, std::max(28, secondsX + textWidth(":00", kF3) + 2), 14, kPanel);
  frame.rect(0, 43, 37, 13, kPanel);
  drawText(frame, 1, 30, fmtHm(std::floor(utcMin + t.offsetMinutes)), kF5, color::kBlue);
  drawText(frame, 1, 38, date, kF3, rgb(0x6a6a6a));
  drawText(frame, secondsX, 38, fmtSeconds(t.second), kF3, color::kSeconds);
  for (int row = 0; row < 2; ++row) {
    const int city = shown[row];
    const int y = 44 + row * 6;
    drawText(frame, 1, y, kCities[city].name, kF3, color::kAmber);
    drawTextRight(frame, 36, y, fmtHm(local[city]), kF3, color::kWhite);
  }
}

}  // namespace tablica
