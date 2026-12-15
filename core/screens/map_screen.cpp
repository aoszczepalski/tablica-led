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
constexpr Rgb kIssColor = rgb(0xff40d0);  // magenta, jasnosciowo inna niz lad, ocean i snieg

struct Rect {
  int x, y, w, h;
};

bool overlaps(const Rect& a, const Rect& b) {
  return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

struct Led {
  int x, y;
};

// Dioda, w której leży punkt (przez wspólny rzut mapy).
Led ledAt(double lon, double lat) {
  const MapPoint p = projectToMap(lon, lat);
  return {static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.y))};
}

// Sinus wysokości Słońca nad środkiem diody.
double sunSine(int x, int y, double sunLatDeg, double sunLonDeg) {
  double lon = 0, latDeg = 0;
  unprojectFromMap(x + 0.5, y + 0.5, lon, latDeg);
  const double hourAngle = (lon - sunLonDeg) * kRad;
  const double lat = latDeg * kRad;
  return std::sin(lat) * std::sin(sunLatDeg * kRad) + std::cos(lat) * std::cos(sunLatDeg * kRad) * std::cos(hourAngle);
}

double smooth(double t) {
  t = std::min(1.0, std::max(0.0, t));
  return t * t * (3 - 2 * t);
}

struct Rgbf {
  double r, g, b;
};

Rgbf mix(const Rgbf& a, const Rgbf& b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

uint8_t toByte(double v) { return static_cast<uint8_t>(std::min(255.0, std::max(0.0, v + 0.5))); }

// Noc liczona z mapy dziennej tego miesiąca (więc śnieg i lód morski zmieniają się razem z porą roku):
// ocean prawie czarny, ląd bardzo ciemny z odcieniem biomu, śnieg i lód lekko widoczne (śnieg jaśniejszy przy
// większej fazie Księżyca), na lądzie światła miast w trzech poziomach (Black Marble 2016).
Rgbf nightColor(const Rgb& day, uint8_t cls, double moonLight) {
  switch (cls) {
    case gen::kClassVoid:
      return {double(day.r), double(day.g), double(day.b)};
    case gen::kClassOcean:
      return {1, 3, 8};
    case gen::kClassIce:
      return {3 + day.r * 0.10, 5 + day.g * 0.10, 9 + day.b * 0.10};
    case gen::kClassSnow: {
      const double k = 0.55 + 0.45 * moonLight;
      return {(4 + day.r * 0.20) * k, (6 + day.g * 0.20) * k, (10 + day.b * 0.20) * k};
    }
    default:
      return {14 + day.r / 14.0, 17 + day.g / 14.0, 25 + day.b / 14.0};
  }
}

// Światła miast (5.12.2026, decyzja właściciela): świeci tylko ok. 5% diod lądu, wyraźnie. 1 ciepły pomarańcz #b06a18
// (większość), 2 jasny złoty #f0a830, 3 ciepła biel #ffe6b0 tylko dla największych metropolii (tools/mapy/noc.py).
constexpr Rgbf kCityLight[4] = {{0, 0, 0}, {176, 106, 24}, {240, 168, 48}, {255, 230, 176}};

// Granice płynnego zmierzchu (wysokość Słońca): dzień powyżej +1 stopnia, pełna noc poniżej -12 stopni.
constexpr double kDuskStartDeg = 1.0;
constexpr double kDuskEndDeg = -12.0;

void drawMapRows(Canvas& frame, int month, double sunLat, double sunLon, double moonLight, int y0, int y1) {
  const uint8_t* day = gen::kDayMaps[month - 1];
  const double sUp = std::sin(kDuskStartDeg * kRad), sDown = std::sin(kDuskEndDeg * kRad);
  for (int y = y0; y < y1; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const int i = y * kWidth + x;
      const Rgb d = gen::kMapPalette[day[i]];
      const double night = smooth((sUp - sunSine(x, y, sunLat, sunLon)) / (sUp - sDown));
      if (night <= 0) {
        frame.set(x, y, d);
        continue;
      }
      const uint8_t cls = gen::kMapClass[day[i]];
      Rgbf n = nightColor(d, cls, moonLight);
      const int level = (gen::kNightLights[i / 4] >> (2 * (i % 4))) & 3;
      Rgbf c = mix(Rgbf{double(d.r), double(d.g), double(d.b)}, n, night);
      // Lekki niebieski odcień w środku zmierzchu (zero w dzień i w pełnej nocy).
      c.b += 24 * night * (1 - night);
      if (level > 0 && cls != gen::kClassVoid) c = mix(c, kCityLight[level], smooth((night - 0.35) / 0.65));
      frame.set(x, y, Rgb{toByte(c.r), toByte(c.g), toByte(c.b)});
    }
  }
}

void drawMap(Canvas& frame, int month, double sunLat, double sunLon, double moonLight) {
  drawMapRows(frame, month, sunLat, sunLon, moonLight, 0, kHeight);
}

