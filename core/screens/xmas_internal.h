#pragma once
// Wspólne części ekranu świątecznego dla xmas_screen.cpp, xmas_sky.cpp i xmas_landscape.cpp (nie dla innych).
#include "xmas_screen.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>
#include <string_view>

#include "../assets/moon_gen.h"
#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../symbols.h"
#include "../text.h"

namespace tablica {
namespace xmas_detail {

// Sanie: przelot przez ekran trwa 15,5 s (w święta 9,5 s), 196 diod drogi. Ogon iskier sięga 37 diod za sanie, a przelot
// kończy się dopiero, gdy ostatnia iskra zjedzie za brzeg: dodatkowa droga kSleighTailPx (z zapasem) przy tej samej prędkości.
constexpr int64_t kSleighRideMs = 15500, kSleighRideEventMs = 9500;
constexpr int kSleighTravelPx = 196, kSleighTailPx = 38;
constexpr int64_t sleighFlightMs(bool event) {
  const int64_t ride = event ? kSleighRideEventMs : kSleighRideMs;
  return ride + (ride * kSleighTailPx + kSleighTravelPx - 1) / kSleighTravelPx;
}
inline constexpr double kPiX = 3.14159265358979323846;
inline constexpr double kDeg2Rad = kPiX / 180, kRad2Deg = 180 / kPiX;
inline constexpr int kPix = kWidth * kHeight;
inline constexpr int kHorizonRow = 49;     // y horyzontu
inline constexpr int kHorizonHeight = 46;  // ile diod ma niebo
inline constexpr double kAzFrom = 40, kAzTo = 320;
inline constexpr double kMoonR = 4.2;
inline constexpr int kRowsPerFrame = 8;
inline constexpr int kMessageMaxWidth = 66;

// ---------- małe narzędzia (jak w makiecie) ----------
struct Col {
  double r, g, b;
};

inline constexpr Col col(uint32_t hex) {
  return {static_cast<double>((hex >> 16) & 0xFF), static_cast<double>((hex >> 8) & 0xFF),
          static_cast<double>(hex & 0xFF)};
}
inline double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
inline Col mix(const Col& a, const Col& b, double t) { return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t)}; }
inline Col scale(const Col& a, double f) { return {a.r * f, a.g * f, a.b * f}; }
inline Col mul(const Col& a, const Col& b) { return {a.r * b.r, a.g * b.g, a.b * b.b}; }
inline double smooth(double a, double b, double x) {
  const double t = clampd((x - a) / (b - a), 0, 1);
  return t * t * (3 - 2 * t);
}
inline double angDiff(double a, double b) { return std::fabs(std::fmod(std::fmod(a - b, 360.0) + 540, 360.0) - 180); }
inline int jsRound(double v) { return static_cast<int>(std::floor(v + 0.5)); }
inline double hashOf(double n) {
  const double scaled = n * 127.1;
  const double s = std::sin(scaled + 311.7) * 43758.5453;
  return s - std::floor(s);
}

// Kontury wzgórz i śniegu (przed odbiciem krajobrazu).
inline int hillY(int x) { return 48 + jsRound(1.8 * std::sin(x / 9.0 + 0.4) + 1.2 * std::sin(x / 3.1)); }
inline int groundY(int x) { return 53 + jsRound(1.5 * std::sin(x / 7.0) + 1.0 * std::sin(x / 2.7 + 1)); }

inline double azOfX(double x) { return kAzFrom + x / (kWidth - 1) * (kAzTo - kAzFrom); }
inline double altOfY(double y) {
  if (y >= kHorizonRow) return -(y - kHorizonRow) / 0.9;
  const double s = std::pow((kHorizonRow - y) / kHorizonHeight, 1 / 0.75);
  return std::asin(s < 1 ? s : 1) * kRad2Deg;
}

// ---------- światło według wysokości Słońca (tabela z punktu 4 specyfikacji) ----------
struct Key {
  double h;
  Col zenith, horizon, glow;
  double glowStrength, glowWidth;
  Col objects, snow;  // mnożniki
};

