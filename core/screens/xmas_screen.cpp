// Przeniesione z design/finalna/zrodla_js/geo_scene.js: te same wzory i ta sama kolejność rysowania
// (kolory w buforze float jak Float32Array makiety), więc obraz zgadza się z makietą co do diody.
// Różnice wobec makiety: tarcza Księżyca ma morza z mapy z ekranu F3 (punkt 6 specyfikacji;
// to samo w tools/podglad/odstepstwa_f5.js), a pogoda ma zachmurzenie płynne, z danych.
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
namespace {

constexpr double kPiX = 3.14159265358979323846;
constexpr double kDeg2Rad = kPiX / 180, kRad2Deg = 180 / kPiX;
constexpr int kPix = kWidth * kHeight;
constexpr int kHorizonRow = 49;     // y horyzontu
constexpr int kHorizonHeight = 46;  // ile diod ma niebo
constexpr double kAzFrom = 40, kAzTo = 320;
constexpr double kMoonR = 4.2;
constexpr int kRowsPerFrame = 8;
constexpr int kMessageMaxWidth = 66;

// ---------- małe narzędzia (jak w makiecie) ----------
struct Col {
  double r, g, b;
};

constexpr Col col(uint32_t hex) {
  return {static_cast<double>((hex >> 16) & 0xFF), static_cast<double>((hex >> 8) & 0xFF),
          static_cast<double>(hex & 0xFF)};
}
double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
double lerp(double a, double b, double t) { return a + (b - a) * t; }
Col mix(const Col& a, const Col& b, double t) { return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t)}; }
Col scale(const Col& a, double f) { return {a.r * f, a.g * f, a.b * f}; }
Col mul(const Col& a, const Col& b) { return {a.r * b.r, a.g * b.g, a.b * b.b}; }
double smooth(double a, double b, double x) {
  const double t = clampd((x - a) / (b - a), 0, 1);
  return t * t * (3 - 2 * t);
}
double angDiff(double a, double b) { return std::fabs(std::fmod(std::fmod(a - b, 360.0) + 540, 360.0) - 180); }
int jsRound(double v) { return static_cast<int>(std::floor(v + 0.5)); }
double hashOf(double n) {
  const double scaled = n * 127.1;
  const double s = std::sin(scaled + 311.7) * 43758.5453;
  return s - std::floor(s);
}

// Kontury wzgórz i śniegu (przed odbiciem krajobrazu).
int hillY(int x) { return 48 + jsRound(1.8 * std::sin(x / 9.0 + 0.4) + 1.2 * std::sin(x / 3.1)); }
int groundY(int x) { return 53 + jsRound(1.5 * std::sin(x / 7.0) + 1.0 * std::sin(x / 2.7 + 1)); }

