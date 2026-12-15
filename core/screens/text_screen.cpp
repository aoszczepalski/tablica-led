#include "text_screen.h"

#include <cstdio>

#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../strip_motion.h"
#include "../text.h"

namespace tablica {
namespace {

constexpr int kTextWidthMax = 126;

// Zawijanie po słowach do maxLines wierszy; za długie słowo łamane tylko przy allowBreak. false: nie mieści się.
bool wrap(std::string_view text, int scale, int maxLines, bool allowBreak, TextLayout& out) {
  out.scale = scale;
  out.lines = 0;
  int lineStart = 0, lineLength = 0;  // bieżący wiersz jako fragment napisu (słowa po jednej spacji)
  const int n = static_cast<int>(text.size());
  const auto width = [&text, scale](int start, int length) {
    return textWidth(text.substr(static_cast<size_t>(start), static_cast<size_t>(length)), kF5, scale);
  };
  const auto push = [&out, maxLines](int start, int length) {
    if (out.lines >= maxLines) return false;
    out.start[out.lines] = start;
    out.length[out.lines] = length;
    ++out.lines;
    return true;
  };
  int i = 0;
  while (i < n) {
    if (text[static_cast<size_t>(i)] == ' ') {
      ++i;
      continue;
    }
    int end = i;
    while (end < n && text[static_cast<size_t>(end)] != ' ') ++end;
    int start = i, length = end - i;
    i = end;
    while (width(start, length) > kTextWidthMax) {
      if (!allowBreak) return false;
      int part = length;
      while (part > 1 && width(start, part) > kTextWidthMax) --part;
      if (lineLength > 0) {
        if (!push(lineStart, lineLength)) return false;
        lineLength = 0;
      }
      if (!push(start, part)) return false;
      start += part;
      length -= part;
    }
    if (lineLength == 0) {
      lineStart = start;
      lineLength = length;
    } else if (width(lineStart, start + length - lineStart) <= kTextWidthMax) {
      lineLength = start + length - lineStart;
    } else {
      if (!push(lineStart, lineLength)) return false;
      lineStart = start;
      lineLength = length;
    }
  }
  return lineLength == 0 || push(lineStart, lineLength);
}

void drawClock(Canvas& frame, int64_t nowMs) {
  const LocalTime t = toWarsaw(nowMs);
  char hm[8] = {};
  std::snprintf(hm, sizeof hm, "%02u:%02u", static_cast<unsigned>(t.hour) % 100u, static_cast<unsigned>(t.minute) % 100u);
  drawText(frame, 0, 0, hm, kF5, color::kBlue);
}

void drawTextPage(Canvas& frame, const CustomText& text) {
  const std::string_view view(text.text);
  const TextLayout layout = layoutText(view);
  const int lineHeight = 7 * layout.scale, gap = 3;
  const int total = layout.lines * lineHeight + (layout.lines - 1) * gap;
  int y = 12 + (52 - total) / 2;
  const Rgb c = customColor(text.color);
  for (int i = 0; i < layout.lines; ++i) {
    drawTextCentered(frame, 64, y, view.substr(static_cast<size_t>(layout.start[i]), static_cast<size_t>(layout.length[i])),
                     kF5, c, layout.scale);
    y += lineHeight + gap;
  }
}

void drawCountdownPage(Canvas& frame, const Countdown& countdown, int days) {
  const Rgb c = customColor(countdown.color);
  drawTextCentered(frame, 64, 13, countdown.name, kF5, c, 1);
  if (days == 0) {
    drawTextCentered(frame, 64, 27, "DZIS", kF5, color::kWhite, 4);
  } else {
    char number[16] = {};
    std::snprintf(number, sizeof number, "%d", days);
    const char* unit = days == 1 ? "DZIEN" : "DNI";
    const int scale = days < 1000 ? 3 : 2;
    const int numberWidth = textWidth(number, kF5, scale), unitWidth = textWidth(unit, kF5, 2), gap = 6;
    const int x0 = (128 - (numberWidth + gap + unitWidth)) / 2;
    drawText(frame, x0, 26, number, kF5, color::kWhite, scale);
    drawText(frame, x0 + numberWidth + gap, 26 + 7 * scale - 14, unit, kF5, c, 2);
  }
  const int64_t ymd = ymdFromDay(countdown.day);
  char date[24] = {};
  std::snprintf(date, sizeof date, "DO %02u.%02u.%04u", static_cast<unsigned>(ymd % 100),
                static_cast<unsigned>(ymd / 100 % 100), static_cast<unsigned>(ymd / 10000) % 10000u);
  drawTextCentered(frame, 64, 54, date, kF3, color::kBeige, 1);
}

}  // namespace

TextLayout layoutText(std::string_view text) {
  TextLayout layout;
  if (wrap(text, 2, 3, false, layout)) return layout;
  wrap(text, 1, 5, true, layout);  // 40 znaków zawsze się mieści w pięciu wierszach
  return layout;
}

void drawTextScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const CustomContent& content, int64_t returnMs) {
  drawClock(frame, nowMs);
  if (returnMs > nowMs) {
    const int64_t minutes = (returnMs - nowMs + kMinuteMs - 1) / kMinuteMs;
    char text[32] = {};
    std::snprintf(text, sizeof text, "WRACA ZA %u MIN", static_cast<unsigned>(minutes > 99999 ? 99999 : minutes));
    drawTextRight(frame, 127, 2, text, kF3, color::kBeige);
  }
  const bool hasText = content.text.text[0] != '\0';
  int slots[kCountdownSlots] = {};
  const int countdowns = activeCountdowns(content, nowMs, slots);
  const int pages = (hasText ? 1 : 0) + countdowns;
  if (pages == 0) {
    drawTextCentered(frame, 64, 30, "BRAK NAPISU", kF5, color::kBeige, 1);
    return;
  }
  int page = static_cast<int>((screenMs > 0 ? screenMs / kTextPageMs : 0) % pages);
  if (hasText) {
    if (page == 0) {
      drawTextPage(frame, content.text);
      return;
    }
    --page;
  }
  const Countdown& countdown = content.countdowns[slots[page]];
  int days = 0;
  if (countdownActive(countdown, nowMs, days)) drawCountdownPage(frame, countdown, days);
}

