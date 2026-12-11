#include "spolki_screen.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../spolki_data.h"
#include "../strip_motion.h"
#include "../text.h"

namespace tablica {
namespace {

constexpr Rgb kFaint = rgb(0x3a3a3a);
constexpr Rgb kBarHead = rgb(0x9fdcff);
constexpr int kTickerY = 55;
constexpr const char* kDays[7] = {"PN", "WT", "SR", "CZ", "PT", "SB", "ND"};  // jak w makiecie (sobota to SB)

Rgb dimmed(Rgb c, double k) {
  const auto channel = [k](uint8_t v) { return static_cast<uint8_t>(roundHalfUp(v * k)); };
  return {channel(c.r), channel(c.g), channel(c.b)};
}

// Kolor ceny i kapitalizacji wg świeżości: 0 biały, 1 ciepły szary, 2 żółty. Tylko dane, nie tickery ani etykiety.
Rgb priceColor(int fresh) { return fresh == 0 ? color::kWhite : fresh == 1 ? color::kWarmGray : color::kYellow; }
Rgb timeColor(int fresh) { return fresh == 0 ? color::kBlue : fresh == 1 ? color::kWarmGray : color::kYellow; }

// Zmiana w procentach: od 10% bez części dziesiętnej, ze znakiem; sign -1, 0, 1 (0 także dla "0.0").
struct Percent {
  std::string text;
  int sign;
};

Percent percent(double v, bool withPercent) {
  const double a = std::fabs(v);
  const std::string t = a >= 9.95 ? toFixed(roundHalfUp(a), 0) : toFixed(a, 1);
  const bool zero = t == "0.0";
  const int sign = zero ? 0 : v > 0 ? 1 : -1;
  return {std::string(sign > 0 ? "+" : sign < 0 ? "-" : "") + t + (withPercent ? "%" : ""), sign};
}

Rgb signColor(int sign) { return sign > 0 ? color::kGreen : sign < 0 ? color::kRed : color::kWhite; }

// Strzałka 3x2 (w górę, w dół, płaska 3x1); tylko w trackerze i na pasku.
void arrow(Canvas& f, int x, int y, int sign, Rgb c) {
  if (sign > 0) {
    f.set(x + 1, y + 1, c);
    f.rect(x, y + 2, 3, 1, c);
  } else if (sign < 0) {
    f.rect(x, y + 1, 3, 1, c);
    f.set(x + 1, y + 2, c);
  } else {
    f.rect(x, y + 2, 3, 1, c);
  }
}

std::string priceText(double v) { return std::fabs(v) >= 1000 ? toFixed(v, 0) : toFixed(v, 2); }

std::string shortDate(int64_t ms) {
  const LocalTime t = toWarsaw(ms);
  const char b[6] = {static_cast<char>('0' + t.day / 10), static_cast<char>('0' + t.day % 10), '.',
                     static_cast<char>('0' + t.month / 10), static_cast<char>('0' + t.month % 10), 0};
  return b;
}

std::string hm(const LocalTime& t) { return fmtHm(t.hour * 60 + t.minute); }

const SpolkaPosition* oldestQuote(const SpolkiBoard* board) {
  const SpolkaPosition* oldest = nullptr;
  if (board == nullptr) return nullptr;
  for (const SpolkaPosition& p : board->items) {
    if (p.quoteMs != kNoTime && (oldest == nullptr || p.quoteMs < oldest->quoteMs)) oldest = &p;
  }
  return oldest;
}

// Nagłówek: nazwa, 1M, czas kursów (najstarszy kurs narysowanych pozycji), zegar z sekundami.
void drawHeader(Canvas& f, const char* name, const SpolkiBoard* board, int64_t nowMs) {
  const int w = drawText(f, 0, 0, name, kF5, color::kBlue);
  const int x1 = w + 5;
  const int w2 = drawText(f, x1, 0, "1M", kF5, color::kBeige);
  const SpolkaPosition* oldest = oldestQuote(board);
  if (oldest != nullptr) {
    const int fresh = spolkiFreshness(*oldest, nowMs);
    const LocalTime q = toWarsaw(oldest->quoteMs);
    const std::string text =
        fresh >= 2 ? shortDate(oldest->quoteMs) + " " + hm(q) : std::string(kDays[q.weekday]) + " " + hm(q);
    drawText(f, x1 + w2 + 5, 2, text, kF3, timeColor(fresh));
  }
  const LocalTime now = toWarsaw(nowMs);
  const std::string clock = hm(now), seconds = fmtSeconds(now.second);
  const int xz = 127 - textWidth(clock, kF5) - 1 - textWidth(seconds, kF3);
  drawText(f, xz, 0, clock, kF5, color::kBlue);
  drawText(f, xz + textWidth(clock, kF5) + 1, 2, seconds, kF3, color::kSeconds);
}

// Sekundnik w y=14, jak pasek minuty na Notowaniach: sekundy i milisekundy z jednego zegara.
void drawSecondsBar(Canvas& f, int64_t nowMs) {
  const int64_t inMinute = ((nowMs % kMinuteMs) + kMinuteMs) % kMinuteMs;
  const double position = static_cast<double>(inMinute / 1000) / 60 * kWidth +
                          static_cast<double>(inMinute % 1000) / 1000 / 60 * kWidth;
  const int head = static_cast<int>(std::floor(position));
  const double fraction = position - head;
  for (int x = 0; x < kWidth; ++x) {
    Rgb c = x < head ? dimmed(color::kBlue, 0.28) : color::kSep;
    if (x == head) c = dimmed(kBarHead, 1 - fraction * 0.35);
    else if (x == head + 1) c = dimmed(kBarHead, fraction * 0.65);
    else if (x == head - 1) c = dimmed(kBarHead, 0.45);
    f.set(x, 14, c);
  }
}

// Tracker Y M W D na całą szerokość (cztery komórki po 32 diody).
void drawTracker(Canvas& f, const double (&v)[4]) {
  static const char* const letters[4] = {"Y", "M", "W", "D"};
  for (int i = 0; i < 4; ++i) {
    const int x0 = i * 32;
    const int w = drawText(f, x0 + 1, 8, letters[i], kF3, color::kBeige);
    if (std::isnan(v[i])) {
      drawText(f, x0 + 1 + w + 2, 8, "B/D", kF3, color::kWhite);
      continue;
    }
    const Percent p = percent(v[i], true);
    const Rgb c = signColor(p.sign);
    arrow(f, x0 + 1 + w + 2, 8, p.sign, c);
    drawText(f, x0 + 1 + w + 2 + 3 + 2, 8, p.text, kF3, c);
  }
}

// Pasek przewijany: TICKER kurs Y M W D ATH [DYW] [Z dd.mm]. Rysuje od kolumny `origin`, zwraca długość.
int drawStrip(Canvas& f, int origin, const SpolkiBoard& board, int64_t nowMs) {
  static const char* const letters[4] = {"Y", "M", "W", "D"};
  int x = origin + 2;
  for (const SpolkaPosition& p : board.items) {
    x += drawText(f, x, kTickerY, p.label, kF5, color::kWhite) + 4;
    const int fresh = spolkiFreshness(p, nowMs);
    if (std::isnan(p.price)) x += drawText(f, x, kTickerY, "B/D", kF5, color::kWhite) + 4;
    else x += drawText(f, x, kTickerY, priceText(p.price), kF5, priceColor(fresh)) + 4;  // kurs nominalny
    for (int i = 0; i < 4; ++i) {
      x += drawText(f, x, kTickerY + 2, letters[i], kF3, color::kBeige) + 2;
      if (std::isnan(p.change[i])) {
        x += drawText(f, x, kTickerY + 2, "B/D", kF3, color::kWhite) + 4;
        continue;
      }
      const Percent pc = percent(p.change[i], true);
      const Rgb c = signColor(pc.sign);
      arrow(f, x, kTickerY + 2, pc.sign, c);
      x += 4;
      x += drawText(f, x, kTickerY, pc.text, kF5, c) + 4;
    }
    if (std::isnan(p.fromAth)) x += drawText(f, x, kTickerY + 2, "ATH B/D", kF3, color::kBeige) + 4;
    else if (p.fromAth >= -0.05) x += drawText(f, x, kTickerY + 2, "TERAZ", kF3, color::kAmber) + 4;
    else x += drawText(f, x, kTickerY + 2, "ATH " + percent(p.fromAth, true).text, kF3, color::kBeige) + 4;
    if (p.dividend) x += drawText(f, x, kTickerY + 2, "DYW", kF3, color::kWhite) + 4;
    if (fresh >= 2 && p.quoteMs != kNoTime) {
      x += drawText(f, x, kTickerY + 2, "Z " + shortDate(p.quoteMs), kF3, color::kYellow) + 4;
    }
    f.set(x + 3, kTickerY + 3, kFaint);
    x += 9;
  }
  return x - origin;
}

// Ruch paska: wspólny komponent z ekranem Notowania, po jednym egzemplarzu na ekran (osobna ciągłość położenia).
StripMotion gWigMotion(kSpolkiTickerSpeed);
StripMotion gMagMotion(kSpolkiTickerSpeed);

void drawStripLine(Canvas& f, StripMotion& motion, int64_t screenMs, const SpolkiBoard& board, int64_t nowMs) {
  f.rect(0, 52, 128, 1, color::kSep);
  motion.tick(nowMs, false, 1);
  constexpr int kOffScreen = 100000;
  const int length = drawStrip(f, kOffScreen, board, nowMs);  // próbny przebieg poza ekranem (nic się nie rysuje)
  const int offset = motion.place(screenMs, length);
  if (offset < 0) return;
  for (int origin = -offset; origin < kWidth; origin += length) drawStrip(f, origin, board, nowMs);
}
void drawNoData(Canvas& f, const char* name, int64_t nowMs) {
  drawHeader(f, name, nullptr, nowMs);
  drawText(f, 0, 20, "BRAK DANYCH", kF5, color::kBeige);
}

}  // namespace

const StripMotion& spolkiStrip(bool mag7) { return mag7 ? gMagMotion : gWigMotion; }

void drawWig20Screen(Canvas& f, int64_t nowMs, int64_t screenMs, const BoardData& data) {
  if (data.spolki == nullptr || data.spolki->wig20.items.empty()) return drawNoData(f, "WIG20", nowMs);
  const SpolkiBoard& board = data.spolki->wig20;
  drawHeader(f, "WIG20", &board, nowMs);
  drawSecondsBar(f, nowMs);
  drawTracker(f, board.tracker);
  // Siatka 4 x 5: wiersze co 7 diod, ticker po lewej, zmiana 1M ze znakiem po prawej (bez strzałek). Słabe linie między kolumnami.
  for (const int x : {31, 63, 95}) f.rect(x, 16, 1, 35, color::kSep);
  for (std::size_t i = 0; i < board.items.size(); ++i) {
    const SpolkaPosition& p = board.items[i];
    const int x0 = static_cast<int>(i % 4) * 32, y = 17 + static_cast<int>(i / 4) * 7;
    drawText(f, x0 + 1, y, p.label, kF3, color::kWhite);
    if (std::isnan(p.change[kChangeM])) {
      drawTextRight(f, x0 + 29, y, "B/D", kF3, color::kWhite);
      continue;
    }
    const Percent pc = percent(p.change[kChangeM], false);
    drawTextRight(f, x0 + 29, y, pc.text, kF3, signColor(pc.sign));
  }
  drawStripLine(f, gWigMotion, screenMs, board, nowMs);
}

void drawMag7Screen(Canvas& f, int64_t nowMs, int64_t screenMs, const BoardData& data) {
  if (data.spolki == nullptr || data.spolki->mag7.items.empty()) return drawNoData(f, "MAG7", nowMs);
  const SpolkiBoard& board = data.spolki->mag7;
  drawHeader(f, "MAG7", &board, nowMs);
  drawSecondsBar(f, nowMs);
  drawTracker(f, board.tracker);
  f.rect(63, 16, 1, 34, color::kSep);
  for (std::size_t i = 0; i < board.items.size(); ++i) {
    const SpolkaPosition& p = board.items[i];
    const int column = i < 4 ? 0 : 1, row = static_cast<int>(i < 4 ? i : i - 4);
    const int x0 = column * 65, y = 16 + row * 9;
    drawText(f, x0, y, p.label, kF5, color::kWhite);
    const double v = p.change[kChangeM];
    if (std::isnan(v)) {  // poza makietą: brak zmiany to B/D bez paska
      drawTextRight(f, x0 + 61, y + 1, "B/D", kF3, color::kWhite);
      continue;
    }
    const int cx = x0 + 38, half = 12;
    const bool outside = std::fabs(v) > 15;
    const int len = outside ? half : std::max(1, static_cast<int>(roundHalfUp(std::fabs(v) / 15 * half)));
    const Rgb c = v > 0 ? color::kGreen : v < 0 ? color::kRed : color::kWhite;
    f.rect(cx, y, 1, 7, kFaint);  // oś zera
    f.rect(v >= 0 ? cx + 1 : cx - len, y + 1, len, 5, c);
    if (outside) f.rect(v > 0 ? cx + len : cx - len, y, 1, 7, color::kWhite);  // koniec paska poza skalą: biała kreska
    const Percent pc = percent(v, false);
    drawTextRight(f, x0 + 61, y + 1, pc.text, kF3, signColor(pc.sign));  // prawa kolumna kończy się na x126
  }
  // Wolne miejsce prawej kolumny: kapitalizacja koszyka, wyśrodkowana, kolor wg świeżości najstarszego kursu.
  if (!std::isnan(board.capBln)) {
    const SpolkaPosition* oldest = oldestQuote(&board);
    const std::string cap = "M7 " + toFixed(board.capBln, 1) + " BLN $";
    const int w = textWidth(cap, kF3);
    drawText(f, 65 + (62 - w) / 2, 16 + 3 * 9 + 1, cap, kF3,
             priceColor(oldest != nullptr ? spolkiFreshness(*oldest, nowMs) : 0));
  }
  drawStripLine(f, gMagMotion, screenMs, board, nowMs);
}

}  // namespace tablica
