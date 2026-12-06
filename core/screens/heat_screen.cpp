#include "heat_screen.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../text.h"

namespace tablica {

namespace {

struct Anchor {
  double at;  // |zmiana| w procentach
  Rgb color;
};

// Kotwice skali; wartości dobrane do 6 bitów na kanał, żeby poziomy były rozróżnialne na panelu.
constexpr Anchor kUp[] = {{0.0, rgb(0x34465e)}, {0.3, rgb(0x34465e)}, {1.5, rgb(0x5aa0f0)}, {4.0, rgb(0x2060d8)}, {10.0, rgb(0x10287a)}};
constexpr Anchor kDown[] = {{0.0, rgb(0x763e3e)}, {0.3, rgb(0x763e3e)}, {1.5, rgb(0xe07878)}, {4.0, rgb(0xe02020)}, {10.0, rgb(0x6a0c0c)}};
constexpr Rgb kZero = rgb(0x3c3048);
constexpr const char* kDays[] = {"PN", "WT", "SR", "CZ", "PT", "SO", "ND"};

uint8_t mix(uint8_t a, uint8_t b, double t) { return static_cast<uint8_t>(roundHalfUp(a + (b - a) * t)); }

// Napis w jednym wierszu przycięty do znaków czcionki: małe litery rysują się jako spacje, więc zmieniamy je na duże.
std::string upper(const char* s) {
  std::string out;
  for (; *s != 0; ++s) out += (*s >= 'a' && *s <= 'z') ? static_cast<char>(*s - 32) : *s;
  return out;
}

// Zmiana ze znakiem: +1.2, -0.3, od 100 bez miejsc po przecinku.
std::string changeText(int change10) {
  const double a = std::fabs(change10 / 10.0);
  return std::string(change10 < 0 ? "-" : "+") + toFixed(a, a >= 100 ? 0 : 1);
}

// Etykieta kafelka. Dwie linie (nazwa F5 i zmiana F3), gdy mieści się z 1 diodą marginesu i kafelek ma >= 13 wierszy;
// jedna linia (F5) od 7 wierszy; potem krótszy skrót; potem nazwa małą czcionką F3; mniejsze bez napisu.
// Zwraca 0 bez napisu, 1 jedna linia, 2 dwie linie, 3 mała czcionka.
int drawLabel(Canvas& f, const HeatTile& t, Rgb ink) {
  const int vw = t.w - 1, vh = t.h - 1;  // widoczny obszar: bez czarnej linii po prawej i na dole
  const std::string change = changeText(t.change10);
  const std::string full = upper(t.alias);
  const std::string aliases[2] = {full, full.size() > 3 ? full.substr(0, 3) : std::string()};
  for (const std::string& name : aliases) {
    if (name.empty()) continue;
    const int wn = textWidth(name, kF5), wc = textWidth(change, kF3);
    if (vh >= 13 && vw >= (wn > wc ? wn : wc) + 2) {
      const int y0 = t.y + (vh - 13) / 2;
      drawTextCentered(f, t.x + vw / 2.0, y0, name, kF5, ink);
      drawTextCentered(f, t.x + vw / 2.0, y0 + 8, change, kF3, ink);
      return 2;
    }
    if (vh >= 7 && vw >= wn + 2) {
      drawTextCentered(f, t.x + vw / 2.0, t.y + (vh - 7) / 2, name, kF5, ink);
      return 1;
    }
  }
  for (const std::string& name : aliases) {
    if (name.empty()) continue;
    if (vh >= 7 && vw >= textWidth(name, kF3) + 2) {
      drawTextCentered(f, t.x + vw / 2.0, t.y + (vh - 5) / 2, name, kF3, ink);
      return 3;
    }
  }
  return 0;
}

}  // namespace

Rgb heatColor(double change) {
  if (change == 0) return kZero;
  const Anchor* a = change > 0 ? kUp : kDown;
  const double v = std::fabs(change) > 10.0 ? 10.0 : std::fabs(change);
  for (int i = 0; i < 4; ++i) {
    if (v <= a[i + 1].at) {
      const double span = a[i + 1].at - a[i].at;
      const double t = span == 0 ? 0 : (v - a[i].at) / span;
      return Rgb{mix(a[i].color.r, a[i + 1].color.r, t), mix(a[i].color.g, a[i + 1].color.g, t),
                 mix(a[i].color.b, a[i + 1].color.b, t)};
    }
  }
  return a[4].color;
}

bool heatDarkText(Rgb c) {
  return (0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b) / 255 > 0.45;
}

int heatBoardIndex(const HeatBoards* heat, const Settings& settings, int64_t screenMs) {
  if (heat == nullptr || heat->boards.empty()) return -1;
  const int count = static_cast<int>(heat->boards.size());
  if (settings.heatBoard >= 0) return settings.heatBoard < count ? settings.heatBoard : count - 1;
  return static_cast<int>((screenMs < 0 ? 0 : screenMs) / kHeatBoardMs % count);
}

void drawHeatScreen(Canvas& f, int64_t nowMs, int64_t screenMs, const BoardData& data, const Settings& settings) {
  const int index = heatBoardIndex(data.heat, settings, screenMs);
  const LocalTime now = toWarsaw(nowMs);
  char buffer[24];
  std::snprintf(buffer, sizeof buffer, "%02d:%02d", now.hour, now.minute);
  const std::string clock = buffer;
  const std::string seconds = fmtSeconds(now.second);
  const int clockX = 127 - textWidth(clock, kF5) - textWidth(seconds, kF3) - 2;
  drawText(f, clockX, 0, clock, kF5, color::kBlue);
  drawText(f, clockX + textWidth(clock, kF5) + 2, 2, seconds, kF3, color::kSeconds);
  std::snprintf(buffer, sizeof buffer, "%s %02d.%02d", kDays[now.weekday], now.day, now.month);
  drawTextRight(f, 127, 8, buffer, kF3, color::kBeige);
  if (index < 0) {
    drawText(f, 0, 0, "HEAT", kF5, color::kBlue);
    drawText(f, 0, 8, "BRAK DANYCH", kF3, color::kBeige);
    return;
  }
  const HeatBoard& board = data.heat->boards[static_cast<std::size_t>(index)];
  const std::string name = upper(board.name.c_str());
  const int nameW = drawText(f, 0, 0, name, kF5, color::kBlue);
  if (!board.dominance.empty()) drawText(f, nameW + 4, 2, upper(board.dominance.c_str()), kF3, color::kAmber);
  if (board.quotesMs != kNoTime) {
    const LocalTime q = toWarsaw(board.quotesMs);
    std::snprintf(buffer, sizeof buffer, "KURSY Z %s %02d.%02d %02d:%02d", kDays[q.weekday], q.day, q.month, q.hour, q.minute);
    const bool grey = board.greyFromMs != kNoTime && nowMs >= board.greyFromMs;
    const bool yellow = board.yellowFromMs != kNoTime && nowMs >= board.yellowFromMs;  // dwie sesje i więcej (krypto: doba)
    drawText(f, 0, 8, buffer, kF3, yellow ? color::kYellow : grey ? color::kWarmGray : color::kWhite);
  }
  for (const HeatTile& t : board.tiles) f.rect(t.x, t.y, t.w - 1, t.h - 1, heatColor(t.change10 / 10.0));
  for (const HeatTile& t : board.tiles) {
    drawLabel(f, t, heatDarkText(heatColor(t.change10 / 10.0)) ? rgb(0x000000) : rgb(0xffffff));
  }
  // Skala: 50 wierszy od +10 (góra) do -10 (dół), opisy +10, 0, -10.
  for (int i = 0; i < kHeatMapH; ++i) f.rect(124, kHeatMapY + i, 4, 1, heatColor(10.0 - 20.0 * i / 49.0));
  drawTextRight(f, 122, 14, "+10", kF3, color::kBeige);
  drawTextRight(f, 122, 36, "0", kF3, color::kBeige);
  drawTextRight(f, 122, 58, "-10", kF3, color::kBeige);
}

}  // namespace tablica
