// Przeniesione z design/finalna/zrodla_js/xmas.js: te same wzory i ta sama kolejność rysowania,
// więc wynik zgadza się z makietą co do diody. Różnice zatwierdzone przez właściciela (30.11.2026):
// od 2 do 5.01 na dole sama data bez napisu, 6.01 TRZECH KROLI w trybie event,
// przejaśnienia od 7 do 16 ze słońcem zamiast księżyca (1.12.2026).
#include "xmas_screen.h"

#include <cmath>
#include <string>
#include <string_view>

#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../symbols.h"
#include "../text.h"

namespace tablica {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kMessageMaxWidth = 66;

// Math.round z JavaScriptu.
int jsRound(double v) { return static_cast<int>(std::floor(v + 0.5)); }

double hashOf(double n) {
  const double scaled = n * 127.1;
  const double s = std::sin(scaled + 311.7) * 43758.5453;
  return s - std::floor(s);
}

void dot(Canvas& frame, double x, double y, Rgb c) { frame.set(jsRound(x), jsRound(y), c); }

struct Palette {
  Rgb nose;  // nos renifera: czerwony tylko u prowadzącego
};

bool paletteColor(char key, const Palette& palette, Rgb& out) {
  switch (key) {
    case 'R': out = rgb(0xff2d2d); return true;
    case 'W': out = rgb(0xffffff); return true;
    case 'S': out = rgb(0xffc49b); return true;
    case 'K': out = rgb(0x4a2a14); return true;
    case 'B': out = rgb(0xb0642c); return true;
    case 'b': out = rgb(0xd98f4e); return true;
    case 'Y': out = rgb(0xffd23f); return true;
    case 'y': out = rgb(0xc79a1c); return true;
    case 'G': out = rgb(0x12a043); return true;
    case 'N': out = palette.nose; return true;
    default: return false;
  }
}

template <int kRows>
void sprite(Canvas& frame, double x, double y, const char* const (&rows)[kRows], const Palette& palette) {
  const int left = jsRound(x), top = jsRound(y);
  for (int r = 0; r < kRows; ++r) {
    for (int k = 0; rows[r][k] != 0; ++k) {
      Rgb c;
      if (paletteColor(rows[r][k], palette, c)) frame.set(left + k, top + r, c);
    }
  }
}

// Renifer zwrócony w prawo, dwie klatki galopu.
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
// W prezencie C litera B w makiecie to kolor "B" z palety sceny (brąz).
const char* const kGiftC[] = {"..RR..", "BBRRBB", "BBRRBB", "RRRRRR", "BBRRBB"};
const char* const kStar[] = {"..Y..", ".YYY.", "YYYYY", ".YYY.", ".Y.Y."};

// ---------- data i napis ----------
struct Caption {
  std::string text;
  bool event = false;
  bool dateOnly = false;  // sama data na dole, bez napisu i bez daty u góry
};

std::string twoDigits(int v) {
  return std::string{static_cast<char>('0' + v / 10 % 10), static_cast<char>('0' + v % 10)};
}

Caption captionFor(const LocalTime& t, const std::string& dateText) {
  const int month = t.month, day = t.day;
  const auto daysTo = [&t](int m, int d) {
    return static_cast<int>(daysFromCivil(t.year, m, d) - daysFromCivil(t.year, t.month, t.day));
  };
  if (month == 12 && day == 6) return {"MIKOLAJKI DZIS!", true};
  if (month == 12 && day == 24) return {"WESOLEJ WIGILII!", true};
  if (month == 12 && (day == 25 || day == 26)) return {"WESOLYCH SWIAT!", true};
  if (month == 12 && day == 31) return {"SYLWESTER DZIS!", true};
  if (month == 1 && day == 1) return {"SZCZESLIWEGO " + std::to_string(t.year), true};
  if (month == 1 && day == 6) return {"TRZECH KROLI", true};
  if (month == 1 && day >= 2 && day <= 5) return {dateText, false, true};
  if (month == 12 && day == 23) return {"WIGILIA JUTRO!"};

  const bool toNewYear = month == 12 && day >= 27;
  const int n = toNewYear ? daysTo(12, 31) : daysTo(12, 24);
  const std::string days = std::to_string(n) + (n == 1 ? " DZIEN" : " DNI");
  const std::string full = (toNewYear ? "DO SYLWESTRA " : "DO WIGILII ") + days;
  if (textWidth(full, kF3) <= kMessageMaxWidth) return {full};
  return {(toNewYear ? "SYLWESTER ZA " : "WIGILIA ZA ") + std::to_string(n) + "D"};
}

// ---------- tło ----------
void drawSky(Canvas& frame) {
  const Rgb bands[8] = {rgb(0x091a52), rgb(0x0b2262), rgb(0x0e2c74), rgb(0x143a88),
                        rgb(0x1c4a9a), rgb(0x285eae), rgb(0x3b74c0), rgb(0x5a8ccf)};
  const int starts[8] = {0, 9, 17, 24, 31, 37, 42, 47};
  for (int y = 0; y < kHeight; ++y) {
    int b = 0;
    for (int i = 0; i < 8; ++i) {
      if (y >= starts[i]) b = i;
    }
    for (int x = 0; x < kWidth; ++x) {
      // Szachownica na granicy pasów.
      const bool dither = b < 7 && y == starts[b + 1] - 1 && ((x + y) & 1) == 0;
      frame.set(x, y, bands[dither ? b + 1 : b]);
    }
  }
}

void drawStarsAndMoon(Canvas& frame, double t) {
  const int stars[14][2] = {{5, 19},   {24, 22},  {40, 17}, {52, 31},  {60, 20},  {70, 15}, {100, 16},
                            {119, 24}, {96, 33},  {112, 38}, {34, 34}, {64, 36},  {124, 14}, {8, 33}};
  for (int i = 0; i < 14; ++i) {
    const double v = (std::sin(t / 520 + i * 2.1) + 1) / 2;
    const Rgb c = v > 0.66 ? rgb(0xffffff) : v > 0.33 ? rgb(0xa9c4f0) : rgb(0x6f90d0);
    const int x = stars[i][0], y = stars[i][1];
    frame.set(x, y, c);
    if (v > 0.8 && i % 3 == 0) {
      const Rgb ray = rgb(0x7fa2e0);
      frame.set(x - 1, y, ray);
      frame.set(x + 1, y, ray);
      frame.set(x, y - 1, ray);
      frame.set(x, y + 1, ray);
    }
  }
  constexpr int kMoonX = 82, kMoonY = 27;
  for (int dy = -11; dy <= 11; ++dy) {
    for (int dx = -11; dx <= 11; ++dx) {
      const int d2 = dx * dx + dy * dy;
      if (d2 <= 67) {  // promień 8,2
        frame.set(kMoonX + dx, kMoonY + dy, dx + dy > 9 ? rgb(0xf1e29a) : rgb(0xfff6c8));
      } else if (d2 <= 116 && ((dx + dy) & 1) == 0) {  // aura do 10,8
        frame.set(kMoonX + dx, kMoonY + dy, rgb(0x4a7fd0));
      }
    }
  }
  const int craters[8][2] = {{-3, -2}, {-4, -1}, {2, 3}, {3, 2}, {1, -4}, {-2, 4}, {3, -1}, {4, -1}};
  for (const auto& c : craters) frame.set(kMoonX + c[0], kMoonY + c[1], rgb(0xecd985));
}

void drawFireworks(Canvas& frame, double t) {
  struct Launcher {
    int x, y;
    Rgb color;
  };
  const Launcher launchers[4] = {{46, 27, rgb(0xff4a4a)}, {100, 21, rgb(0xffd23f)}, {66, 19, rgb(0x5ad0ff)},
                                 {28, 24, rgb(0x7dff7d)}};
  const Rgb trail = rgb(0xfff3b0);
  for (int b = 0; b < 4; ++b) {
    const Launcher& f = launchers[b];
    const double period = 3600 + b * 650;
    const double ph = std::fmod(t + b * 1300, period) / period;
    if (ph < 0.18) {  // rakieta leci w górę
      const double y = 46 - (46 - f.y) * (ph / 0.18);
      dot(frame, f.x, y, trail);
      dot(frame, f.x, y + 2, rgb(0xffd23f));
      dot(frame, f.x, y + 4, rgb(0xa86a1c));
      continue;
    }
    const double u = (ph - 0.18) / 0.62;
    if (u > 1) continue;
    const double r = 1 + u * 12;
    for (int k = 0; k < 18; ++k) {
      const double a = k / 18.0 * kPi * 2 + b;
      const double px = f.x + std::cos(a) * r, py = f.y + std::sin(a) * r * 0.9 + u * u * 5;
      if (u > 0.75 && (k & 1)) continue;
      dot(frame, px, py, u < 0.55 ? f.color : rgb(0xc8d8f0));
      if (u < 0.6) dot(frame, f.x + std::cos(a) * r * 0.55, f.y + std::sin(a) * r * 0.5 + u * u * 3, trail);
    }
    if (u < 0.2) frame.set(f.x, f.y, rgb(0xffffff));
  }
}

void drawShootingStar(Canvas& frame, double t) {
  const double u = std::fmod(t, 9000) / 9000;
  if (u >= 0.08) return;
  const double p = u / 0.08, x = 120 - p * 46, y = 9 + p * 13;
  dot(frame, x, y, rgb(0xffffff));
  dot(frame, x + 1, y - 0.4, rgb(0xbcd8ff));
  dot(frame, x + 2, y - 0.8, rgb(0x7fa2e0));
  dot(frame, x + 3.5, y - 1.3, rgb(0x4a6fb8));
}

int hillY(int x) { return 48 + jsRound(1.8 * std::sin(x / 9.0 + 0.4) + 1.2 * std::sin(x / 3.1)); }
int groundY(int x) { return 53 + jsRound(1.5 * std::sin(x / 7.0) + 1.0 * std::sin(x / 2.7 + 1)); }

void drawHills(Canvas& frame) {
  for (int x = 0; x < kWidth; ++x) {
    const int top = hillY(x);
    frame.set(x, top, rgb(0x9cc2f0));
    for (int y = top + 1; y < 58; ++y) frame.set(x, y, rgb(0x2e5fa6));
  }
  const int pines[11] = {34, 39, 45, 51, 58, 66, 72, 78, 85, 91, 96};
  const int halfWidth[6] = {0, 1, 1, 2, 2, 3};
  for (const int c : pines) {
    const int base = hillY(c);
    for (int r = 0; r < 6; ++r) {
      for (int i = -halfWidth[r]; i <= halfWidth[r]; ++i) {
        frame.set(c + i, base - 6 + r, r == 0 ? rgb(0xcfe4ff) : rgb(0x17506a));
      }
    }
  }
}

void drawHouse(Canvas& frame, double t) {
  constexpr int kHouseX = 110;
  for (int r = 0; r <= 8; ++r) {  // dach z czapą śniegu
    const int half = jsRound(r * 1.35);
    for (int i = -half; i <= half; ++i) {
      const bool snow = r <= 1 || (r == 8 && (i & 1) == 0);
      frame.set(kHouseX + i, 36 + r, snow ? rgb(0xffffff) : rgb(0xb3121c));
    }
  }
  frame.rect(115, 33, 3, 8, rgb(0x8a3b2a));
  frame.rect(114, 32, 5, 1, rgb(0xffffff));
  for (int y = 45; y < 58; ++y) {
    for (int x = 102; x < 119; ++x) frame.set(x, y, (y & 1) ? rgb(0xb8774a) : rgb(0xc9895a));
  }
  const int windows[2] = {104, 113};
  const Rgb cross = rgb(0x7a4a2a);
  for (int k = 0; k < 2; ++k) {
    const Rgb warm = hashOf(std::floor(t / 700) + k * 9) > 0.86 ? rgb(0xffb02e) : rgb(0xffd45a);
    frame.rect(windows[k], 46, 4, 4, warm);
    frame.rect(windows[k] + 2, 46, 1, 4, cross);
    frame.rect(windows[k], 48, 4, 1, cross);
  }
  frame.rect(108, 49, 3, 9, rgb(0x6b3a1e));
  frame.set(110, 53, rgb(0xffd23f));
  for (int k = 0; k < 4; ++k) {  // dym z komina
    const double rise = (t / 1000) * 0.18;
    const double age = std::fmod(rise + k * 0.25, 1.0);
    const double x = 116 + std::sin(age * 5 + k) * 2 + age * 5, y = 31 - age * 15;
    dot(frame, x, y, age < 0.6 ? rgb(0xf0f5ff) : rgb(0xa9c4f0));
    if (age < 0.35) {
      dot(frame, x + 1, y, rgb(0xf0f5ff));
      dot(frame, x, y + 1, rgb(0xf0f5ff));
    }
  }
}

void drawGround(Canvas& frame) {
  for (int x = 0; x < kWidth; ++x) {
    const int g = groundY(x);
    for (int y = g; y < kHeight; ++y) {
      frame.set(x, y, y == g ? rgb(0xffffff) : y == g + 1 ? rgb(0xf4f9ff) : y < 60 ? rgb(0xe8f1fc) : rgb(0xd9e8fa));
    }
  }
  const int glow[2][2] = {{104, 107}, {113, 117}};  // ciepła poświata okien na śniegu
  for (const auto& range : glow) {
    for (int x = range[0]; x <= range[1]; ++x) {
      if ((x & 1) == 0) frame.set(x, groundY(x) + 1, rgb(0xfff0c0));
    }
  }
}

void drawTree(Canvas& frame, int64_t nowMs, bool event) {
  constexpr int kTreeX = 16;
  const int tiers[4][3] = {{22, 6, 9}, {27, 8, 13}, {33, 9, 17}, {40, 10, 21}};  // y, wysokość, szerokość
  frame.rect(kTreeX - 1, 49, 3, 7, rgb(0x6b3a1e));
  for (int tier = 0; tier < 4; ++tier) {
    const int top = tiers[tier][0], height = tiers[tier][1], widest = tiers[tier][2];
    for (int r = 0; r < height; ++r) {
      const int w = 1 + jsRound(static_cast<double>((widest - 1) * r) / (height - 1));
      const int left = kTreeX - w / 2;
      for (int i = 0; i < w; ++i) {
        Rgb c = rgb(0x12a043);
        if (i >= w - 3 && w > 3) c = rgb(0x2fd05a);
        else if (i < 2 && w > 3) c = rgb(0x0a6a2c);
        if (r == height - 1) c = rgb(0x0a5a26);
        frame.set(left + i, top + r, c);
      }
      if (r == height - 1 && tier < 3) {
        for (int i = 1; i < w - 1; i += 3) frame.set(left + i, top + r, rgb(0xffffff));
      }
    }
  }
  const int garland[16][2] = {{12, 29}, {14, 30}, {17, 30}, {19, 29}, {9, 36},  {11, 37}, {14, 38}, {18, 38},
                              {21, 37}, {23, 36}, {6, 44},  {9, 45},  {13, 46}, {18, 46}, {22, 45}, {25, 44}};
  for (const auto& g : garland) frame.set(g[0], g[1], rgb(0xffd23f));
  const Rgb colors[5] = {rgb(0xff2a2a), rgb(0xffe14a), rgb(0x3aa0ff), rgb(0xffffff), rgb(0x38e860)};
  const int lights[13][2] = {{16, 24}, {13, 28}, {19, 29}, {11, 33}, {16, 34}, {21, 33}, {8, 41},
                             {13, 42}, {18, 41}, {23, 41}, {16, 46}, {10, 47}, {22, 47}};
  const int64_t step = nowMs / (event ? 180 : 350);
  for (int i = 0; i < 13; ++i) {
    if ((step + i * 3) % 7 == 0) continue;
    frame.set(lights[i][0], lights[i][1], colors[(i + step) % 5]);
  }
  struct Bauble {
    int x, y;
    Rgb color;
  };
  const Bauble baubles[5] = {{13, 37, rgb(0xff3b3b)}, {19, 36, rgb(0xffd23f)}, {11, 45, rgb(0x3aa0ff)},
                             {20, 45, rgb(0xff3b3b)}, {16, 40, rgb(0xffffff)}};
  for (const Bauble& b : baubles) {
    frame.rect(b.x, b.y, 2, 2, b.color);
    frame.set(b.x, b.y, rgb(0xffffff));
  }
  const Rgb star = (nowMs / 400) % 2 ? rgb(0xffd23f) : rgb(0xfff3a0);
  for (int r = 0; r < 5; ++r) {
    for (int k = 0; k < 5; ++k) {
      if (kStar[r][k] == 'Y') frame.set(kTreeX - 2 + k, 16 + r, star);
    }
  }
  const Palette plain{rgb(0xff3030)};
  sprite(frame, 1, 52, kGiftA, plain);
  sprite(frame, 8, 55, kGiftB, plain);
  sprite(frame, 21, 54, kGiftC, plain);
}

void drawSleigh(Canvas& frame, int64_t nowMs, bool event) {
  const int64_t period = event ? 14000 : 24000, flight = event ? 9500 : 15500;
  const int64_t q = nowMs % period;
  if (q >= flight) return;
  const double t = static_cast<double>(nowMs);
  const double progress = static_cast<double>(q) / static_cast<double>(flight);
  const double x = -62 + progress * (128 + 62 + 6);
  const double y = 17 + 4 * std::sin(static_cast<double>(q) / 1500);
  for (double rope = x + 22; rope < x + 56; rope += 2) dot(frame, rope, y + 9 + std::sin(rope / 5), rgb(0xffd23f));
  const Palette plain{rgb(0xff3030)};
  sprite(frame, x, y, kSled, plain);
  const bool second = (nowMs / 170) % 2 != 0;
  for (int k = 0; k < 2; ++k) {
    const double rx = x + 27 + k * 15;
    const double ry = y + 3 + jsRound(std::sin(t / 260 + k * 1.6));
    const Palette palette{k == 1 ? rgb(0xff3030) : rgb(0x4a2a14)};  // Rudolf biegnie z przodu
    if (second) sprite(frame, rx, ry, kDeerB, palette);
    else sprite(frame, rx, ry, kDeerA, palette);
  }
  const double noseX = x + 27 + 15 + 11;
  const double noseY = y + 6 + jsRound(std::sin(t / 260 + 1.6));
  if ((nowMs / 250) % 2) {
    dot(frame, noseX + 1, noseY, rgb(0xff9a9a));
    dot(frame, noseX, noseY - 1, rgb(0xff7070));
    dot(frame, noseX, noseY + 1, rgb(0xff7070));
  }
  for (int k = 0; k < 12; ++k) {  // iskry za saniami
    if ((k + nowMs / 130) % 3 == 0) continue;
    dot(frame, x - 2 - k * 3.2, y + 12 + jsRound(2 * std::sin(k * 1.3 + t / 200)),
        k < 4 ? rgb(0xfff3b0) : k < 8 ? rgb(0xffd23f) : rgb(0xb8d4ff));
  }
}

void drawSnowfall(Canvas& frame, double t, int flakes) {
  for (int i = 0; i < flakes; ++i) {
    const double spread = hashOf(i) * 9;
    const double speed = 5 + spread;
    const double fallen = t * speed / 1000;
    const double y = std::fmod(hashOf(i + 99) * 64 + fallen, 64.0);
    const double sway = std::sin(t / 1100 + i) * 2.4;
    const double x = std::fmod(std::fmod(hashOf(i + 7) * 128 + sway, 128.0) + 128, 128.0);
    if (y >= groundY(jsRound(x)) - 1) continue;
    const bool near = hashOf(i + 31) > 0.78;
    dot(frame, x, y, near ? rgb(0xffffff) : rgb(0xc6dcf6));
    if (near) {
      const Rgb edge = rgb(0x9ec0ee);
      dot(frame, x - 1, y, edge);
      dot(frame, x + 1, y, edge);
      dot(frame, x, y - 1, edge);
      dot(frame, x, y + 1, edge);
    }
  }
}

// Nazwa ikony z danych na ikonę z tego ekranu; nullptr = brak.
const char* iconFor(std::string_view icon, int hour) {
  const bool daylight = hour >= 7 && hour < 16;
  if (icon == "sun" || icon == "moon") return daylight ? "sun" : "moon";
  if (icon == "part") return daylight ? "part" : "npart";
  if (icon == "cloud") return "cloud";
  if (icon == "rain") return "rain";
  if (icon == "snow") return "snow";
  if (icon == "fog") return "fog";
  return nullptr;
}

}  // namespace