double azOfX(double x) { return kAzFrom + x / (kWidth - 1) * (kAzTo - kAzFrom); }
double altOfY(double y) {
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

const Key kKeys[] = {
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
constexpr int kKeyCount = static_cast<int>(sizeof(kKeys) / sizeof(kKeys[0]));

Key keyAt(double h) {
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

Col sunColor(double h) {
  const double heights[5] = {-1, 1, 3, 6, 12};
  const Col colors[5] = {{255, 96, 52}, {255, 150, 74}, {255, 198, 116}, {255, 232, 172}, {255, 246, 222}};
  if (h <= heights[0]) return colors[0];
  for (int i = 0; i < 4; ++i) {
    if (h <= heights[i + 1]) return mix(colors[i], colors[i + 1], (h - heights[i]) / (heights[i + 1] - heights[i]));
  }
  return colors[4];
}

bool isBroken(const XmasWeather& w) { return w.kind == XmasKind::kBroken; }
double fogOf(const XmasWeather& w) { return w.kind == XmasKind::kFog ? 0.55 : 0.0; }
int flakesOf(const XmasWeather& w) {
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

bool sameSlow(const XmasInput& a, const XmasInput& b) {
  return a.cloudMs == b.cloudMs && a.weather.kind == b.weather.kind && a.weather.cover == b.weather.cover &&
         a.sky.sunAz == b.sky.sunAz && a.sky.sunAlt == b.sky.sunAlt && a.sky.moonAz == b.sky.moonAz &&
         a.sky.moonAlt == b.sky.moonAlt && a.sky.latitude == b.sky.latitude;
}

}  // namespace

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

namespace {

void prepareConstants(XmasLayers& l) {
  for (int x = 0; x < kWidth; ++x) l.hill[x] = hillY(x);
  for (int x = kGroundFrom; x <= kGroundTo; ++x) l.ground[x - kGroundFrom] = groundY(x);
  for (int i = 0; i < 62; ++i) {
    XmasFlake& f = l.flakes[i];
    const double spread = hashOf(i) * 9;
    f.speed = 5 + spread;
    f.y = hashOf(i + 99) * 64;
    f.x = hashOf(i + 7) * 128;
    f.drop = hashOf(i + 5) * 64;
    f.column = hashOf(i + 17) * 128;
    f.close = hashOf(i + 31) > 0.78;
  }
}

}  // namespace

std::size_t xmasLayersSize() { return sizeof(XmasLayers); }

XmasLayers* createXmasLayers(void* memory) {
  XmasLayers* layers = memory != nullptr ? new (memory) XmasLayers() : new (std::nothrow) XmasLayers();
  if (layers != nullptr) prepareConstants(*layers);
  return layers;
}

void invalidate(XmasLayers& layers) {
  layers.pass[0].valid = layers.pass[1].valid = false;
  layers.building = false;
  layers.viewStep = INT64_MIN;
}

double xmasSkyX(double azimuthDeg) { return (azimuthDeg - kAzFrom) / (kAzTo - kAzFrom) * (kWidth - 1); }
double xmasSkyY(double altitudeDeg) {
  if (altitudeDeg >= 0) {
    return kHorizonRow - kHorizonHeight * std::pow(std::sin(altitudeDeg * kDeg2Rad), 0.75);
  }
  return kHorizonRow - altitudeDeg * 0.9;
}

XmasWeather xmasWeatherOf(XmasKind kind) {
  switch (kind) {
    case XmasKind::kBroken: return {kind, 0.55};
    case XmasKind::kOvercast: return {kind, 0.95};
    case XmasKind::kSnow:
    case XmasKind::kRain: return {kind, 1.0};
    case XmasKind::kFog: return {kind, 0.85};
    case XmasKind::kClear: break;
  }
  return {XmasKind::kClear, 0.0};
}

XmasWeather xmasWeather(const Weather& w) {
  if (w.icon == "snow") return xmasWeatherOf(XmasKind::kSnow);
  if (w.icon == "rain") return xmasWeatherOf(XmasKind::kRain);
  if (!std::isnan(w.precipitation) && w.precipitation > 0.1) {
    return xmasWeatherOf(!std::isnan(w.temp) && w.temp <= 0.5 ? XmasKind::kSnow : XmasKind::kRain);
  }
  if (w.icon == "fog") return xmasWeatherOf(XmasKind::kFog);
  if (!std::isnan(w.low) && !std::isnan(w.mid) && !std::isnan(w.high)) {
    // Zachmurzenie efektywne jak na ekranie nieba: wysokie cirrusy zasłaniają najmniej.
    const double cover = 1 - (1 - w.low / 100) * (1 - 0.85 * w.mid / 100) * (1 - 0.45 * w.high / 100);
    if (cover < 0.2) return xmasWeatherOf(XmasKind::kClear);
    if (cover < 0.8) return {XmasKind::kBroken, cover};
    return xmasWeatherOf(XmasKind::kOvercast);
  }
  if (w.icon == "part") return xmasWeatherOf(XmasKind::kBroken);
  if (w.icon == "cloud") return xmasWeatherOf(XmasKind::kOvercast);
  return xmasWeatherOf(XmasKind::kClear);
}

namespace {

// Zachmurzenie w diodzie (x, y): potrzebne do tła, gwiazd, Księżyca i Słońca.
double cloudsAt(Noise& noise, const Pass& p, int x, int y) {
  const XmasWeather& w = p.input.weather;
  if (!isBroken(w)) return w.cover;
  const double t = static_cast<double>(p.input.cloudMs);
  const double n = 0.65 * noise.at(x / 14.0 + t / 90000, y / 4.5) +
                   0.35 * noise.at(x / 5.0 + t / 60000, y / 2.2 + 7);
  // Im mniej chmur, tym wyższy próg; przy 55% dokładnie jak w makiecie.
  const double shift = (0.55 - w.cover) * 0.5;
  return smooth(0.42 + shift, 0.62 + shift, n) * (y < kHorizonRow ? 1 : 0);
}

double coverAt(Noise& noise, const Pass& p, double x, double y) {
  const int ix = jsRound(x), iy = jsRound(y);
  if (ix < 0 || iy < 0 || ix >= kWidth || iy >= kHeight) return 1;
  return cloudsAt(noise, p, ix, iy);
}

// Początek przeliczenia: światło i tablice zależne tylko od kolumny albo wiersza.
void beginPass(Pass& p, const XmasInput& in) {
  p.valid = false;
  p.rows = 0;
  p.input = in;
  const SkyView& sky = in.sky;
  const double cover = in.weather.cover;
  p.h = sky.sunAlt;
  p.key = keyAt(p.h);
  p.day = smooth(-8, 6, p.h);
  p.dark = 1 - smooth(-7, 2, p.h);
  p.moonUp = clampd(std::sin((sky.moonAlt > 0 ? sky.moonAlt : 0) * kDeg2Rad) / std::sin(25 * kDeg2Rad), 0, 1);
  p.moonLight = std::pow(sky.moonLit, 1.3) * p.moonUp * (1 - p.day) * (1 - 0.7 * cover);
  const Col overDay{128, 136, 150}, overNight{40, 46, 70};
  p.overcast = mix(mix(overNight, overDay, p.day), mix(p.key.horizon, overDay, 0.5),
                   0.25 * (1 - std::fabs(p.day - 0.5) * 2));  // chmury w zmierzchu lekko zabarwione
  const double anti = std::fmod(sky.sunAz + 180, 360.0);
  const double beltStrength = 0.45 * clampd(1 - std::fabs(p.h + 2) / 3.5, 0, 1);  // pas Wenus i cień Ziemi
  for (int x = 0; x < kWidth; ++x) {
    const double az = azOfX(x);
    const double toSun = angDiff(az, sky.sunAz) / p.key.glowWidth;
    p.glowColumn[x] = std::exp(-(toSun * toSun));
    const double toAnti = angDiff(az, anti) / 60;
    p.beltColumn[x] = beltStrength > 0 ? std::exp(-(toAnti * toAnti)) * beltStrength : 0;
  }
  for (int y = 0; y < kHeight; ++y) {
    const double alt = altOfY(y);
    p.glowRow[y] = std::exp(-(alt > 0 ? alt : 0) / (10 + 6 * (1 - p.day)));
  }
}

void skyRows(Noise& noise, Pass& p, int rows) {
  const Key& k = p.key;
  const XmasWeather& w = p.input.weather;
  const int end = p.rows + rows < kHeight ? p.rows + rows : kHeight;
  for (int y = p.rows; y < end; ++y) {
    const double alt = altOfY(y), s = clampd(static_cast<double>(kHorizonRow - y) / kHorizonHeight, 0, 1);
    const double towardZenith = std::pow(s, 0.8);
    const Col base = mix(k.horizon, k.zenith, towardZenith);
    const double beltShape = alt >= 3 && alt < 12 ? std::sin((alt - 3) / 9 * kPiX) : 0;
    for (int x = 0; x < kWidth; ++x) {
      const double glow = k.glowStrength * p.glowColumn[x] * p.glowRow[y];
      Col c = mix(base, k.glow, glow < 0.92 ? glow : 0.92);
      const double belt = p.beltColumn[x];
      if (belt > 0) {
        if (alt < 3) c = mix(c, {52, 62, 100}, belt * 0.8);
        else if (alt < 12) c = mix(c, {196, 118, 150}, belt * 0.6 * beltShape);
      }
      const double cover = cloudsAt(noise, p, x, y);
      if (cover > 0) {
        Col cloud = p.overcast;
        if (isBroken(w)) {
          // Brzegi chmur od strony Słońca biorą kolor poświaty (zachody).
          const double tint = glow * 1.4;
          const Col lit = mix(mix({46, 52, 82}, {214, 218, 228}, p.day), k.glow, tint < 0.85 ? tint : 0.85);
          cloud = mix(mix({36, 40, 64}, {150, 158, 176}, p.day), lit, 0.55);
          cloud = mix(cloud, {150, 160, 190}, 0.35 * p.moonLight);
        }
        c = mix(c, cloud, cover * (isBroken(w) ? 0.92 : 0.88));
      }
      float* out = p.sky + (y * kWidth + x) * 3;
      out[0] = static_cast<float>(c.r);
      out[1] = static_cast<float>(c.g);
      out[2] = static_cast<float>(c.b);
    }
  }
  p.rows = end;
}

void prepareStars(Noise& noise, Pass& p) {
  const SkyView& sky = p.input.sky;
  // Księżyc i miasto gaszą słabe gwiazdy.
  const double limit = 3.3 - 1.4 * std::pow(sky.moonLit, 1.5) * p.moonUp;
  p.starCount = 0;
  p.hasFirst = false;
  p.firstIndex = -1;
  p.hasSkyFirst = false;
  for (int i = 0; i < sky.count; ++i) {
    const SkyObject& o = sky.objects[i];
    if (o.alt < 1.5) continue;
    const double appears = -2.6 - 1.55 * (o.mag + 1);  // wysokość Słońca, przy której obiekt się pojawia
    const double visible = clampd((appears - p.h) / 1.5, 0, 1);
    if (visible <= 0 || o.mag > limit) continue;
    const double x = xmasSkyX(o.az), y = xmasSkyY(o.alt);
    if (x < -1 || x > kWidth) continue;
    if (!o.pleiades && (!p.hasSkyFirst || appears > p.skyFirstHeight)) {
      p.hasSkyFirst = true;
      p.skyFirstHeight = appears;
    }
    const double clear = 1 - coverAt(noise, p, x, y);
    if (clear < 0.15) continue;
    const double ext = smooth(1.5, 8, o.alt);  // przygaszenie przy horyzoncie
    const double base = clampd((limit - o.mag) / 3, 0.28, 1) * visible * clear * (0.55 + 0.45 * ext);
    const double halo = o.mag < -1 ? (o.planet ? 0.55 : 0.45) : o.mag < 0.6 ? 0.16 : 0;
    p.stars[p.starCount++] = {x, y, base, halo, ext, col(static_cast<uint32_t>(o.color.r << 16 | o.color.g << 8 |
                                                                                o.color.b)),
                              i, o.planet, o.pleiades};
    if (!o.pleiades && (!p.hasFirst || appears > p.firstHeight)) {
      p.hasFirst = true;
      p.firstHeight = appears;
      p.firstX = x, p.firstY = y;
      p.firstIndex = i;
    }
  }
}

// Morza na tarczy: średnia z mapy Księżyca (ekran F3) pod diodą, obrócona tak, że północ
// Księżyca wskazuje północny biegun nieba. (nx, ny): kierunek północy na ekranie.
double mareShade(double px, double py, double mx, double my, double nx, double ny) {
  int sum = 0, count = 0;
  for (int sy = 0; sy < 4; ++sy) {
    for (int sx = 0; sx < 4; ++sx) {
      const double u = (px + (sx * 0.25 - 0.375) - mx) / kMoonR;
      const double v = (py + (sy * 0.25 - 0.375) - my) / kMoonR;
      if (u * u + v * v >= 1) continue;
      const double tx = -ny * u + nx * v, ty = -nx * u - ny * v;
      const auto index = [](double t) {
        const int i = static_cast<int>(std::floor((t + 1) / 2 * gen::kMoonSize));
        return i < 0 ? 0 : i >= gen::kMoonSize ? gen::kMoonSize - 1 : i;
      };
      sum += gen::kMoonAlbedo[index(ty) * gen::kMoonSize + index(tx)];
      ++count;
    }
  }
  const double albedo = count > 0 ? static_cast<double>(sum) / count : 160;
  return 0.72 + 0.28 * clampd((albedo - 60) / 100, 0, 1);
}

struct Vec {
  double x, y, z;
};
Vec direction(double az, double alt) {
  return {std::cos(alt * kDeg2Rad) * std::sin(az * kDeg2Rad), std::cos(alt * kDeg2Rad) * std::cos(az * kDeg2Rad),
          std::sin(alt * kDeg2Rad)};
}

void prepareMoon(Noise& noise, Pass& p) {
  p.moonCount = p.glowCount = 0;
  const SkyView& sky = p.input.sky;
  if (!(sky.moonAlt > -1.5)) return;
  const double mx = xmasSkyX(sky.moonAz), my = xmasSkyY(sky.moonAlt);
  if (!(mx > -kMoonR - 1 && mx < kWidth + kMoonR)) return;
  const Vec m = direction(sky.moonAz, sky.moonAlt);
  // Kierunki na ekranie w miejscu Księżyca: w prawo (rosnący azymut) i do zenitu.
  Vec up{-m.z * m.x, -m.z * m.y, 1 - m.z * m.z};
  double length = std::sqrt(up.x * up.x + up.y * up.y + up.z * up.z);
  if (length == 0) length = 1;
  up = {up.x / length, up.y / length, up.z / length};
  const Vec east{std::cos(sky.moonAz * kDeg2Rad), -std::sin(sky.moonAz * kDeg2Rad), 0};
  const auto onScreen = [&](const Vec& target, double& ax, double& ay) {
    const double dot = m.x * target.x + m.y * target.y + m.z * target.z;
    const Vec t{target.x - dot * m.x, target.y - dot * m.y, target.z - dot * m.z};
    ax = t.x * east.x + t.y * east.y;
    ay = -(t.x * up.x + t.y * up.y + t.z * up.z);
    double n = std::sqrt(ax * ax + ay * ay);
    if (n == 0) n = 1;
    ax /= n, ay /= n;
  };
  double ax = 0, ay = 0, nx = 0, ny = 0;
  onScreen(direction(sky.sunAz, sky.sunAlt), ax, ay);  // jasny brzeg: kierunek na Słońce po kole wielkim
  onScreen(direction(0, sky.latitude), nx, ny);        // północ tarczy
  const double psi = sky.moonElongation * kDeg2Rad;
  const double lx = ax * std::sin(psi), ly = ay * std::sin(psi), lz = -std::cos(psi);
  const double visible = 1 - coverAt(noise, p, mx, my) * 0.85;
  for (int dy = -6; dy <= 6; ++dy) {
    for (int dx = -6; dx <= 6; ++dx) {
      const int px = jsRound(mx) + dx, py = jsRound(my) + dy;
      const double u = (px - mx) / kMoonR, v = (py - my) / kMoonR, rr = u * u + v * v;
      const double cov = clampd(kMoonR + 0.5 - std::sqrt((px - mx) * (px - mx) + (py - my) * (py - my)), 0, 1);
      if (cov <= 0 || px < 0 || py < 0 || px >= kWidth || py >= kHeight) continue;
      const double depth = 1 - (rr < 1 ? rr : 1);
      const double z = std::sqrt(depth > 0 ? depth : 0);
      const double lum = smooth(-0.12, 0.12, u * lx + v * ly + z * lz);
      p.moon[p.moonCount++] = {static_cast<int16_t>(px), static_cast<int16_t>(py), lum,
                               mareShade(px, py, mx, my, nx, ny), z, cov * visible};
    }
  }
  if (sky.moonLit > 0.3 && p.day < 0.6) {  // poświata wokół jasnego Księżyca w nocy
    for (int dy = -9; dy <= 9; ++dy) {
      for (int dx = -9; dx <= 9; ++dx) {
        const double d = std::sqrt(static_cast<double>(dx * dx + dy * dy));
        if (d <= kMoonR + 0.6 || d > 9) continue;
        const int x = jsRound(mx + dx), y = jsRound(my + dy);
        if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) continue;
        const double fall = 1 - (d - kMoonR) / (9 - kMoonR);
        p.glow[p.glowCount++] = {static_cast<int16_t>(x), static_cast<int16_t>(y),
                                 0.22 * (sky.moonLit * sky.moonLit) * (1 - p.day) * (fall * fall) * visible};
      }
    }
  }
}

void prepareSun(Noise& noise, Pass& p) {
  p.sunCount = 0;
  const double h = p.h;
  if (!(h > -1.5)) return;
  const double sx = xmasSkyX(p.input.sky.sunAz), sy = xmasSkyY(h);
  const Col color = sunColor(h);
  const double cover = p.input.weather.cover;  // chmury: tarcza znika, zostaje rozmyta jasna plama
  const double radius = 2.3 + 0.6 * (1 - smooth(2, 8, h));
  const double haloRadius = 7 + 4 * cover, haloStrength = (0.35 + 0.3 * (1 - smooth(1, 8, h))) * (1 - 0.4 * cover);
  p.sunHalo = color;
  p.sunDisk = mix(color, {255, 255, 245}, 0.25 * smooth(4, 12, h));
  for (int dy = -11; dy <= 11; ++dy) {
    for (int dx = -11; dx <= 11; ++dx) {
      const int px = jsRound(sx) + dx, py = jsRound(sy) + dy;
      if (px < 0 || py < 0 || px >= kWidth || py >= kHeight) continue;
      const double d = std::sqrt((px - sx) * (px - sx) + (py - sy) * (py - sy));
      const double local = isBroken(p.input.weather) ? coverAt(noise, p, px, py) : cover;
      const double fall = 1 - d / haloRadius;
      const double halo = d < haloRadius ? haloStrength * (fall * fall) : 0;
      const double disk = clampd(radius + 0.5 - d, 0, 1) * (1 - 0.9 * local);
      if (halo > 0 || disk > 0) {
        p.sun[p.sunCount++] = {static_cast<int16_t>(px), static_cast<int16_t>(py), halo, disk};
      }
    }
  }
}

void finishPass(Noise& noise, Pass& p) {
  prepareStars(noise, p);
  prepareMoon(noise, p);
  prepareSun(noise, p);
  p.valid = true;
}

const Pass& currentPass(XmasLayers& layers, const XmasInput& in, bool incremental) {
  Pass& front = layers.pass[layers.front];
  const int64_t age = in.nowMs - front.input.nowMs;
  const bool near = front.valid && front.input.weather.kind == in.weather.kind && age >= 0 &&
                    age < 2 * kXmasSkyStepMs;
  if (front.valid && sameSlow(front.input, in)) return front;
  if (!incremental || !near) {
    ++layers.fullPasses;
    beginPass(front, in);
    skyRows(layers.noise, front, kHeight);
    finishPass(layers.noise, front);
    layers.building = false;
    return front;
  }
  // Następny krok powstaje po kawałku, a tymczasem widać poprzedni.
  Pass& back = layers.pass[1 - layers.front];
  if (!layers.building || !sameSlow(back.input, in)) {
    beginPass(back, in);
    layers.building = true;
  }
  skyRows(layers.noise, back, kRowsPerFrame);
  if (back.rows < kHeight) return front;
  finishPass(layers.noise, back);
  layers.building = false;
  layers.front = 1 - layers.front;
  return back;
}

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

void drawStars(Surface& s, const Pass& p, double t) {
  for (int i = 0; i < p.starCount; ++i) {
    const Star& o = p.stars[i];
    double b = o.base;
    if (!o.planet) {  // migoczą tylko gwiazdy, mocniej nisko nad horyzontem
      b *= 0.78 + 0.22 * std::sin(t / (260 + o.index * 23) + o.index * 1.7) * (1.2 - o.ext * 0.6);
    }
    if (o.pleiades) {
      s.put(o.x, o.y, o.color, b * 0.7);
      s.put(o.x - 1, o.y - 1, o.color, b * 0.45);
      s.put(o.x + 1, o.y, o.color, b * 0.35);
      continue;
    }
    s.put(o.x, o.y, o.color, b);
    if (o.halo > 0) {
      s.put(o.x + 1, o.y, o.color, b * o.halo);
      s.put(o.x - 1, o.y, o.color, b * o.halo);
      s.put(o.x, o.y + 1, o.color, b * o.halo);
      s.put(o.x, o.y - 1, o.color, b * o.halo);
    }
  }
}

void drawMoonAndSun(Surface& s, const Pass& p) {
  const double litShare = p.input.sky.moonLit;
  for (int i = 0; i < p.moonCount; ++i) {
    const MoonPixel& m = p.moon[i];
    const Col under = s.get(m.x, m.y);
    Col c;
    if (!(p.day > 0.5)) {
      const Col lit = scale(scale({250, 244, 214}, m.shade), 0.86 + 0.14 * m.z);
      // Światło popielate przy cienkim sierpie.
      const Col earth = mix(under, {44, 50, 76}, 0.8 * (1 - smooth(0.15, 0.45, litShare)));
      c = mix(earth, lit, m.lum);
      c = mix(c, mix(under, lit, m.lum * 0.7), p.day * 2);  // w zmierzchu tarcza mniej kontrastowa
    } else {
      const Col pale = mix(under, scale({226, 234, 246}, m.shade), 0.6);
      c = mix(under, pale, m.lum);
    }
    s.putAt(m.x, m.y, c, m.alpha);
  }
  for (int i = 0; i < p.glowCount; ++i) s.add(p.glow[i].x, p.glow[i].y, {70, 82, 112}, p.glow[i].alpha);
  for (int i = 0; i < p.sunCount; ++i) {
    const SunPixel& u = p.sun[i];
    if (u.halo > 0) s.putAt(u.x, u.y, p.sunHalo, u.halo);
    if (u.disk > 0) s.putAt(u.x, u.y, p.sunDisk, u.disk);
  }
}

void drawFireworks(Surface& s, double t) {
  struct Launcher {
    int x, y;
    Col color;
  };
  const Launcher launchers[4] = {{46, 27, col(0xff4a4a)}, {100, 21, col(0xffd23f)}, {66, 19, col(0x5ad0ff)},
                                 {28, 24, col(0x7dff7d)}};
  for (int b = 0; b < 4; ++b) {
    const Launcher& f = launchers[b];
    const double period = 3600 + b * 650;
    const double ph = std::fmod(t + b * 1300, period) / period;
    if (ph < 0.18) {
      const double y = 46 - (46 - f.y) * (ph / 0.18);
      s.put(f.x, y, col(0xfff3b0));
      s.put(f.x, y + 2, col(0xffd23f));
      s.put(f.x, y + 4, col(0xa86a1c));
      continue;
    }
    const double u = (ph - 0.18) / 0.62;
    if (u > 1) continue;
    const double r = 1 + u * 12;
    for (int k = 0; k < 18; ++k) {
      const double a = k / 18.0 * kPiX * 2 + b;
      const double px = f.x + std::cos(a) * r, py = f.y + std::sin(a) * r * 0.9 + u * u * 5;
      if (u > 0.75 && (k & 1)) continue;
      s.put(px, py, u < 0.55 ? f.color : col(0xc8d8f0));
      if (u < 0.6) s.put(f.x + std::cos(a) * r * 0.55, f.y + std::sin(a) * r * 0.5 + u * u * 3, col(0xfff3b0));
    }
  }
}

// ---------- krajobraz ----------
// Sprite'y z makiety (renifer zwrócony w prawo: dwie klatki galopu; sanie; prezenty; gwiazda).
const char* const kDeerA[] = {"........K.K.", "........KKK.", ".........BB.", "WBBBBBBBBBBN",
                              ".bbbbbbbBB..", ".bbbbbbb....", ".BB.....BB..", "B........BB."};
const char* const kDeerB[] = {"........K.K.", "........KKK.", ".........BB.", "WBBBBBBBBBBN",
                              ".bbbbbbbBB..", ".bbbbbbb....", "..B..B..B.B.", "..B..B..B.B."};
const char* const kSled[] = {
    "......WW",
    ".....WWRRR",
    "......RRRRR",
    "......WWWWWW",
    "......WSSSSW",
    "......WSSKSW",
    "......WWWWWW",
    "..RY..RWWWWRR",
    "..BbBBRRRRRRRR",
    ".BBbBBRRRRRRRRR",
    ".BBBBRRRRRRRRRRRRRRRR..RR",
    "..RRRRRRRRRRRRRRRRRRRRRRR",
    ".RYYYYYYYYYYYYYYYYYYYYYRR",
    "..RRRRRRRRRRRRRRRRRRRRR",
    "yyyyyyyyyyyyyyyyyyyyyyyyy",
    ".y...................y.y"};
const char* const kGiftA[] = {"..YY..", "RRYYRR", "RRYYRR", "YYYYYY", "RRYYRR"};
const char* const kGiftB[] = {"..WW..", "GGWWGG", "GGWWGG", "WWWWWW", "GGWWGG"};
const char* const kGiftC[] = {"..RR..", "BBRRBB", "BBRRBB", "RRRRRR", "BBRRBB"};
const char* const kStarSprite[] = {"..Y..", ".YYY.", "YYYYY", ".YYY.", ".Y.Y."};
const char* const kSnowman[] = {"....KKK....", "....KKK....", "...KKKKK...", "....WWw....", "...WKWKw...",
                                "...WWWOOO..", "....WWw....", "...RRRRR...", ".B.WWWWw.B.", "..BWWKWwB..",
                                "..WWWWWww..", ".WWWWKWWww.", ".WWWWWWWww.", "..WWWWWww.."};

bool paletteColor(char key, uint32_t nose, uint32_t& out) {
  switch (key) {
    case 'R': out = 0xff2d2d; return true;
    case 'W': out = 0xffffff; return true;
    case 'S': out = 0xffc49b; return true;
    case 'K': out = 0x4a2a14; return true;
    case 'B': out = 0xb0642c; return true;
    case 'b': out = 0xd98f4e; return true;
    case 'Y': out = 0xffd23f; return true;
    case 'y': out = 0xc79a1c; return true;
    case 'G': out = 0x12a043; return true;
    case 'N': out = nose; return true;
    default: return false;
  }
}


// Krajobraz w układzie makiety (przed odbiciem): choinka z lewej, domek z prawej.
class Land {
 public:
  explicit Land(XmasLayers& l) : l_(l) {
    std::memset(l_.land, 0, sizeof l_.land);
    l_.paintCount = 0;
  }
  void set(int x, int y, uint32_t hex, char material) {
    if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) return;
    const uint32_t key = hex | static_cast<uint32_t>(material) << 24;
    if (!(last_ < l_.paintCount && l_.paints[last_].key == key)) {
      last_ = 0;
      while (last_ < l_.paintCount && l_.paints[last_].key != key) ++last_;
      if (last_ == l_.paintCount) add(key, col(hex), material);
    }
    l_.land[y * kWidth + x] = static_cast<uint8_t>(last_ + 1);
  }
  // Farba o kolorze spoza zapisu szesnastkowego (szyba): rejestrowana raz, potem po numerze.
  int add(uint32_t key, const Col& c, char material) {
    if (l_.paintCount == kMaxPaints) return last_ = 0;
    l_.paints[l_.paintCount] = {key, c.r, c.g, c.b, material};
    return last_ = l_.paintCount++;
  }
  void fill(int x, int y, int w, int h, int paint) {
    for (int j = 0; j < h; ++j) {
      for (int i = 0; i < w; ++i) l_.land[(y + j) * kWidth + x + i] = static_cast<uint8_t>(paint + 1);
    }
  }
  void rect(int x, int y, int w, int h, uint32_t hex, char material) {
    for (int j = 0; j < h; ++j) {
      for (int i = 0; i < w; ++i) set(x + i, y + j, hex, material);
    }
  }
  template <int kRows>
  void sprite(int x, int y, const char* const (&rows)[kRows], char material) {
    for (int r = 0; r < kRows; ++r) {
      for (int k = 0; rows[r][k] != 0; ++k) {
        uint32_t hex = 0;
        if (paletteColor(rows[r][k], 0xff3030, hex)) set(x + k, y + r, hex, material);
      }
    }
  }

 private:
  XmasLayers& l_;
  int last_ = 0;
};

void buildLandscape(XmasLayers& layers, const Pass& p, int64_t animMs, bool event) {
  Land land(layers);
  const double t = static_cast<double>(animMs);
  const bool lights = p.h < 3;  // okna zapalają się, gdy Słońce schodzi poniżej 3 stopni

  const auto groundAt = [&layers](int x) { return layers.ground[x - kGroundFrom]; };
  for (int x = 0; x < kWidth; ++x) {  // wzgórza z lasem
    const int top = layers.hill[x];
    land.set(x, top, 0xd6e4f6u, 's');
    for (int y = top + 1; y < 58; ++y) land.set(x, y, 0x6884acu, 'f');
  }
  const int pines[11] = {34, 39, 45, 51, 58, 66, 72, 78, 85, 91, 96};
  const int halfWidth[6] = {0, 1, 1, 2, 2, 3};
  for (const int c : pines) {
    const int base = layers.hill[c];
    for (int r = 0; r < 6; ++r) {
      for (int i = -halfWidth[r]; i <= halfWidth[r]; ++i) {
        land.set(c + i, base - 6 + r, r == 0 ? 0xe2eeffu : 0x1a545cu, r == 0 ? 's' : 'f');
      }
    }
  }
  // domek
  constexpr int kHouseX = 110;
  for (int r = 0; r <= 8; ++r) {
    const int half = jsRound(r * 1.35);
    for (int i = -half; i <= half; ++i) {
      const bool snow = r <= 1 || (r == 8 && (i & 1) == 0);
      land.set(kHouseX + i, 36 + r, snow ? 0xffffffu : 0xb3121cu, snow ? 's' : 'o');
    }
  }
  land.rect(115, 33, 3, 8, 0x8a3b2au, 'o');
  land.rect(114, 32, 5, 1, 0xffffffu, 's');
  for (int y = 45; y < 58; ++y) {
    for (int x = 102; x < 119; ++x) land.set(x, y, (y & 1) ? 0xb8774au : 0xc9895au, 'o');
  }
  const int windows[2] = {104, 113};
  int glass = -1;
  for (int k = 0; k < 2; ++k) {
    if (lights) {
      const uint32_t warm = hashOf(std::floor(t / 700) + k * 9) > 0.86 ? 0xffb02eu : 0xffd45au;
      land.rect(windows[k], 46, 4, 4, warm, 'e');
    } else {
      // Zgaszone okno: odbicie nieba (ten sam kolor dla obu okien).
      if (glass < 0) glass = land.add(0xff000000u, mix({60, 86, 124}, p.key.zenith, 0.3), 'g');
      land.fill(windows[k], 46, 4, 4, glass);
    }
    land.rect(windows[k] + 2, 46, 1, 4, 0x7a4a2au, 'o');
    land.rect(windows[k], 48, 4, 1, 0x7a4a2au, 'o');
  }
  land.rect(108, 49, 3, 9, 0x6b3a1eu, 'o');
  land.set(110, 53, 0xffd23fu, lights ? 'e' : 'o');
  for (int k = 0; k < 4; ++k) {  // dym z komina
    const double rise = (t / 1000) * 0.18;
    const double age = std::fmod(rise + k * 0.25, 1.0);
    const double sx = 116 + std::sin(age * 5 + k) * 2 + age * 5, sy = 31 - age * 15;
    const uint32_t smoke = age < 0.6 ? 0xecf0f8u : 0xb2c4e0u;
    land.set(jsRound(sx), jsRound(sy), smoke, 'o');
    if (age < 0.35) {
      land.set(jsRound(sx + 1), jsRound(sy), smoke, 'o');
      land.set(jsRound(sx), jsRound(sy + 1), smoke, 'o');
    }
  }
  for (int x = 0; x < kWidth; ++x) {  // śnieg na ziemi
    const int g = groundAt(x);
    for (int y = g; y < kHeight; ++y) {
      land.set(x, y, y == g ? 0xffffffu : y == g + 1 ? 0xf4f9ffu : y < 60 ? 0xe8f1fcu : 0xd9e8fau, 's');
    }
  }
  if (lights) {  // ciepła poświata okien na śniegu
    const int glow[2][2] = {{104, 107}, {113, 117}};
    for (const auto& range : glow) {
      for (int x = range[0]; x <= range[1]; ++x) {
        if ((x & 1) == 0) land.set(x, groundAt(x) + 1, 0xfff0c0u, 'e');
      }
    }
  }
  // choinka
  constexpr int kTreeX = 16;
  const int tiers[4][3] = {{22, 6, 9}, {27, 8, 13}, {33, 9, 17}, {40, 10, 21}};  // y, wysokość, szerokość
  land.rect(kTreeX - 1, 49, 3, 7, 0x6b3a1eu, 'o');
  for (int tier = 0; tier < 4; ++tier) {
    const int top = tiers[tier][0], height = tiers[tier][1], widest = tiers[tier][2];
    for (int r = 0; r < height; ++r) {
      const int w = 1 + jsRound(static_cast<double>((widest - 1) * r) / (height - 1));
      const int left = kTreeX - w / 2;
      for (int i = 0; i < w; ++i) {
        uint32_t c = 0x12a043;
        if (i >= w - 3 && w > 3) c = 0x2fd05a;
        else if (i < 2 && w > 3) c = 0x0a6a2c;
        if (r == height - 1) c = 0x0a5a26;
        land.set(left + i, top + r, c, 'o');
      }
      if (r == height - 1 && tier < 3) {
        for (int i = 1; i < w - 1; i += 3) land.set(left + i, top + r, 0xffffffu, 's');
      }
    }
  }
  const int garland[16][2] = {{12, 29}, {14, 30}, {17, 30}, {19, 29}, {9, 36},  {11, 37}, {14, 38}, {18, 38},
                              {21, 37}, {23, 36}, {6, 44},  {9, 45},  {13, 46}, {18, 46}, {22, 45}, {25, 44}};
  for (const auto& g : garland) land.set(g[0], g[1], 0xffd23fu, 'o');
  const uint32_t colors[5] = {0xff2a2a, 0xffe14a, 0x3aa0ff, 0xffffff, 0x38e860};
  const int lamps[13][2] = {{16, 24}, {13, 28}, {19, 29}, {11, 33}, {16, 34}, {21, 33}, {8, 41},
                            {13, 42}, {18, 41}, {23, 41}, {16, 46}, {10, 47}, {22, 47}};
  const int64_t step = animMs / (event ? 180 : 350);
  for (int i = 0; i < 13; ++i) {
    if ((step + i * 3) % 7 == 0) continue;
    land.set(lamps[i][0], lamps[i][1], colors[(i + step) % 5], 'e');
  }
  const int baubles[5][2] = {{13, 37}, {19, 36}, {11, 45}, {20, 45}, {16, 40}};
  const uint32_t baubleColors[5] = {0xff3b3b, 0xffd23f, 0x3aa0ff, 0xff3b3b, 0xffffff};
  for (int i = 0; i < 5; ++i) {
    land.rect(baubles[i][0], baubles[i][1], 2, 2, baubleColors[i], 'o');
    land.set(baubles[i][0], baubles[i][1], 0xffffffu, 'o');
  }
  const uint32_t star = (animMs / 400) % 2 ? 0xffd23f : 0xfff3a0;
  for (int r = 0; r < 5; ++r) {
    for (int k = 0; k < 5; ++k) {
      if (kStarSprite[r][k] == 'Y') land.set(kTreeX - 2 + k, 16 + r, star, 'e');
    }
  }
  land.sprite(1, 52, kGiftA, 'o');
  land.sprite(8, 55, kGiftB, 'o');
  land.sprite(21, 54, kGiftC, 'o');
  // bałwan: biały jak śnieg (to samo światło)
  const int snowmanX = 88, snowmanY = groundAt(93) - 13;
  for (int r = 0; r < 14; ++r) {
    for (int k = 0; k < 11; ++k) {
      uint32_t c = 0;
      switch (kSnowman[r][k]) {
        case 'K': c = 0x202028; break;
        case 'W': c = 0xf6faff; break;
        case 'w': c = 0xcedcee; break;
        case 'O': c = 0xff8a1e; break;
        case 'R': c = 0xd4141f; break;
        case 'B': c = 0x6b3a1e; break;
        default: continue;
      }
      const bool white = kSnowman[r][k] == 'W' || kSnowman[r][k] == 'w';
      land.set(snowmanX + k, snowmanY + r, c, white ? 's' : 'o');
    }
  }
  if (lights) {  // ciepły odblask okien u stóp bałwana
    for (int k = 0; k < 3; ++k) {
      const int x = snowmanX + 3 + k * 2;
      land.set(x, groundAt(x) + 1, 0xffe7b0u, 'e');
    }
  }
}

// Domek z lewej, choinka z prawej (decyzja właściciela): warstwa krajobrazu w lustrzanym odbiciu.
constexpr int mirrored(int x) { return kWidth - 1 - x; }

Col objectLight(const Pass& p) {
  const double m = p.moonLight;
  return {p.key.objects.r + m * 0.10, p.key.objects.g + m * 0.12, p.key.objects.b + m * 0.16};
}

void lightLandscape(Surface& s, XmasLayers& layers, const Pass& p) {
  const Col objects = objectLight(p);
  const double m = p.moonLight, fog = fogOf(p.input.weather);
  const Col snow{p.key.snow.r + m * 0.20, p.key.snow.g + m * 0.22, p.key.snow.b + m * 0.24};
  const Col fogColor = mix({40, 48, 72}, {190, 196, 206}, p.day);
  const Col haze = mix(p.key.horizon, p.overcast, p.input.weather.cover * 0.7);
  for (int i = 0; i < layers.paintCount; ++i) {
    const XmasPaint& paint = layers.paints[i];
    Col c{paint.r, paint.g, paint.b};
    if (paint.material == 'e') {
      if (p.day > 0.3) c = mix(scale(c, 0.8), {200, 200, 190}, 0.15 * p.day);  // lampki w dzień słabsze
    } else if (paint.material == 's') {
      c = mul(c, snow);
    } else if (paint.material != 'g') {
      c = mul(c, objects);
      if (paint.material == 'f') c = mix(c, haze, 0.22 + 0.15 * p.day);
    }
    for (int k = 0; k < 3; ++k) {
      const double amount = fog * (k == 0 ? 1 : k == 1 ? 0.45 : 0.25);
      const Col out = fog > 0 && paint.material != 'e' ? mix(c, fogColor, amount) : c;
      layers.lit[i][k][0] = static_cast<float>(out.r);
      layers.lit[i][k][1] = static_cast<float>(out.g);
      layers.lit[i][k][2] = static_cast<float>(out.b);
    }
  }
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const int cell = layers.land[y * kWidth + mirrored(x)];
      if (cell == 0) continue;
      const int k = layers.paints[cell - 1].material == 'f' ? 0 : y < 52 ? 1 : 2;
      std::memcpy(s.data + (y * kWidth + x) * 3, layers.lit[cell - 1][k], sizeof layers.lit[0][0]);
    }
  }
  if (!(p.dark > 0.4)) return;
  // Poświata lampek w ciemności: jedna dioda dookoła.
  const auto emits = [&layers](int x, int y) {
    const int cell = layers.land[y * kWidth + mirrored(x)];
    return cell != 0 && layers.paints[cell - 1].material == 'e';
  };
  const int steps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (int y = 1; y < kHeight - 1; ++y) {
    for (int x = 1; x < kWidth - 1; ++x) {
      if (!emits(x, y)) continue;
      const XmasPaint& paint = layers.paints[layers.land[y * kWidth + mirrored(x)] - 1];
      for (const auto& d : steps) {
        if (!emits(x + d[0], y + d[1])) s.add(x + d[0], y + d[1], {paint.r, paint.g, paint.b}, 0.12 * p.dark);
      }
    }
  }
}