inline const Key kKeys[] = {
    {-18, {9, 26, 82}, {56, 88, 156}, {80, 60, 100}, 0.00, 70, {0.34, 0.37, 0.58}, {0.36, 0.43, 0.72}},
    {-12, {9, 24, 78}, {46, 70, 136}, {80, 60, 100}, 0.08, 70, {0.34, 0.37, 0.58}, {0.36, 0.43, 0.72}},
    {-9, {11, 24, 76}, {44, 54, 116}, {130, 70, 90}, 0.22, 70, {0.35, 0.37, 0.58}, {0.38, 0.44, 0.72}},
    {-6, {16, 28, 82}, {66, 60, 112}, {190, 85, 70}, 0.45, 66, {0.40, 0.40, 0.60}, {0.44, 0.46, 0.70}},
    {-3, {24, 34, 92}, {118, 70, 102}, {230, 95, 60}, 0.70, 60, {0.52, 0.46, 0.62}, {0.58, 0.50, 0.68}},
    {-1, {30, 42, 104}, {160, 86, 88}, {250, 112, 55}, 0.82, 55, {0.66, 0.52, 0.58}, {0.70, 0.56, 0.62}},
    {1, {32, 52, 116}, {176, 112, 98}, {255, 140, 62}, 0.78, 50, {0.82, 0.66, 0.62}, {0.80, 0.66, 0.62}},
    {4, {28, 58, 122}, {128, 118, 138}, {255, 190, 110}, 0.48, 45, {0.95, 0.86, 0.80}, {0.84, 0.78, 0.76}},
    {8, {28, 70, 148}, {100, 136, 182}, {255, 225, 170}, 0.26, 40, {1.00, 0.98, 0.96}, {0.80, 0.82, 0.85}},
    {15, {30, 78, 160}, {104, 146, 198}, {255, 240, 205}, 0.16, 40, {1.00, 1.00, 1.00}, {0.80, 0.82, 0.86}},
};
inline constexpr int kKeyCount = static_cast<int>(sizeof(kKeys) / sizeof(kKeys[0]));

inline Key keyAt(double h) {
  if (h <= kKeys[0].h) return kKeys[0];
  if (h >= kKeys[kKeyCount - 1].h) return kKeys[kKeyCount - 1];
  int i = 0;
  while (kKeys[i + 1].h < h) ++i;
  const Key &a = kKeys[i], &b = kKeys[i + 1];
  const double t = (h - a.h) / (b.h - a.h);
  return {h,
          mix(a.zenith, b.zenith, t),
          mix(a.horizon, b.horizon, t),
          mix(a.glow, b.glow, t),
          lerp(a.glowStrength, b.glowStrength, t),
          lerp(a.glowWidth, b.glowWidth, t),
          mix(a.objects, b.objects, t),
          mix(a.snow, b.snow, t)};
}

inline Col sunColor(double h) {
  const double heights[5] = {-1, 1, 3, 6, 12};
  const Col colors[5] = {{255, 96, 52}, {255, 150, 74}, {255, 198, 116}, {255, 232, 172}, {255, 246, 222}};
  if (h <= heights[0]) return colors[0];
  for (int i = 0; i < 4; ++i) {
    if (h <= heights[i + 1]) return mix(colors[i], colors[i + 1], (h - heights[i]) / (heights[i + 1] - heights[i]));
  }
  return colors[4];
}

inline bool isBroken(const XmasWeather& w) { return w.kind == XmasKind::kBroken; }
inline double fogOf(const XmasWeather& w) { return w.kind == XmasKind::kFog ? 0.55 : 0.0; }
inline int flakesOf(const XmasWeather& w) {
  return w.kind == XmasKind::kSnow ? 62 : w.kind == XmasKind::kRain ? 0 : 30;
}

// Kłębiaste chmury: szum z siatki losowych wartości. Wartości węzłów są pamiętane.
class Noise {
 public:
  double at(double x, double y) {
    const double xi = std::floor(x), yi = std::floor(y), xf = x - xi, yf = y - yi;
    const double u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf);
    return lerp(lerp(node(xi, yi), node(xi + 1, yi), u), lerp(node(xi, yi + 1), node(xi + 1, yi + 1), u), v);
  }

 private:
  static constexpr int kSlots = 256;
  double node(double a, double b) {
    const auto slot = static_cast<unsigned>(static_cast<int64_t>(a) * 31 + static_cast<int64_t>(b)) % kSlots;
    if (!used_[slot] || a_[slot] != a || b_[slot] != b) {
      const double first = a * 57.31;
      a_[slot] = a, b_[slot] = b, used_[slot] = true;
      value_[slot] = hashOf(first + b * 113.7);
    }
    return value_[slot];
  }
  double a_[kSlots] = {}, b_[kSlots] = {}, value_[kSlots] = {};
  bool used_[kSlots] = {};
};

// ---------- niebo przeliczane co 10 s ----------
struct Star {
  double x, y, base, halo, ext;
  Col color;
  int index;
  bool planet, pleiades;
};
struct MoonPixel {
  int16_t x, y;
  double lum, shade, z, alpha;
};
struct GlowPixel {
  int16_t x, y;
  double alpha;
};
struct SunPixel {
  int16_t x, y;
  double halo, disk;
};