void drawXmasScreen(Canvas& frame, int64_t nowMs, const BoardData& data) {
  const LocalTime now = toWarsaw(nowMs);
  const char* const weekdays[7] = {"PN", "WT", "SR", "CZ", "PT", "SB", "ND"};
  const std::string date = std::string(weekdays[now.weekday]) + " " + twoDigits(now.day) + "." + twoDigits(now.month);
  const Caption caption = captionFor(now, date);
  const double t = static_cast<double>(nowMs);

  drawSky(frame);
  drawStarsAndMoon(frame, t);
  if ((now.month == 12 && now.day == 31) || (now.month == 1 && now.day == 1)) drawFireworks(frame, t);
  drawShootingStar(frame, t);
  drawHills(frame);
  drawHouse(frame, t);
  drawGround(frame);
  drawTree(frame, nowMs, caption.event);
  drawSleigh(frame, nowMs, caption.event);
  drawSnowfall(frame, t, data.weather.icon == "snow" ? 62 : 30);

  // ---------- góra: zegar, data, pogoda ----------
  const std::string clock = twoDigits(now.hour) + ":" + twoDigits(now.minute);
  drawText(frame, 2, 1, clock, kF5, rgb(0xffffff));
  drawText(frame, 2 + textWidth(clock, kF5) + 2, 3, ":" + twoDigits(now.second), kF3, rgb(0x8fc2ff));
  if (!caption.dateOnly) drawText(frame, 2, 10, date, kF3, rgb(0xbcd8ff));
  if (!std::isnan(data.weather.temp)) {
    const std::string temp = toFixed(roundHalfUp(data.weather.temp), 0) + "°";
    // Bez dostępu do nowych danych temperatura jest żółta, jak na ekranie dziennym.
    drawTextRight(frame, 127, 0, temp, kF5, data.accessDenied ? color::kYellow : rgb(0xffffff));
    const int thermometerX = 127 - textWidth(temp, kF5) - 8;
    drawIcon(frame, thermometerX, 0, roundHalfUp(data.weather.temp) < 0 ? "thermc" : "therm");
    const char* icon = iconFor(data.weather.icon, now.hour);
    if (icon != nullptr) drawIcon(frame, thermometerX - 9, 0, icon);
  }

  // ---------- dół: odliczanie albo święto ----------
  const int width = textWidth(caption.text, kF3);
  const int x = jsRound(64 - width / 2.0) + 1;
  if (caption.event) {
    const int banner = width + 8 < 72 ? width + 8 : 72;
    const int left = jsRound(64 - banner / 2.0) + 1;
    frame.rect(left, 55, banner, 9, rgb(0xc4121c));
    const int64_t shift = nowMs / 150;
    for (int i = left; i < left + banner; ++i) {
      frame.set(i, 55, (i + shift) % 4 == 0 ? rgb(0xffd23f) : rgb(0x7a0a12));
    }
    drawText(frame, x, 58, caption.text, kF3, rgb(0xffffff));
  } else {
    drawText(frame, x, 57, caption.text, kF3, rgb(0xd4141f));
  }
}

}  // namespace tablica