void drawSleigh(Surface& s, const Pass& p, int64_t animMs, bool event, XmasSleigh mode, XmasInfo* info) {
  if (mode == XmasSleigh::kHidden) return;
  const int64_t period = event ? 14000 : 24000, flight = event ? 9500 : 15500;
  const int64_t length = mode == XmasSleigh::kAlways ? flight : period;
  const int64_t n = animMs / length, q = animMs % length;
  if (q >= flight) return;
  // Co drugi przelot w przeciwną stronę, trochę wyżej.
  const int dir = n % 2 == 0 ? 1 : -1;
  const double u = static_cast<double>(q) / static_cast<double>(flight);
  const int baseX = dir > 0 ? jsRound(-62 + u * 196) : jsRound(132 - u * 196);
  const int top = jsRound((dir > 0 ? 17 : 13) + 4 * std::sin(static_cast<double>(q) / 1500));
  const double t = static_cast<double>(animMs);
  // Odcień otoczenia, ale najjaśniejszy kanał co najmniej 0,8; przy pełni srebrzyście.
  const Col objects = objectLight(p);
  double strongest = objects.r > objects.g ? objects.r : objects.g;
  if (objects.b > strongest) strongest = objects.b;
  const double boost = 0.8 / strongest > 1 ? 0.8 / strongest : 1;
  const auto limited = [boost](double v) { return v * boost < 1.05 ? v * boost : 1.05; };
  Col light{limited(objects.r), limited(objects.g), limited(objects.b)};
  light = mix(light, {0.86, 0.9, 0.98}, 0.6 * p.moonLight * p.dark);
  if (info != nullptr) {
    info->sleighDirection = dir;
    info->sleighLight[0] = light.r, info->sleighLight[1] = light.g, info->sleighLight[2] = light.b;
  }
  const auto lp = [&](int x, int y, const Col& c, bool emits) {
    s.putAt(baseX + (dir > 0 ? x : 55 - x), top + y, emits ? c : mul(c, light));
  };
  for (int x = 22; x < 56; x += 2) {  // lina
    lp(x, jsRound(9 + std::sin((baseX + x) / 5.0)), col(0xffd23f), p.dark > 0.5);
  }
  const auto sprite = [&](int x0, int y0, const char* const* rows, int count, uint32_t nose) {
    for (int r = 0; r < count; ++r) {
      for (int k = 0; rows[r][k] != 0; ++k) {
        uint32_t hex = 0;
        if (paletteColor(rows[r][k], nose, hex)) lp(x0 + k, y0 + r, col(hex), rows[r][k] == 'N');
      }
    }
  };
  sprite(0, 0, kSled, 16, 0xff3030);
  const bool second = (animMs / 170) % 2 != 0;
  for (int k = 0; k < 2; ++k) {  // Rudolf biegnie z przodu
    sprite(27 + k * 15, 3 + jsRound(std::sin(t / 260 + k * 1.6)), second ? kDeerB : kDeerA, 8,
           k == 1 ? 0xff3030 : 0x4a2a14);
  }
  const int noseX = 27 + 15 + 11, noseY = 6 + jsRound(std::sin(t / 260 + 1.6));
  if ((animMs / 250) % 2) {
    lp(noseX + 1, noseY, col(0xff9a9a), true);
    lp(noseX, noseY - 1, col(0xff7070), true);
    lp(noseX, noseY + 1, col(0xff7070), true);
  }
  for (int k = 0; k < 12; ++k) {  // iskry za saniami
    if ((k + animMs / 130) % 3 == 0) continue;
    lp(jsRound(-2 - k * 3.2), 12 + jsRound(2 * std::sin(k * 1.3 + t / 200)),
       col(k < 4 ? 0xfff3b0 : k < 8 ? 0xffd23f : 0xb8d4ff), true);
  }
}

