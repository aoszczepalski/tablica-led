#include "alarm_banner.h"

#include <cstdio>
#include <string>

#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../text.h"

namespace tablica {
namespace {

// Trójkąt 7x4: w górę dla progu górnego, w dół dla dolnego.
void drawMark(Canvas& frame, int x, int y, bool up, Rgb c) {
  for (int row = 0; row < 4; ++row) {
    const int width = up ? 1 + 2 * row : 7 - 2 * row;
    frame.rect(x + (7 - width) / 2, y + row, width, 1, c);
  }
}

}  // namespace

void drawAlarmBanner(Canvas& frame, int64_t screenMs, const AlarmBanners& banners) {
  if (banners.count <= 0) return;
  const int count = banners.count > kAlarmItems * 2 ? kAlarmItems * 2 : banners.count;
  const int index = static_cast<int>((screenMs > 0 ? screenMs / kAlarmRotateMs : 0) % count);
  const AlarmBanner& a = banners.item[index];
  frame.rect(0, 53, 128, 11, rgb(0x241800));
  const Rgb mark = a.upper ? color::kYellow : color::kOrange;
  drawMark(frame, 2, 56, a.upper, mark);
  int x = 12;
  x += drawText(frame, x, 55, kAlarmNames[a.id < kAlarmItems ? a.id : 0], kF5, color::kBlue) + 4;
  x += drawText(frame, x, 55, toFixed(a.value, a.decimals), kF5, a.stale ? color::kYellow : color::kWhite) + 3;

  // Licznik z prawej; to, co obok ceny, musi skończyć się przed nim.
  int right = 128;
  if (count > 1) {
    char counter[24] = {};
    std::snprintf(counter, sizeof counter, "%d/%d", index + 1, count);
    right = 126 - drawTextRight(frame, 126, 57, counter, kF3, color::kBeige) - 2;
  }
  if (a.stale) {
    if (a.month > 0) {
      char date[12] = {};
      std::snprintf(date, sizeof date, "Z %02u.%02u", static_cast<unsigned>(a.day) % 100u,
                    static_cast<unsigned>(a.month) % 100u);
      if (x + textWidth(date, kF3) <= right) drawText(frame, x, 57, date, kF3, color::kYellow);
    }
    return;
  }
  const std::string threshold = toFixed(static_cast<double>(a.threshold), a.decimals);
  if (count == 1) {
    char labelled[40] = {};
    std::snprintf(labelled, sizeof labelled, "PROG %s", threshold.c_str());
    if (x + textWidth(labelled, kF3) <= right) {
      drawText(frame, x, 57, labelled, kF3, mark);
      return;
    }
  }
  if (x + textWidth(threshold, kF3) <= right) drawText(frame, x, 57, threshold, kF3, mark);
}

}  // namespace tablica