double moonLightAt(int64_t moonMs) { return (1 - std::cos(2 * kPi * moonPhase(moonMs))) / 2; }

Rgb dimmedIss(double k) {
  return Rgb{static_cast<uint8_t>(kIssColor.r * k), static_cast<uint8_t>(kIssColor.g * k),
             static_cast<uint8_t>(kIssColor.b * k)};
}

// Miejsce na napis ISS (prostokat 13x7): obok kropki, a gdy tam nie miesci sie w calosci na ekranie albo
// zahacza o bloki zegara, daty i miast, nad nia albo pod nia. Brak miejsca: bez napisu.
bool placeIssLabel(int x, int y, const Rect* blocks, int blockCount, Rect& out) {
  const Rect candidates[8] = {{x + 2, y - 3, 13, 7},  {x - 14, y - 3, 13, 7}, {x - 6, y - 10, 13, 7},
                              {x - 6, y + 4, 13, 7},  {x + 2, y - 10, 13, 7}, {x - 14, y - 10, 13, 7},
                              {x + 2, y + 4, 13, 7},  {x - 14, y + 4, 13, 7}};
  for (const Rect& c : candidates) {
    if (c.x < 0 || c.y < 0 || c.x + c.w > kWidth || c.y + c.h > kHeight) continue;
    bool free = true;
    for (int i = 0; i < blockCount; ++i) free = free && !overlaps(c, blocks[i]);
    if (free) {
      out = c;
      return true;
    }
  }
  return false;
}

void drawStation(Canvas& frame, int64_t nowMs, const GroundTrack& track, const Rect* blocks, int blockCount,
                 RenderCache* cache) {
  double lat = 0, lon = 0;
  // Ślad: przeszłe 45 minut co 2 minuty, przyszłe 30 minut co 4 minuty. Pod blokami zegara i tak go zakryją.
  // Na tablicy (cache) lista diod odświeża się co kIssTrailRefreshMs, w testach bez cache liczy się zawsze.
  RenderCache::TrailDot local[RenderCache::kIssTrailMax];
  RenderCache::TrailDot* dots = local;
  int count = 0;
  const int64_t key = nowMs / RenderCache::kIssTrailRefreshMs;
  if (cache != nullptr && cache->issTrailKey == key) {
    dots = cache->issTrail;
    count = cache->issTrailCount;
  } else {
    for (int m = 2; m <= 45 && count < RenderCache::kIssTrailMax; m += 2) {
      if (!track.subpoint(nowMs - m * kMinuteMs, lat, lon)) continue;
      const Led p = ledAt(lon, lat);
      local[count++] = {static_cast<int16_t>(p.x), static_cast<int16_t>(p.y), 0};
    }
    for (int m = 4; m <= 30 && count < RenderCache::kIssTrailMax; m += 4) {
      if (!track.subpoint(nowMs + m * kMinuteMs, lat, lon)) continue;
      const Led p = ledAt(lon, lat);
      local[count++] = {static_cast<int16_t>(p.x), static_cast<int16_t>(p.y), 1};
    }
    if (cache != nullptr) {
      for (int i = 0; i < count; ++i) cache->issTrail[i] = local[i];
      cache->issTrailCount = count;
      cache->issTrailKey = key;
    }
  }
  for (int i = 0; i < count; ++i) frame.set(dots[i].x, dots[i].y, dimmedIss(dots[i].future != 0 ? 0.5 : 0.7));
  if (!track.subpoint(nowMs, lat, lon)) return;
  const Led p = ledAt(lon, lat);
  frame.rect(p.x - 1, p.y - 1, 3, 3, kIssColor);
  frame.set(p.x, p.y, rgb(0xffffff));
  Rect label{};
  if (placeIssLabel(p.x, p.y, blocks, blockCount, label)) {
    frame.rect(label.x, label.y, label.w, label.h, kPanel);
    drawText(frame, label.x + 1, label.y + 1, "ISS", kF3, kIssColor);
  }
}

}  // namespace

bool prewarmMap(RenderCache& cache, int64_t nowMs, int rows) {
  const int64_t minute = nowMs / kMinuteMs;
  const int64_t target = nowMs % kMinuteMs >= 15000 ? minute + 1 : minute;  // następną minutę zaczynamy od 15. sekundy
  if (cache.mapMinute == target || cache.mapNextMinute == target) return false;
  if (cache.mapBuildMinute != target) {
    cache.mapBuildMinute = target;
    cache.mapBuildRow = 0;
  }
  const int64_t ms = target * kMinuteMs;
  const SubsolarPoint subsolar = subsolarPoint(ms);
  const int to = std::min(kHeight, cache.mapBuildRow + (rows > 0 ? rows : 1));
  drawMapRows(cache.mapNext, toWarsaw(ms).month, subsolar.latDeg, subsolar.lonDeg, moonLightAt(ms), cache.mapBuildRow, to);
  cache.mapBuildRow = to;
  if (to >= kHeight) {
    cache.mapNextMinute = target;
    cache.mapBuildMinute = RenderCache::kEmpty;
    cache.mapBuildRow = 0;
  }
  return true;
}