void drawPrecipitation(Surface& s, const XmasLayers& layers, const Pass& p, double t) {
  const Col near = mix({168, 196, 232}, {255, 255, 255}, p.day), far = mix({110, 140, 190}, {214, 228, 246}, p.day);
  const auto ground = [&layers](int x) { return layers.ground[mirrored(x) - kGroundFrom]; };
  const int flakes = flakesOf(p.input.weather);
  for (int i = 0; i < flakes; ++i) {
    const XmasFlake& f = layers.flakes[i];
    const double fallen = t * f.speed / 1000;
    const double y = std::fmod(f.y + fallen, 64.0);
    const double sway = std::sin(t / 1100 + i) * 2.4;
    const double x = std::fmod(std::fmod(f.x + sway, 128.0) + 128, 128.0);
    if (y >= ground(jsRound(x)) - 1) continue;
    s.put(x, y, f.close ? near : far);
    if (f.close) {
      s.put(x + 1, y, far, 0.6);
      s.put(x - 1, y, far, 0.6);
      s.put(x, y + 1, far, 0.6);
      s.put(x, y - 1, far, 0.6);
    }
  }
  if (p.input.weather.kind != XmasKind::kRain) return;
  const Col drop = mix({70, 90, 130}, {150, 170, 200}, p.day), tail = mix({50, 66, 100}, {120, 140, 170}, p.day);
  for (int i = 0; i < 40; ++i) {
    const double y = std::fmod(layers.flakes[i].drop + t * 0.05, 64.0), x = layers.flakes[i].column;
    if (y < ground(jsRound(x)) - 1) {
      s.put(x, y, drop, 0.8);
      s.put(x, y - 1, tail, 0.5);
    }
  }
}