struct Pass {
  bool valid = false;
  int rows = 0;  // ile wierszy tła już policzono
  XmasInput input;
  // światło
  Key key{};
  double h = 0, day = 0, dark = 0, moonLight = 0, moonUp = 0;
  Col overcast{};
  // tablice pomocnicze nieba
  double glowColumn[kWidth], beltColumn[kWidth], glowRow[kHeight];
  float sky[kPix * 3];
  // ciała niebieskie
  Star stars[kMaxSkyObjects];
  int starCount = 0;
  bool hasFirst = false;
  double firstHeight = 0, firstX = 0, firstY = 0;
  int firstIndex = -1;
  // To samo przy niebie bez chmur: napis o pierwszej gwiazdce nie zależy od pogody.
  bool hasSkyFirst = false;
  double skyFirstHeight = 0;
  MoonPixel moon[13 * 13];
  int moonCount = 0;
  GlowPixel glow[19 * 19];
  int glowCount = 0;
  SunPixel sun[23 * 23];
  int sunCount = 0;
  Col sunHalo{}, sunDisk{};
};

inline bool sameSlow(const XmasInput& a, const XmasInput& b) {
  return a.cloudMs == b.cloudMs && a.weather.kind == b.weather.kind && a.weather.cover == b.weather.cover &&
         a.sky.sunAz == b.sky.sunAz && a.sky.sunAlt == b.sky.sunAlt && a.sky.moonAz == b.sky.moonAz &&
         a.sky.moonAlt == b.sky.moonAlt && a.sky.latitude == b.sky.latitude;
}

}  // namespace xmas_detail

using namespace xmas_detail;

// ---------- krajobraz: farba = kolor i materiał ----------
// s śnieg, o obiekt, f daleki las, e światło własne, g szyba (zgaszone okno)
struct XmasPaint {
  uint32_t key;  // kolor i materiał, do szybkiego wyszukiwania
  double r, g, b;
  char material;
};
constexpr int kMaxPaints = 96;

// Rzeczy stałe, liczone raz (sinusy w podwójnej precyzji są na tablicy drogie).
constexpr int kGroundFrom = -2, kGroundTo = 130;
struct XmasFlake {
  double speed, y, x, drop, column;
  bool close;
};

struct XmasLayers {
  Pass pass[2];
  int front = 0;
  bool building = false;
  int fullPasses = 0;  // przejścia nieba w całości w jednej klatce (po przygotowaniu z wyprzedzeniem nie rosną)
  int prewarmed = 0;
  Noise noise;
  float work[kPix * 3];
  uint8_t land[kPix];  // numer farby + 1, 0 = nic
  XmasPaint paints[kMaxPaints];
  int paintCount = 0;
  float lit[kMaxPaints][3][3];  // farby po oświetleniu: daleki las, powyżej wiersza 52, niżej
  int hill[kWidth];
  int ground[kGroundTo - kGroundFrom + 1];
  XmasFlake flakes[62];
  // niebo ostatniego kroku (żeby nie liczyć astronomii co klatkę)
  int64_t viewStep = INT64_MIN;
  double viewLat = 0, viewLon = 0;
  SkyView view;
};

namespace xmas_detail {

// ---------- rysowanie w buforze ----------
struct Surface {
  float* data;
  void put(double x, double y, const Col& c, double a = 1) { putAt(jsRound(x), jsRound(y), c, a); }
  void putAt(int x, int y, const Col& c, double a = 1) {
    if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) return;
    float* p = data + (y * kWidth + x) * 3;
    const double r = p[0], g = p[1], b = p[2];
    p[0] = static_cast<float>(r + (c.r - r) * a);
    p[1] = static_cast<float>(g + (c.g - g) * a);
    p[2] = static_cast<float>(b + (c.b - b) * a);
  }
  void add(int x, int y, const Col& c, double a) {
    if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) return;
    float* p = data + (y * kWidth + x) * 3;
    p[0] = static_cast<float>(p[0] + c.r * a);
    p[1] = static_cast<float>(p[1] + c.g * a);
    p[2] = static_cast<float>(p[2] + c.b * a);
  }
  Col get(int x, int y) const {
    const float* p = data + (y * kWidth + x) * 3;
    return {p[0], p[1], p[2]};
  }
};

// Niebo przeliczane co 10 s (xmas_sky.cpp).
void beginPass(Pass& p, const XmasInput& in);
void skyRows(Noise& noise, Pass& p, int rows);
void finishPass(Noise& noise, Pass& p);
const Pass& currentPass(XmasLayers& layers, const XmasInput& in, bool incremental);
// Krajobraz, sanie i opady (xmas_landscape.cpp).
void buildLandscape(XmasLayers& layers, const Pass& p, int64_t animMs, bool event);
void lightLandscape(Surface& s, XmasLayers& layers, const Pass& p);
void drawSleigh(Surface& s, const Pass& p, int64_t animMs, bool event, XmasSleigh mode, XmasInfo* info);
void drawPrecipitation(Surface& s, const XmasLayers& layers, const Pass& p, double t);

}  // namespace xmas_detail
}  // namespace tablica
