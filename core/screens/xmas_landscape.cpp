// Ekran świąteczny: krajobraz, sanie i opady.
#include "xmas_internal.h"

namespace tablica {
namespace xmas_detail {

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
  const int64_t period = event ? 14000 : 24000, ride = event ? kSleighRideEventMs : kSleighRideMs;
  // kAlways (makieta): przelot za przelotem bez ogona. Zwykły tryb: przelot dłuższy o ogon iskier, żeby ostatnia iskra
  // zjechała za brzeg (prędkość ta sama, więc pierwsza część przelotu jest identyczna jak w makiecie).
  const int64_t flight = mode == XmasSleigh::kAlways ? ride : sleighFlightMs(event);
  const int64_t length = mode == XmasSleigh::kAlways ? flight : period;
  const int64_t n = animMs / length, q = animMs % length;
  if (q >= flight) return;
  // Co drugi przelot w przeciwną stronę, trochę wyżej.
  const int dir = n % 2 == 0 ? 1 : -1;
  const double u = static_cast<double>(q) / static_cast<double>(ride);  // może przekroczyć 1 w ogonie przelotu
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

}  // namespace xmas_detail
}  // namespace tablica