// ---------- data i napis ----------
struct Caption {
  std::string text;
  std::string date;  // u góry; pusta od 2 do 5.01
  bool event = false;
};

std::string twoDigits(int v) {
  return std::string{static_cast<char>('0' + v / 10 % 10), static_cast<char>('0' + v % 10)};
}

Caption captionFor(const LocalTime& t) {
  const char* const weekdays[7] = {"PN", "WT", "SR", "CZ", "PT", "SB", "ND"};
  const std::string date = std::string(weekdays[t.weekday]) + " " + twoDigits(t.day) + "." + twoDigits(t.month);
  const int month = t.month, day = t.day;
  const auto daysTo = [&t](int m, int d) {
    return static_cast<int>(daysFromCivil(t.year, m, d) - daysFromCivil(t.year, t.month, t.day));
  };
  if (month == 12 && day == 6) return {"MIKOLAJKI DZIS!", date, true};
  if (month == 12 && day == 24) return {"WESOLEJ WIGILII!", date, true};
  if (month == 12 && (day == 25 || day == 26)) return {"WESOLYCH SWIAT!", date, true};
  if (month == 12 && day == 31) return {"SYLWESTER DZIS!", date, true};
  if (month == 1 && day == 1) return {"SZCZESLIWEGO " + std::to_string(t.year), date, true};
  if (month == 1 && day == 6) return {"TRZECH KROLI", date, true};
  if (month == 1) return {date, day >= 2 && day <= 5 ? std::string() : date, false};
  if (month == 12 && day == 23) return {"WIGILIA JUTRO!", date, false};
  const bool toNewYear = month == 12 && day >= 27;
  const int n = toNewYear ? daysTo(12, 31) : daysTo(12, 24);
  const std::string days = std::to_string(n) + (n == 1 ? " DZIEN" : " DNI");
  const std::string full = (toNewYear ? "DO SYLWESTRA " : "DO WIGILII ") + days;
  if (textWidth(full, kF3) <= kMessageMaxWidth) return {full, date, false};
  return {(toNewYear ? "SYLWESTER ZA " : "WIGILIA ZA ") + std::to_string(n) + "D", date, false};
}

