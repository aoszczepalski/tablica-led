#include "sky_screen.h"

#include <cmath>
#include <string>

#include "../assets/moon_gen.h"
#include "../astro.h"
#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../sky_rating.h"
#include "../symbols.h"
#include "../text.h"

namespace tablica {
namespace {

constexpr Rgb kRiseGold = color::kGold;
constexpr Rgb kLayer = rgb(0x8fa3b8);
constexpr Rgb kLayerBack = rgb(0x1c2026);
constexpr int kMoonCx = 16, kMoonCy = 16;
constexpr double kMoonRadius = 15.5;
constexpr int kSupersample = 4;
// Wysokość, od której Księżyc uznajemy za wzeszły, i Słońce za wschodzące.
constexpr double kMoonHorizon = 0.13;
constexpr double kSunHorizon = -0.833;
constexpr double kAstronomicalNight = -18;

std::string clockText(int64_t ms) {
  if (ms == kNoTime) return "--:--";
  const LocalTime t = toWarsaw(ms);
  // Zaokrąglenie do pełnej minuty, jak w makiecie.
  return fmtHm(t.hour * 60 + t.minute + t.second / 60.0);
}

struct MoonState {
  double phaseAngle;    // kąt fazowy
  double illumination;  // oświetlona część tarczy, 0-1
  double limbAngle;     // położenie jasnego brzegu względem północy
  double parallactic;   // obrót tarczy widziany z miejsca obserwacji
  bool waxing;
};

MoonState moonState(int64_t ms, double lat, double lon) {
  const Equatorial moon = moonPosition(ms);
  const Equatorial sun = sunPosition(ms);
  const double cosElongation = std::sin(sun.dec) * std::sin(moon.dec) +
                               std::cos(sun.dec) * std::cos(moon.dec) * std::cos(sun.ra - moon.ra);
  const double elongation = std::acos(cosElongation < -1 ? -1 : cosElongation > 1 ? 1 : cosElongation);
  MoonState s{};
  s.phaseAngle = kPi - elongation;
  s.illumination = (1 + std::cos(s.phaseAngle)) / 2;
  s.limbAngle = std::atan2(std::cos(sun.dec) * std::sin(sun.ra - moon.ra),
                           std::sin(sun.dec) * std::cos(moon.dec) -
                               std::cos(sun.dec) * std::sin(moon.dec) * std::cos(sun.ra - moon.ra));
  const double hourAngle = horizontalOf(moon, lat, lon, ms).hourAngle;
  s.parallactic = std::atan2(std::sin(hourAngle), std::tan(lat * kRad) * std::cos(moon.dec) -
                                                      std::sin(moon.dec) * std::cos(hourAngle));
  s.waxing = moonPhase(ms) < 0.5;
  return s;
}

double albedoAt(double tx, double ty) {
  const auto index = [](double v) {
    const int i = static_cast<int>(std::floor((v + 1) / 2 * gen::kMoonSize));
    return i < 0 ? 0 : i >= gen::kMoonSize ? gen::kMoonSize - 1 : i;
  };
  return gen::kMoonAlbedo[index(ty) * gen::kMoonSize + index(tx)] / 255.0;
}

uint8_t channel(double v) { return static_cast<uint8_t>(roundHalfUp(v < 255 ? v : 255)); }

// Tarcza obrócona tak, jak widać ją z miejsca obserwacji (zenit u góry), 4x4 próbki na diodę.
void drawMoon(Canvas& frame, const MoonState& m) {
  const double brightAxis = m.limbAngle - m.parallactic;
  const double bx = -std::sin(brightAxis), by = -std::cos(brightAxis);
  const double si = std::sin(m.phaseAngle), ci = std::cos(m.phaseAngle);
  const double earthshine = m.illumination < 0.4 ? 0.03 : 0;
  for (int py = 0; py < 33; ++py) {
    for (int px = 0; px < 33; ++px) {
      double sum = 0;
      int inside = 0;
      for (int sy = 0; sy < kSupersample; ++sy) {
        for (int sx = 0; sx < kSupersample; ++sx) {
          const double x = (px + (sx + 0.5) / kSupersample - kMoonCx) / kMoonRadius;
          const double y = (py + (sy + 0.5) / kSupersample - kMoonCy) / kMoonRadius;
          const double rr = x * x + y * y;
          if (rr >= 1) continue;
          ++inside;
          const double nz = std::sqrt(1 - rr);
          const double rho = std::sqrt(rr);
          const double theta = std::atan2(-x, -y) + m.parallactic;
          const double albedo = albedoAt(-rho * std::sin(theta), -rho * std::cos(theta));
          const double mu0 = (x * bx + y * by) * si + nz * ci;
          double v;
          if (mu0 > 0) {
            // Oświetlenie Lommela-Seeligera z miękkim przejściem przy granicy cienia.
            v = albedo * 2 * mu0 / (mu0 + nz);
            v *= 0.75 + 0.25 * (mu0 * 4 < 1 ? mu0 * 4 : 1);
            if (v > 1) v = 1;
          } else {
            v = albedo * earthshine;
          }
          sum += v;
        }
      }
      if (inside == 0) continue;
      const double v = sum / (kSupersample * kSupersample);
      if (v < 0.035) {
        if (earthshine > 0) {
          const double ratio = v / (earthshine > 0.01 ? earthshine : 0.01);
          const auto e = static_cast<int>(roundHalfUp(9 + 30 * (ratio < 1 ? ratio : 1)));
          frame.set(px, py,
                    {static_cast<uint8_t>(e), static_cast<uint8_t>(e), static_cast<uint8_t>(e + 6)});
        }
        continue;
      }
      const double g = std::pow(v, 0.85);
      frame.set(px, py, {channel(250 * g), channel(242 * g), channel(214 * g)});
    }
  }
}

void drawCentred(Canvas& frame, int y, const std::string& text, Rgb c) {
  const auto x = static_cast<int>(roundHalfUp(kMoonCx - textWidth(text, kF3) / 2.0));
  drawText(frame, x > 0 ? x : 0, y, text, kF3, c);
}

void drawMoonColumn(Canvas& frame, int64_t nowMs, const MoonState& m, double lat, double lon) {
  drawMoon(frame, m);
  const double lit = m.illumination;
  const char* name = lit < 0.03   ? "NOW"
                     : lit > 0.97 ? "PELNIA"
                     : lit < 0.42 ? "SIERP"
                     : lit < 0.58 ? "KWADRA"
                                  : "GARB";
  drawCentred(frame, 35, name, color::kWhite);
  const char* trend = lit > 0.97 || lit < 0.03 ? "" : m.waxing ? "ROSN" : "MAL";
  drawCentred(frame, 41, toFixed(roundHalfUp(lit * 100), 0) + "% " + trend, rgb(0xd8cf9a));

  // Najbliższy wschód albo zachód Księżyca, szukany co 6 minut przez 26 godzin.
  const bool up = moonAltitude(lat, lon, nowMs) > kMoonHorizon;
  int64_t event = kNoTime;
  bool previous = false;
  for (int minute = 0; minute <= 26 * 60; minute += 6) {
    const bool above = moonAltitude(lat, lon, nowMs + minute * kMinuteMs) > kMoonHorizon;
    if (minute > 0 && above != previous) {
      event = nowMs + minute * kMinuteMs;
      break;
    }
    previous = above;
  }
  const std::string time = clockText(event);
  const auto x = static_cast<int>(roundHalfUp(kMoonCx - (textWidth(time, kF3) + 7) / 2.0));
  drawArrow(frame, x, 48, up ? -1 : 1, color::kGreen, color::kOrange, color::kGray);
  drawText(frame, x + 7, 47, time, kF3, up ? color::kOrange : color::kGreen);
}

Rgb scoreColor(int score) { return score >= 4 ? color::kGreen : score >= 3 ? color::kYellow : color::kRed; }

// Znak oceny w kolumnie x 72-74 (za najdłuższą etykietą, przed wartością), czytelny także bez koloru:
// zielony: pełny kwadrat 3x3, żółty: kreska, czerwony: krzyżyk. Inny kolor (brak prognozy): bez znaku.
void drawRatingMark(Canvas& frame, int y, Rgb c) {
  constexpr int kX = 72;
  if (c == color::kGreen) {
    frame.rect(kX, y + 1, 3, 3, c);
  } else if (c == color::kYellow) {
    frame.rect(kX, y + 2, 3, 1, c);
  } else if (c == color::kRed) {
    frame.set(kX, y + 1, c);
    frame.set(kX + 2, y + 1, c);
    frame.set(kX + 1, y + 2, c);
    frame.set(kX, y + 3, c);
    frame.set(kX + 2, y + 3, c);
  }
}

void drawRow(Canvas& frame, int y, const char* label, const std::string& value, Rgb c) {
  drawText(frame, 37, y, label, kF3, color::kBeige);
  drawTextRight(frame, 127, y, value, kF3, c);
  drawRatingMark(frame, y, c);
}

// Ikona obecnej pogody (ekran widać tylko nocą). Burzę zgłasza kod WMO, resztę liczymy z prognozy.
const char* weatherIcon(const NightPoint& w, const SkyRating& r) {
  if (w.code >= 95) return "storm";
  if (w.precipitation > 0.1) return w.temp <= 0.5 ? "snow" : "rain";
  if (r.fog) return "fog";
  if (r.effectiveClouds < 0.2) return "moon";
  return r.effectiveClouds < 0.6 ? "npart" : "cloud";
}

// Prawa kolumna: temperatura, warunki i werdykt. weather == nullptr: brak prognozy na tę noc.
void drawConditions(Canvas& frame, const NightPoint* weather) {
  const char* labels[5] = {"CHMURY", "WILGOTN.", "PKT ROSY", "SEEING", "PRZEJRZ."};
  const int rows[5] = {9, 16, 23, 30, 37};
  if (weather == nullptr) {
    for (int i = 0; i < 5; ++i) drawRow(frame, rows[i], labels[i], "--", color::kBeige);
    drawIcon(frame, 37, 44, "star");
    drawText(frame, 46, 44, "BRAK DANYCH", kF5, color::kBeige);
    return;
  }
  const NightPoint& w = *weather;
  const std::string temp = toFixed(roundHalfUp(w.temp), 0) + "°";
  drawTextRight(frame, 127, 0, temp, kF5, color::kWhite);
  // Poniżej zera (według liczby na ekranie) termometr jest niebieski; przed nim ikona pogody.
  const int thermometerX = 127 - textWidth(temp, kF5) - 8;
  drawIcon(frame, thermometerX, 0, roundHalfUp(w.temp) < 0 ? "thermc" : "therm");

  const SkyRating r = rateSky(w);
  drawIcon(frame, thermometerX - 9, 0, weatherIcon(w, r));
  drawRow(frame, rows[0], labels[0], toFixed(roundHalfUp(r.effectiveClouds * 100), 0) + "%",
          scoreColor(r.cloudScore));
  const double layers[3] = {w.low, w.mid, w.high};
  for (int i = 0; i < 3; ++i) {
    const int x = 104 + i * 3;
    frame.rect(x, 9, 2, 5, kLayerBack);
    const auto height = static_cast<int>(roundHalfUp(layers[i] / 100 * 5));
    if (height > 0) frame.rect(x, 14 - height, 2, height, kLayer);
  }
  drawRow(frame, rows[1], labels[1], toFixed(roundHalfUp(r.humidity), 0) + "%",
          r.humidity > 90 ? color::kRed : r.humidity > 80 ? color::kYellow : color::kGreen);
  drawRow(frame, rows[2], labels[2], (r.fog ? "MGLA " : "") + toFixed(roundHalfUp(w.dew), 0) + "°",
          r.dewMargin < 1 ? color::kRed : r.dewMargin < 3 ? color::kYellow : color::kGreen);
  drawRow(frame, rows[3], labels[3], std::to_string(r.seeing) + "/5", scoreColor(r.seeing));
  drawRow(frame, rows[4], labels[4], std::to_string(r.transparency) + "/5", scoreColor(r.transparency));

  const double p = r.points;
  const char* verdict = p >= 8.5 ? "SWIETNE" : p >= 7 ? "DOBRE" : p >= 5 ? "SREDNIE" : p >= 3 ? "SLABE" : "ZLE";
  const Rgb c = p >= 7 ? color::kGreen : p >= 5 ? color::kYellow : p >= 3 ? color::kOrange : color::kRed;
  drawIcon(frame, 37, 44, "star");
  drawText(frame, 46, 44, verdict, kF5, c);
  drawTextRight(frame, 127, 46, toFixed(roundHalfUp(p), 0) + "/10", kF3, c);
}

// Jeden etap składania ekranu nieba dla pełnej minuty `now` do `frame` (ten sam obraz co jednym przebiegiem, ale z
// budżetem kroków pętli na wywołanie). Zwraca true, gdy ekran jest gotowy. Etapy: 0 Księżyc, zegar i warunki; 1 noc
// astronomiczna (pętla co 2 min); 2 najdłuższe ciemne niebo (pętla co 10 min); 3 wschód i zachód Słońca (pętla co 2 min).
constexpr int kNone = -100000;

bool skyStep(Canvas& frame, SkyBuild& b, int64_t now, const BoardData& data, const Settings& settings, int budget) {
  const double lat = settings.latitude, lon = settings.longitude;
  const int64_t evening = eveningOf(now);
  const auto at = [evening](int minute) { return evening + minute * kMinuteMs; };
  NightPoint weather;
  const bool known = forecastAt(data.weather, evening, now, weather);
  switch (b.stage) {
    case 0: {
      const MoonState moon = moonState(now, lat, lon);
      b.moonIllumination = moon.illumination;
      drawMoonColumn(frame, now, moon, lat, lon);
      const LocalTime t = toWarsaw(now);
      drawText(frame, 37, 0, fmtHm(t.hour * 60 + t.minute), kF5, color::kBlue);
      drawConditions(frame, known ? &weather : nullptr);
      frame.rect(0, 52, 128, 1, color::kSep);
      b.begin = b.end = kNone;
      b.m = -240;
      b.previous = 0;
      b.stage = 1;
      return false;
    }
    case 1: {  // noc astronomiczna: minuty liczone od 18:00
      for (int n = 0; n < budget && b.m <= 14 * 60; ++n, b.m += 2) {
        const double a = sunAltitude(lat, lon, at(b.m));
        if (b.m > -240) {
          if (b.previous >= kAstronomicalNight && a < kAstronomicalNight) b.begin = b.m;
          if (b.previous < kAstronomicalNight && a >= kAstronomicalNight) b.end = b.m;
        }
        b.previous = a;
      }
      if (b.m <= 14 * 60) return false;
      const std::string night = (b.begin == kNone ? std::string("--:--") : clockText(at(b.begin))) + "-" +
                                (b.end == kNone ? std::string("--:--") : clockText(at(b.end)));
      int x = drawText(frame, 0, 54, "NOC ASTR.", kF3, color::kBeige) + 3;
      drawText(frame, x, 54, night, kF3, rgb(0x9fb4ff));
      x = drawText(frame, 0, 59, "CIEMNE NIEBO", kF3, color::kBeige) + 3;
      b.labelX = x;
      if (!known) {
        drawText(frame, x, 59, "--", kF3, color::kBeige);
        b.stage = 3;
      } else {
        const auto sinceEvening = static_cast<int>((now - evening) / kMinuteMs);
        int from = b.begin == kNone ? 0 : b.begin;
        if (sinceEvening > from) from = sinceEvening;
        b.m = from;
        b.to = b.end == kNone ? 13 * 60 : b.end;
        b.runStart = b.bestStart = b.bestEnd = kNone;
        b.stage = 2;
      }
      if (b.stage == 3) {
        b.m = 2;
        b.previous = sunAltitude(lat, lon, now);
        b.rise = b.set = kNoTime;
      }
      return false;
    }
    case 2: {  // najdłuższe okno ciemnego nieba (każdy krok to prognoza, Księżyc i Słońce: kilka razy droższy)
      const int steps = budget / 4 > 0 ? budget / 4 : 1;
      for (int n = 0; n < steps && b.m <= b.to; ++n, b.m += 10) {
        NightPoint w;
        bool dark = false;
        if (forecastAt(data.weather, evening, at(b.m), w)) {
          const SkyRating r = rateSky(w);
          dark = r.effectiveClouds < 0.3 && !r.fog &&
                 (moonAltitude(lat, lon, at(b.m)) < 0 || b.moonIllumination < 0.4) &&
                 sunAltitude(lat, lon, at(b.m)) < kAstronomicalNight;
        }
        if (!dark) {
          b.runStart = kNone;
          continue;
        }
        if (b.runStart == kNone) b.runStart = b.m;
        if (b.bestStart == kNone || b.m - b.runStart > b.bestEnd - b.bestStart) {
          b.bestStart = b.runStart;
          b.bestEnd = b.m;
        }
      }
      if (b.m <= b.to) return false;
      if (b.bestStart != kNone && b.bestEnd - b.bestStart >= 30) {
        drawText(frame, b.labelX, 59, clockText(at(b.bestStart)) + "-" + clockText(at(b.bestEnd)), kF3, color::kGreen);
      } else {
        const bool cloudy = rateSky(weather).effectiveClouds >= 0.7;
        drawText(frame, b.labelX, 59, cloudy ? "CHMURY" : b.moonIllumination > 0.4 ? "KSIEZYC" : "BRAK", kF3,
                 color::kOrange);
      }
      b.stage = 3;
      b.m = 2;
      b.previous = sunAltitude(lat, lon, now);
      b.rise = b.set = kNoTime;
      return false;
    }
    default: {  // prawy dolny róg: wschód i zachód Słońca nadchodzącego dnia
      for (int n = 0; n < budget && b.m <= 36 * 60 && b.set == kNoTime; ++n, b.m += 2) {
        const int64_t t = now + b.m * kMinuteMs;
        const double a = sunAltitude(lat, lon, t);
        if (b.rise == kNoTime && b.previous < kSunHorizon && a >= kSunHorizon) b.rise = t;
        if (b.rise != kNoTime && b.previous >= kSunHorizon && a < kSunHorizon) {
          b.set = t;
          break;
        }
        b.previous = a;
      }
      if (b.m <= 36 * 60 && b.set == kNoTime) return false;
      const std::string riseText = clockText(b.rise);
      const int x = 127 - textWidth(riseText, kF3) + 1;
      drawArrow(frame, x - 7, 55, 1, kRiseGold, color::kOrange, color::kGray);
      drawText(frame, x, 54, riseText, kF3, kRiseGold);
      drawArrow(frame, x - 7, 60, -1, kRiseGold, color::kOrange, color::kGray);
      drawText(frame, x, 59, clockText(b.set), kF3, color::kOrange);
      return true;
    }
  }
}

}  // namespace

int64_t eveningOf(int64_t nowMs) {
  const LocalTime t = toWarsaw(nowMs);
  return fromWarsaw(t.year, t.month, t.hour < 12 ? t.day - 1 : t.day, 18, 0);
}

namespace {

// Cały ekran poza sekundami, dla pełnej minuty `now`, jednym przebiegiem.
void drawSkyMinute(Canvas& frame, int64_t now, const BoardData& data, const Settings& settings) {
  SkyBuild build;
  while (!skyStep(frame, build, now, data, settings, 1 << 30)) {
  }
}

// Kroków pętli na klatkę przy składaniu etapami (ok. 0,5 ms każdy na ESP32: klatka z zapasem poniżej 100 ms).
constexpr int kSkyStepsPerFrame = 60;

}  // namespace

void drawSkyScreen(Canvas& frame, int64_t nowMs, const BoardData& data, const Settings& settings, RenderCache* cache) {
  // Wszystko liczone dla pełnej minuty: godziny wschodów nie drgają co sekundę.
  const int64_t inMinute = nowMs % kMinuteMs;
  const int64_t now = nowMs - (inMinute < 0 ? inMinute + kMinuteMs : inMinute);
  const LocalTime t = toWarsaw(now);
  // Sekundy 2 diody za zegarem HH:MM, z bieżącej chwili.
  const int secondsX = 37 + textWidth(fmtHm(t.hour * 60 + t.minute), kF5) + 2;
  if (cache == nullptr) {
    drawSkyMinute(frame, now, data, settings);
  } else {
    if (cache->skyMinute != now) {
      // Nowa minuta składa się etapami w kolejnych klatkach, a do końca widać poprzednią (przy pierwszym wejściu
      // narastający obraz).
      if (cache->skyBuild.minute != now) {
        cache->skyBuild = SkyBuild();
        cache->skyBuild.minute = now;
        cache->skyNext.clear();
      }
      if (skyStep(cache->skyNext, cache->skyBuild, now, data, settings, kSkyStepsPerFrame)) {
        cache->sky.copy(cache->skyNext);
        cache->skyMinute = now;
        cache->skyValid = true;
      }
    }
    frame.copy(cache->skyValid ? cache->sky : cache->skyNext);
  }
  drawText(frame, secondsX, 2, fmtSeconds(toWarsaw(nowMs).second), kF3, color::kSeconds);
}

}  // namespace tablica
