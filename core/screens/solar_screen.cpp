#include "solar_screen.h"

#include <cmath>
#include <string>
#include <vector>

#include "../astro.h"
#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../text.h"
#include "sky_screen.h"

namespace tablica {
namespace {

constexpr int kSunX = 64, kSunY = 32;
constexpr double kTilt = 0.46;  // pochylenie widoku

struct PlanetStyle {
  const char* name;
  const char* shortName;  // nullptr = nie wymieniana w "WIDAC:"
  double radius;          // promień orbity w diodach, nie w skali
  Rgb color;
  int size;
  bool labelled;
};

const PlanetStyle kStyles[kPlanetCount] = {
    {"MERKURY", "MER", 8.5, rgb(0xb4b4b4), 1, false}, {"WENUS", "WEN", 13, rgb(0xf0e0a0), 1, false},
    {"ZIEMIA", nullptr, 17.5, rgb(0x3c8cff), 1, true}, {"MARS", "MAR", 22.5, rgb(0xff5a3c), 1, false},
    {"JOWISZ", "JOW", 31, rgb(0xffb46e), 3, true},     {"SATURN", "SAT", 40, rgb(0xe6c878), 2, true},
    {"URAN", nullptr, 49, rgb(0x78e6e6), 1, true},     {"NEPTUN", nullptr, 57, rgb(0x5a78ff), 1, true},
};

struct Point {
  double x, y;
};

// Z położenia na orbicie do diod: odległość wyświetlana = promień * r/a, więc widać mimośród.
Point onScreen(const Heliocentric& p, double radius) {
  const double r = std::hypot(p.x, p.y);
  const double scale = radius * r / p.a;
  const double angle = std::atan2(p.y, p.x);
  return {kSunX + scale * std::cos(angle), kSunY - scale * kTilt * std::sin(angle)};
}

int nearest(double v) { return static_cast<int>(roundHalfUp(v)); }

struct Box {
  int x, y, w, h;
};

bool blocked(const Box& b, const std::vector<Box>& taken) {
  // Pas nagłówka i pas na dole zostają wolne.
  if (b.x < 0 || b.y < 7 || b.x + b.w > kWidth || b.y + b.h > 58) return true;
  for (const Box& q : taken) {
    if (b.x < q.x + q.w && q.x < b.x + b.w && b.y < q.y + q.h && q.y < b.y + b.h) return true;
  }
  return false;
}

struct Marker {
  int planet, x, y;
};

// Podpisy w pierwszym wolnym miejscu z listy, żeby nic się nie nakładało.
void drawLabels(Canvas& frame, const std::vector<Marker>& markers) {
  std::vector<Box> taken{{kSunX - 4, kSunY - 3, 9, 7}};
  for (const Marker& m : markers) {
    const int s = kStyles[m.planet].size;
    taken.push_back({m.x - 1, m.y - 1, s + 2, s + 2});
  }
  for (const Marker& m : markers) {
    const PlanetStyle& style = kStyles[m.planet];
    if (!style.labelled) continue;
    const int s = style.size, x = m.x, y = m.y;
    const int w = textWidth(style.name, kF3);
    const int half = w >> 1;
    const int candidates[][2] = {
        {x + s + 2, y - 2},    {x - w - 2, y - 2},    {x - half, y - 7},  {x - half, y + s + 2},
        {x + s + 2, y - 7},    {x - w - 2, y + 2},    {x + s + 2, y + 2}, {x - w - 2, y - 7},
        {x - half, y - 9},     {x - half, y + s + 4}, {x - w - 2, y + 5}, {x - w - 2, y - 9},
        {x - w + 2, y + 4},    {x - w + 2, y - 8},    {x - w - 2, y + 7}, {x - w - 2, y - 11},
        {x - w + 2, y + 7}};
    for (const auto& c : candidates) {
      const Box b{c[0] - 1, c[1] - 1, w + 2, 7};
      if (blocked(b, taken)) continue;
      taken.push_back(b);
      drawText(frame, c[0], c[1], style.name, kF3, style.color);
      break;
    }
  }
}

void drawSystem(Canvas& frame, int64_t ms, Heliocentric (&positions)[kPlanetCount]) {
  for (int i = 0; i < kPlanetCount; ++i) {
    const auto planet = static_cast<Planet>(i);
    int steps = nearest(kStyles[i].radius * 8);
    if (steps < 48) steps = 48;
    const Rgb c = planet == Planet::kEarth ? rgb(0x1a2440) : rgb(0x1e1e28);
    for (int k = 0; k < steps; ++k) {
      const Point p = onScreen(planetOrbitPoint(planet, ms, -180 + 360.0 * k / steps), kStyles[i].radius);
      frame.set(nearest(p.x), nearest(p.y), c);
    }
  }

  // Słońce 5x5 z poświatą.
  for (int y = -3; y <= 3; ++y) {
    for (int x = -4; x <= 4; ++x) {
      const double d = std::hypot(x, y * 1.15);
      if (d < 3.6 && d >= 2.6) frame.set(kSunX + x, kSunY + y, rgb(0x5a3a00));
    }
  }
  frame.rect(kSunX - 1, kSunY - 2, 3, 5, color::kGold);
  frame.rect(kSunX - 2, kSunY - 1, 5, 3, color::kGold);
  frame.set(kSunX, kSunY, rgb(0xfff4c0));

  std::vector<Marker> markers;
  for (int i = 0; i < kPlanetCount; ++i) {
    const auto planet = static_cast<Planet>(i);
    const PlanetStyle& style = kStyles[i];
    positions[i] = planetPosition(planet, ms);
    const Point p = onScreen(positions[i], style.radius);
    const int x = nearest(p.x - (style.size - 1) / 2.0);
    const int y = nearest(p.y - (style.size - 1) / 2.0);
    if (planet == Planet::kJupiter) {
      frame.rect(x, y, 3, 3, style.color);
      frame.rect(x, y + 1, 3, 1, rgb(0xc8824a));
      frame.set(x + 1, y + 1, rgb(0xffd2a0));
    } else if (planet == Planet::kSaturn) {
      frame.rect(x, y, 2, 2, style.color);
      frame.set(x - 1, y + 1, rgb(0x8c7848));
      frame.set(x + 2, y, rgb(0x8c7848));
    } else {
      frame.rect(x, y, style.size, style.size, style.color);
    }
    markers.push_back({i, x, y});
  }
  drawLabels(frame, markers);
}

std::string groupedKm(double km) {
  const std::string digits = toFixed(roundHalfUp(km), 0);
  std::string out;
  for (std::size_t i = 0; i < digits.size(); ++i) {
    if (i > 0 && (digits.size() - i) % 3 == 0) out += ' ';
    out += digits[i];
  }
  return out + " KM";
}

// Planety widoczne tej nocy: powyżej 10 st. (Merkury 5 st.) przy Słońcu poniżej -8 st.
// Zwraca kolumnę, w której zacząłby się następny napis listy.
int drawVisible(Canvas& frame, int64_t afternoonMs, const Heliocentric (&positions)[kPlanetCount], double lat,
                 double lon) {
  int x = drawText(frame, 0, 59, "WIDAC:", kF3, color::kBeige) + 3;
  bool any = false;
  const Heliocentric& earth = positions[static_cast<int>(Planet::kEarth)];
  for (int i = 0; i < kPlanetCount; ++i) {
    if (kStyles[i].shortName == nullptr) continue;
    const Equatorial direction = seenFromEarth(positions[i], earth);
    const double minimum = static_cast<Planet>(i) == Planet::kMercury ? 5 : 10;
    for (int m = 0; m <= 18 * 60; m += 15) {
      const int64_t t = afternoonMs + m * kMinuteMs;
      if (sunAltitude(lat, lon, t) < -8 && horizontalOf(direction, lat, lon, t).altitude > minimum) {
        x += drawText(frame, x, 59, kStyles[i].shortName, kF3, kStyles[i].color) + 4;
        any = true;
        break;
      }
    }
  }
  if (!any) x += drawText(frame, x, 59, "BRAK PLANET", kF3, color::kBeige);
  return x;
}

// Zegar w prawym dolnym rogu. Sekundy znikają, gdy za listą (kolumna listNext) nie ma na nie miejsca
// z zapasem 2 diod.
void drawClock(Canvas& frame, int64_t nowMs, int listNext, bool dateOnly) {
  const LocalTime t = toWarsaw(nowMs);
  if (dateOnly) {  // maszyna czasu: data zamiast zegara (RRRR MIE DD, polskie skróty miesięcy bez ogonków)
    static const char* const months[12] = {"STY", "LUT", "MAR", "KWI", "MAJ", "CZE", "LIP", "SIE", "WRZ", "PAZ", "LIS", "GRU"};
    const std::string date = std::to_string(t.year) + " " + months[t.month - 1] + " " + (t.day < 10 ? "0" : "") + std::to_string(t.day);
    drawTextRight(frame, kWidth - 1, 59, date, kF3, color::kBlue);
    return;
  }
  const std::string time = fmtHm(t.hour * 60 + t.minute);
  const std::string seconds = fmtSeconds(t.second);
  const int timeWidth = textWidth(time, kF3);
  const int fullWidth = timeWidth + 1 + textWidth(seconds, kF3);  // razem jak jeden napis
  const int start = kWidth - fullWidth;
  if (listNext + 2 + fullWidth <= kWidth) {
    drawText(frame, start, 59, time, kF3, color::kBlue);
    drawText(frame, start + timeWidth + 1, 59, seconds, kF3, color::kSeconds);
  } else {
    drawTextRight(frame, kWidth - 1, 59, time, kF3, color::kBlue);
  }
}

}  // namespace

namespace {

constexpr double kVoyagerRateWindowS = 1800;  // połowa okna różnicy centralnej dla prędkości modelu
constexpr double kVoyagerMinRateKmS = 5;       // najmniejsza prędkość radialna używana do czasu rozkładania korekty
constexpr int64_t kVoyagerBackwardMs = 5000;

double modelRateKmS(int64_t ms) {
  const int64_t w = static_cast<int64_t>(kVoyagerRateWindowS * 1000);
  return (voyagerModelKm(ms + w) - voyagerModelKm(ms - w)) / (2 * kVoyagerRateWindowS);
}

// Wartość z kotwicy: pomiar + prędkość z pomiaru * dt + część modelu, która nie jest prostą (model(t) - model(tf) - v_modelu * dt).
// Prędkość z pomiaru 0 oznacza brak (pole kms nie przyszło): wtedy prędkość modelu, czyli sam model przesunięty.
double anchoredKm(const VoyagerCounter& c, int64_t nowMs) {
  const double dt = static_cast<double>(nowMs - c.fixTimeMs) / 1000.0;
  const double rate = c.fixKms != 0 ? c.fixKms : c.modelRateAtFix;
  return c.fixKm + rate * dt + (voyagerModelKm(nowMs) - c.modelAtFix - c.modelRateAtFix * dt);
}

double rawKm(const VoyagerCounter& c, int64_t nowMs) { return c.anchored ? anchoredKm(c, nowMs) : voyagerModelKm(nowMs); }

double carryAt(const VoyagerCounter& c, int64_t nowMs) {
  if (c.carryDurationS <= 0) return 0;
  const double left = 1 - static_cast<double>(nowMs - c.carryStartMs) / 1000.0 / c.carryDurationS;
  return left > 0 ? c.carryKm * left : 0;
}

void setAnchor(VoyagerCounter& c, const VoyagerFix& fix, bool anchored) {
  c.anchored = anchored;
  if (!anchored) return;
  c.fixTimeMs = fix.timeMs;
  c.fixKm = fix.km;
  c.fixKms = fix.kmPerSecond;
  c.modelAtFix = voyagerModelKm(fix.timeMs);
  c.modelRateAtFix = modelRateKmS(fix.timeMs);
}

}  // namespace

bool voyagerFixUsable(const VoyagerFix& fix, int64_t nowMs) {
  if (fix.timeMs == kNoTime || std::isnan(fix.km)) return false;
  const int64_t age = nowMs - fix.timeMs;
  return age > -kVoyagerFixMaxDays * kDayMs && age < kVoyagerFixMaxDays * kDayMs;
}

double voyagerDistanceKm(const BoardData& data, int64_t nowMs) {
  VoyagerCounter c;
  setAnchor(c, data.voyager, voyagerFixUsable(data.voyager, nowMs));
  return rawKm(c, nowMs);
}

double voyagerCounterKm(const BoardData& data, int64_t nowMs, VoyagerCounter& c) {
  const VoyagerFix& fix = data.voyager;
  const bool usable = voyagerFixUsable(fix, nowMs);
  if (!c.started || nowMs < c.lastMs - kVoyagerBackwardMs) {
    c = VoyagerCounter();
    c.started = true;
    setAnchor(c, fix, usable);
  } else if (usable != c.anchored ||
             (usable && (fix.timeMs != c.fixTimeMs || fix.km != c.fixKm || fix.kmPerSecond != c.fixKms))) {
    // Zmiana źródła: nowy pomiar, pomiar wygasł albo pierwszy po samym modelu. Liczymy, co pokazałby stary,
    // i oddajemy różnicę płynnie: przy połowie prędkości licznika, a gdy różnica ma inny znak, przy półtorej.
    const double previous = rawKm(c, nowMs) + carryAt(c, nowMs);
    setAnchor(c, fix, usable);
    const double rate = std::fmax(kVoyagerMinRateKmS, std::fabs(usable && c.fixKms != 0 ? c.fixKms : modelRateKmS(nowMs)));
    c.carryKm = previous - rawKm(c, nowMs);
    c.carryStartMs = nowMs;
    c.carryDurationS = 2 * std::fabs(c.carryKm) / rate;
  }
  double km = rawKm(c, nowMs) + carryAt(c, nowMs);
  if (km < c.lastKm) km = c.lastKm;  // strażnik: licznik nigdy nie cofa się (czas wstecz o więcej niż 5 s zaczął od nowa wyżej)
  c.lastMs = nowMs > c.lastMs ? nowMs : c.lastMs;
  c.lastKm = km;
  return km;
}

namespace {

// Układ planet i lista widocznych: zależą tylko od wieczoru. Zwraca koniec listy.
int drawSolarEvening(Canvas& frame, int64_t evening, const Settings& settings) {
  const LocalTime day = toWarsaw(evening);
  const int64_t planetsAt = utcMsFromCivil(day.year, day.month, day.day, 21);

  Heliocentric positions[kPlanetCount];
  drawSystem(frame, planetsAt, positions);
  drawText(frame, 0, 0, "VOYAGER 1", kF3, color::kBeige);
  return drawVisible(frame, utcMsFromCivil(day.year, day.month, day.day, 14), positions, settings.latitude,
                     settings.longitude);
}

}  // namespace

void drawSolarScreen(Canvas& frame, int64_t nowMs, const BoardData& data, const Settings& settings,
                     RenderCache* cache) {
  const int64_t evening = eveningOf(nowMs);
  int listNext = 0;
  if (cache == nullptr) {
    listNext = drawSolarEvening(frame, evening, settings);
  } else {
    if (cache->solarEvening != evening) {
      cache->solar.clear();
      cache->solarListNext = drawSolarEvening(cache->solar, evening, settings);
      cache->solarEvening = evening;
    }
    frame.copy(cache->solar);
    listNext = cache->solarListNext;
  }

  const int64_t inSecond = nowMs % 1000;
  const int64_t wholeSecond = nowMs - (inSecond < 0 ? inSecond + 1000 : inSecond);
  drawTextRight(frame, 127, 0, groupedKm(cache != nullptr ? voyagerCounterKm(data, wholeSecond, cache->voyager)
                                         : voyagerDistanceKm(data, wholeSecond)), kF3, color::kWhite);
  drawClock(frame, nowMs, listNext, settings.timeShifted);
}

}  // namespace tablica