const char* iconFor(const XmasWeather& w, bool sunUp) {
  switch (w.kind) {
    case XmasKind::kSnow: return "snow";
    case XmasKind::kRain: return "rain";
    case XmasKind::kFog: return "fog";
    case XmasKind::kOvercast: return "cloud";
    case XmasKind::kBroken: return sunUp ? "part" : "npart";
    case XmasKind::kClear: break;
  }
  return sunUp ? "sun" : "moon";
}

void drawTexts(Canvas& frame, const Pass& p, const XmasInput& in, const LocalTime& now, const Caption& caption,
               bool firstStar) {
  const Rgb shade = rgb(0x0a1a3c), white = rgb(0xffffff);
  const bool bright = p.day > 0.35;  // na jasnym niebie cień pod napisami
  const auto text = [&](int x, int y, std::string_view s, const Font& font, Rgb c) {
    if (bright) drawText(frame, x + 1, y + 1, s, font, shade);
    drawText(frame, x, y, s, font, c);
  };
  const std::string clock = twoDigits(now.hour) + ":" + twoDigits(now.minute);
  text(2, 1, clock, kF5, white);
  text(2 + textWidth(clock, kF5) + 2, 3, ":" + twoDigits(now.second), kF3, bright ? rgb(0xd8eaff) : rgb(0x8fc2ff));
  if (!caption.date.empty()) text(2, 10, caption.date, kF3, bright ? white : rgb(0xbcd8ff));
  if (!std::isnan(in.temp)) {
    const std::string temp = toFixed(roundHalfUp(in.temp), 0) + "°";
    if (bright) drawTextRight(frame, 128, 1, temp, kF5, shade);
    drawTextRight(frame, 127, 0, temp, kF5, in.denied ? color::kYellow : white);
    const int thermometerX = 127 - textWidth(temp, kF5) - 8;
    drawIcon(frame, thermometerX, 0, roundHalfUp(in.temp) < 0 ? "thermc" : "therm");
    drawIcon(frame, thermometerX - 9, 0, iconFor(in.weather, p.h > 0));
  }
  const std::string message = firstStar ? std::string("JEST GWIAZDKA!") : caption.text;
  const int width = textWidth(message, kF3);
  const int x = jsRound(64 - width / 2.0) + 1;
  if (caption.event) {
    const int banner = width + 8 < 72 ? width + 8 : 72;
    const int left = jsRound(64 - banner / 2.0) + 1;
    frame.rect(left, 55, banner, 9, rgb(0xc4121c));
    const int64_t shift = in.animMs / 150;
    for (int i = left; i < left + banner; ++i) {
      frame.set(i, 55, (i + shift) % 4 == 0 ? rgb(0xffd23f) : rgb(0x7a0a12));
    }
    drawText(frame, x, 58, message, kF3, white);
  } else if (!message.empty()) {
    // Odstępstwo od makiety (decyzja właściciela, 3.12.2026): czerwień ginęła na śniegu i krajobrazie.
    // Napis na ciemnogranatowej podkładce z 1 diodą marginesu, litery jasnobursztynowe (kontrast z jasności,
    // nie z koloru), świąteczny akcent w czerwonym obramowaniu podkładki.
    const int plate = width + 4 < 72 ? width + 4 : 72;
    const int left = jsRound(64 - plate / 2.0) + 1;
    frame.rect(left, 55, plate, 9, rgb(0xc4121c));
    frame.rect(left + 1, 56, plate - 2, 7, rgb(0x0a1a3c));
    drawText(frame, x, 57, message, kF3, rgb(0xffe9a8));
  }
}

}  // namespace