void drawStripText(Canvas& frame, int64_t screenMs, const CustomText& text, int pixelsPerSecond) {
  const int width = textWidth(text.text, kF5, 1);
  const Rgb c = customColor(text.color);
  if (width <= kTextWidthMax) {
    drawTextCentered(frame, 64, 55, text.text, kF5, c, 1);
    return;
  }
  // Wspólny ruch paska. Świeży obiekt w każdej klatce: położenie wprost ze wzoru, bez stanu (napis nie staje na pauzie
  // Notowań i po zmianie treści liczy się od nowa z czasu ekranu, jak dotąd).
  StripMotion motion(pixelsPerSecond);
  const int offset = motion.place(screenMs, width + 128);
  drawText(frame, 128 - offset, 55, text.text, kF5, c, 1);
}

int drawStripCountdowns(Canvas& frame, int x, int y, int64_t nowMs, const CustomContent& content) {
  for (const Countdown& countdown : content.countdowns) {
    int days = 0;
    if (!countdown.strip || !countdownActive(countdown, nowMs, days)) continue;
    x += drawText(frame, x, y, countdown.name, kF5, customColor(countdown.color)) + 4;
    if (days == 0) {
      x += drawText(frame, x, y, "DZIS", kF5, color::kWhite) + 4;
    } else {
      char number[16] = {};
      std::snprintf(number, sizeof number, "%d", days);
      x += drawText(frame, x, y, number, kF5, color::kWhite) + 3;
      x += drawText(frame, x, y + 2, days == 1 ? "DZIEN" : "DNI", kF3, color::kBeige) + 4;
    }
    frame.set(x + 3, y + 3, rgb(0x3a3a3a));  // kropka między pozycjami jak w pasku notowań
    x += 9;
  }
  return x;
}

}  // namespace tablica
