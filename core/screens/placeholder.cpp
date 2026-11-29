#include "placeholder.h"

#include <string>

#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../text.h"

namespace tablica {
namespace {

std::string twoDigits(int v) {
  return {static_cast<char>('0' + v / 10 % 10), static_cast<char>('0' + v % 10)};
}

struct Title {
  const char* text;
  Rgb color;
};

Title titleOf(Screen screen) {
  switch (screen) {
    case Screen::kMap: return {"MAPA SWIATA", color::kGreen};
    case Screen::kSky: return {"KSIEZYC I NIEBO", rgb(0xd8cf9a)};
    case Screen::kSolar: return {"UKLAD SLONECZNY", color::kGold};
    default: return {"EKRAN DZIENNY", color::kAmber};
  }
}

}  // namespace

void drawPlaceholder(Canvas& frame, Screen screen, int64_t nowMs, int64_t screenMs, const Schedule& schedule) {
  const Title title = titleOf(screen);
  const LocalTime t = toWarsaw(nowMs);
  const std::string clock = fmtHm(t.hour * 60 + t.minute) + ":" + twoDigits(t.second);
  const std::string date = twoDigits(t.day) + "." + twoDigits(t.month) + "." + std::to_string(t.year);

  drawTextCentered(frame, 64, 3, title.text, kF5, title.color);
  drawTextCentered(frame, 64, 15, clock, kF5, color::kBlue, 2);
  drawTextCentered(frame, 64, 33, date, kF5, color::kWhite);
  drawTextCentered(frame, 64, 44, "EKRAN POWSTANIE W ETAPIE 3", kF3, color::kGray);

  // Punkt biegnący 20 diod na sekundę: widać, że animacje chodzą.
  const int64_t elapsed = screenMs > 0 ? screenMs : 0;
  frame.rect(static_cast<int>(elapsed / 50 % kWidth), 53, 2, 2, title.color);

  // Postęp odcinka planu, gdy oglądany ekran zgadza się z planem.
  frame.rect(0, 62, kWidth, 1, color::kSep);
  const Segment s = segmentAt(nowMs, schedule);
  if (s.screen == screen && s.endMs > s.startMs) {
    const auto done = static_cast<int>((nowMs - s.startMs) * kWidth / (s.endMs - s.startMs));
    frame.rect(0, 62, done, 1, title.color);
  }
}

}  // namespace tablica