void drawXmasScene(Canvas& frame, const XmasInput& in, XmasLayers& layers, bool incremental, XmasInfo* info) {
  const Pass& p = currentPass(layers, in, incremental);
  const LocalTime now = toWarsaw(in.nowMs);
  const Caption caption = captionFor(now);
  const double t = static_cast<double>(in.animMs);
  if (info != nullptr) *info = XmasInfo();

  std::memcpy(layers.work, p.sky, sizeof layers.work);
  Surface s{layers.work};
  drawStars(s, p, t);
  drawMoonAndSun(s, p);
  const bool newYear = (now.month == 12 && now.day == 31) || (now.month == 1 && now.day == 1);
  if (newYear && p.h < -4) drawFireworks(s, t);
  buildLandscape(layers, p, in.animMs, caption.event);
  lightLandscape(s, layers, p);
  drawSleigh(s, p, in.animMs, caption.event, in.sleigh, info);
  drawPrecipitation(s, layers, p, t);

  // Pierwsza gwiazdka w Wigilię, po zachodzie Słońca: napis zawsze (także przy chmurach, decyzja
  // właściciela z 1.12.2026), migające światełko tylko na obiekcie, który naprawdę widać.
  const bool eve = now.month == 12 && now.day == 24 && p.input.sky.sunAz > 180;
  const auto after = [&p](bool has, double height) { return has && p.h < (height < -0.8 ? height : -0.8); };
  if (eve && after(p.hasFirst, p.firstHeight) && p.h > p.firstHeight - 3.5) {
    const double a = 0.55 + 0.45 * std::sin(t / 300);
    const Col light{255, 236, 150};
    const int cross[4][2] = {{2, 0}, {-2, 0}, {0, 2}, {0, -2}};
    const int corners[4][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    for (const auto& d : cross) s.put(p.firstX + d[0], p.firstY + d[1], light, a * 0.7);
    for (const auto& d : corners) s.put(p.firstX + d[0], p.firstY + d[1], light, a * 0.25);
  }
  const bool firstStar = eve && after(p.hasSkyFirst, p.skyFirstHeight) && p.h > p.skyFirstHeight - 6;

  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const float* v = layers.work + (y * kWidth + x) * 3;
      const auto byte = [](float value) {
        if (!(value > 0)) return static_cast<uint8_t>(0);
        if (value >= 255) return static_cast<uint8_t>(255);
        int whole = static_cast<int>(value);
        if (value - static_cast<float>(whole) >= 0.5F) ++whole;
        return static_cast<uint8_t>(whole);
      };
      frame.set(x, y, {byte(v[0]), byte(v[1]), byte(v[2])});
    }
  }
  drawTexts(frame, p, in, now, caption, firstStar);
  if (info != nullptr) {
    info->caption = firstStar ? "JEST GWIAZDKA!" : caption.text;
    info->firstObject = p.firstIndex;
    for (int i = 0; i < p.starCount; ++i) info->visible |= uint64_t{1} << p.stars[i].index;
  }
}