SubsolarPoint subsolarPoint(int64_t utcMs) {
  const Equatorial sun = sunPosition(utcMs);
  const double gmst = 280.46061837 + 360.98564736629 * daysSinceJ2000(utcMs);
  double lon = std::fmod(sun.ra / kRad - gmst, 360.0);
  if (lon < -180) lon += 360;
  if (lon >= 180) lon -= 360;
  return {sun.dec / kRad, lon};
}

Daylight daylightAt(int x, int y, double sunLatDeg, double sunLonDeg) {
  const double sine = sunSine(x, y, sunLatDeg, sunLonDeg);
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

  // Punkt podsłoneczny z sunPosition (astro.cpp): z równaniem czasu i prawdziwą deklinacją, dla pełnej minuty.
  const SubsolarPoint subsolar = subsolarPoint(nowMs / kMinuteMs * kMinuteMs);
  const double sunLat = subsolar.latDeg, sunLon = subsolar.lonDeg;

  // Oświetlenie tarczy Księżyca 0-1 (dla jasności śniegu w nocy), liczone tylko przy rysowaniu mapy.
  // Dla pełnej minuty, tak jak linia nocy (mapa z pamięcią i bez niej ma wyjść taka sama).
  const int64_t moonMs = nowMs / kMinuteMs * kMinuteMs;
  const auto moonLight = [moonMs] { return (1 - std::cos(2 * kPi * moonPhase(moonMs))) / 2; };

  if (cache == nullptr) {
    drawMap(frame, t.month, sunLat, sunLon, moonLight());
  } else {
    // Mapa z linią nocy zmienia się raz na minutę, a liczy się długo (8192 diody).
    const int64_t minute = nowMs / kMinuteMs;
    if (cache->mapMinute != minute) {
      if (cache->mapNextMinute == minute) {  // gotowa z wyprzedzeniem: samo kopiowanie
        cache->map.copy(cache->mapNext);
      } else {
        drawMap(cache->map, t.month, sunLat, sunLon, moonLight());
        ++cache->mapFullBuilds;
      }
      cache->mapMinute = minute;
    }
    frame.copy(cache->map);
  }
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

  // Układ bloków: data i zegar w lewym dolnym rogu (tło w kształcie schodka), dwa miasta w prawym dolnym.
  static const char* const weekdays[7] = {"PN", "WT", "SR", "CZ", "PT", "SB", "ND"};
  const std::string date = std::string(weekdays[t.weekday]) + " " + static_cast<char>('0' + t.day / 10) +
                           static_cast<char>('0' + t.day % 10) + "." + static_cast<char>('0' + t.month / 10) +
                           static_cast<char>('0' + t.month % 10);
  const std::string hm = fmtHm(std::floor(utcMin + t.offsetMinutes));
  const std::string sec = fmtSeconds(t.second);
  const int clockW = textWidth(hm, kF5);
  const int secW = textWidth(sec, kF3);
  std::string names[2], hours[2];
  int widths[2];
  for (int i = 0; i < 2; ++i) {
    names[i] = kCities[shown[i]].name;
    hours[i] = fmtHm(local[shown[i]]);
    widths[i] = textWidth(names[i], kF3) + 2 + textWidth(hours[i], kF3);
  }
  const int total = 1 + widths[0] + 5 + widths[1] + 1;
  const Rect blocks[3] = {{0, 50, textWidth(date, kF3) + 3, 6},
                          {0, 56, clockW + 2 + secW + 3, 8},
                          {128 - total, 57, total, 7}};

  if (iss != nullptr) drawStation(frame, nowMs, *iss, blocks, 3, cache);

  const Led sun = ledAt(sunLon, sunLat);
  frame.rect(sun.x - 1, sun.y - 1, 3, 3, color::kGold);

  const Rgb blink = elapsed / kBlinkMs % 2 != 0 ? rgb(0xffffff) : color::kGold;
  for (int i = 0; i < kCityCount; ++i) {
    const Led p = ledAt(kCities[i].lon, kCities[i].lat);
    frame.set(p.x, p.y, i == shown[0] || i == shown[1] ? blink : rgb(0x8a8a8a));
  }

  for (const Rect& b : blocks) frame.rect(b.x, b.y, b.w, b.h, kPanel);
  drawText(frame, 1, 51, date, kF3, color::kBeige);
  drawText(frame, 1, 57, hm, kF5, color::kBlue);
  drawText(frame, 1 + clockW + 2, 59, sec, kF3, color::kSeconds);
  int x = 128 - total + 1;
  for (int i = 0; i < 2; ++i) {
    drawText(frame, x, 58, names[i], kF3, color::kAmber);
    drawText(frame, x + textWidth(names[i], kF3) + 2, 58, hours[i], kF3, color::kWhite);
    x += widths[i] + 5;
  }
}

}  // namespace tablica