namespace {
XmasInput makeInput(int64_t nowMs, int64_t screenMs, const BoardData& data, const Settings& settings, XmasLayers& layers) {
  XmasInput in;
  in.nowMs = nowMs;
  in.animMs = screenMs > 0 ? screenMs : 0;
  const int64_t step = nowMs - nowMs % kXmasSkyStepMs;
  in.cloudMs = step % kDayMs;
  if (layers.viewStep != step || layers.viewLat != settings.latitude || layers.viewLon != settings.longitude) {
    layers.view = computeSkyView(step, settings.latitude, settings.longitude);
    layers.viewStep = step;
    layers.viewLat = settings.latitude;
    layers.viewLon = settings.longitude;
  }
  in.sky = layers.view;
  in.weather = xmasWeather(data.weather);
  in.temp = data.weather.temp;
  in.denied = data.accessDenied;
  return in;
}
}  // namespace

bool prewarmXmas(XmasLayers& layers, int64_t nowMs, const BoardData& data, const Settings& settings, int rows) {
  const XmasInput in = makeInput(nowMs, 0, data, settings, layers);
  Pass& front = layers.pass[layers.front];
  if (front.valid && sameSlow(front.input, in)) return false;  // niebo na ten krok już jest
  Pass& back = layers.pass[1 - layers.front];
  if (!layers.building || !sameSlow(back.input, in)) {
    beginPass(back, in);
    layers.building = true;
  }
  skyRows(layers.noise, back, rows > 0 ? rows : 1);
  if (back.rows < kHeight) return true;
  finishPass(layers.noise, back);
  layers.building = false;
  layers.front = 1 - layers.front;
  ++layers.prewarmed;
  return true;
}

int xmasFullPasses(const XmasLayers& layers) { return layers.fullPasses; }

void drawXmasScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data, const Settings& settings,
                    XmasLayers& layers, bool incremental, XmasInfo* info) {
  const XmasInput in = makeInput(nowMs, screenMs, data, settings, layers);
  drawXmasScene(frame, in, layers, incremental, info);
}

}  // namespace tablica
