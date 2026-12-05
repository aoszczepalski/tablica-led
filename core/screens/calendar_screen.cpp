#include "calendar_screen.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../symbols.h"
#include "../text.h"

namespace tablica {

namespace {

constexpr Rgb kDim = rgb(0x6e6250);  // przeszłość i puste miejsca (ciemny beż)
constexpr Rgb kSepLine = rgb(0x2a241a);
constexpr Rgb kBlink = rgb(0x12324f);
constexpr const char* kDays[] = {"PN", "WT", "SR", "CZ", "PT", "SO", "ND"};
constexpr int kCols[] = {0, 26, 52, 77, 103, 128};  // kolumny dni roboczych w tygodniu i miesiącu

int weekdayOf(int64_t day) { return static_cast<int>(((day % 7) + 7 + 3) % 7); }  // 0 = poniedziałek (1.01.1970 to czwartek)

std::string fmt(const char* format, int a = 0, int b = 0) {
  char buffer[32];
  std::snprintf(buffer, sizeof buffer, format, a, b);
  return buffer;
}

// Pierwsza liczba w tekście jak /-?\d+(\.\d+)?/ w makiecie ("+60K" daje 60, "-0.3%" daje -0.3); false, gdy nie ma cyfry.
bool numberIn(const char* text, double& out) {
  const char* s = text;
  while (*s != '\0' && !(*s >= '0' && *s <= '9')) ++s;
  if (*s == '\0') return false;
  const bool negative = s > text && s[-1] == '-';
  char buffer[16];
  std::size_t n = 0;
  bool dot = false;
  while (*s != '\0' && n < sizeof buffer - 1) {
    if (*s >= '0' && *s <= '9') {
      buffer[n++] = *s;
    } else if (*s == '.' && !dot && s[1] >= '0' && s[1] <= '9') {
      dot = true;
      buffer[n++] = *s;
    } else {
      break;
    }
    ++s;
  }
  buffer[n] = '\0';
  out = std::atof(buffer);
  if (negative) out = -out;
  return true;
}

// WYN - POP do koloru i strzałki; 0, gdy któraś wartość nie jest liczbą (biało i kreska).
double surprise(const CalEvent& e) {
  double pop = 0, actual = 0;
  if (!numberIn(e.pop, pop) || !numberIn(e.actual, actual)) return 0;
  return actual - pop;
}

void bars(Canvas& f, int x, int y, int n, Rgb lit) {
  const int heights[3] = {2, 3, 5};
  for (int i = 0; i < 3; ++i) f.rect(x + 2 * i, y + 5 - heights[i], 1, heights[i], i < n ? lit : kDim);
}

std::string countdownLong(int64_t min) {
  if (min >= 1440) return fmt("%dD %dH", static_cast<int>(min / 1440), static_cast<int>(min % 1440 / 60));
  if (min >= 60) return fmt("%dH %dM", static_cast<int>(min / 60), static_cast<int>(min % 60));
  return fmt("%dM", static_cast<int>(min));
}

// Krótka forma do kolumny WYN (do 6 znaków): "ZA 19M", "2H15M", "1D3H".
std::string countdownShort(int64_t min) {
  if (min >= 1440) return fmt("%dD%dH", static_cast<int>(min / 1440), static_cast<int>(min % 1440 / 60));
  if (min >= 60) return fmt("%dH%02dM", static_cast<int>(min / 60), static_cast<int>(min % 60));
  return fmt("ZA %dM", static_cast<int>(min));
}

struct Now {
  LocalTime t;
  int64_t day;     // dni od 1.01.1970 (Warszawa)
  int minuteOfDay;
};

const char* viewName(CalendarView v) { return v == CalendarView::kDay ? "DZIEN" : v == CalendarView::kWeek ? "TYDZIEN" : "MIESIAC"; }

// Nagłówek jak na innych ekranach: nazwa F5 i widok F3 z lewej, zegar z sekundami z prawej; druga linia: data, licznik
// stron i odliczenie do najbliższego zdarzenia ważności 3 (gdy nie stoi w kolumnie WYN).
void drawHeader(Canvas& f, int64_t nowMs, const Now& now, CalendarView view, int page, int pages, const CalendarData& cal,
                bool noCountdown) {
  const int nameW = drawText(f, 0, 0, "KALENDARZ", kF5, color::kBlue);
  drawText(f, nameW + 4, 2, viewName(view), kF3, color::kBeige);
  const std::string clock = fmt("%02d:%02d", now.t.hour, now.t.minute);
  const std::string seconds = fmt(":%02d", now.t.second);
  const int clockX = 127 - textWidth(clock, kF5) - 2 - textWidth(seconds, kF3);
  drawText(f, clockX, 0, clock, kF5, color::kBlue);
  drawText(f, clockX + textWidth(clock, kF5) + 2, 2, seconds, kF3, color::kSeconds);
  const std::string date = fmt("%02d.%02d", now.t.day, now.t.month);
  const int dateW = drawText(f, 0, 8, std::string(kDays[now.t.weekday]) + " " + date, kF3, color::kBeige);
  if (pages > 1) drawText(f, dateW + 5, 8, fmt("%d/", page + 1) + fmt("%d", pages), kF3, color::kBeige);
  int64_t left = 0;
  const CalEvent* next = calendarNextImportant(cal, nowMs, &left);
  if (next != nullptr && !noCountdown) {
    drawTextRight(f, 127, 8, std::string(next->label) + " ZA " + countdownLong(left), kF3, color::kYellow);
  }
}

// Kolumna godziny: GG:MM niebieska, CALY bursztynowe, tekst z pliku (np. DZIEN) niebieski, brak godziny to kreska.
void drawTimeCell(Canvas& f, const CalEvent& e, int x, int y, bool past) {
  if (e.minute >= 0) {
    drawText(f, x, y, fmt("%02d:%02d", e.minute / 60, e.minute % 60), kF3, past ? kDim : color::kBlue);
  } else if (e.session && e.closed) {
    drawText(f, x, y, "CALY", kF3, past ? kDim : color::kAmber);
  } else if (e.timeText[0] != '\0') {
    drawText(f, x, y, e.timeText, kF3, past ? kDim : color::kBlue);
  } else {
    drawText(f, x, y, "-", kF3, kDim);
  }
}

struct DayRow {
  const CalEvent* e;
  bool tomorrow;
};

void drawDay(Canvas& f, int64_t nowMs, int64_t screenMs, const Now& now, const CalendarData& cal) {
  std::vector<DayRow> all;
  for (const CalEvent* e : calendarDay(cal, static_cast<int32_t>(now.day))) all.push_back({e, false});
  for (const CalEvent* e : calendarDay(cal, static_cast<int32_t>(now.day + 1))) all.push_back({e, true});
  const int pages = all.empty() ? 1 : (static_cast<int>(all.size()) + kCalendarPerPage - 1) / kCalendarPerPage;
  const int page = static_cast<int>((screenMs < 0 ? 0 : screenMs) / kCalendarPageMs % pages);
  const std::size_t first = static_cast<std::size_t>(page * kCalendarPerPage);
  std::vector<DayRow> shown;
  for (std::size_t i = first; i < all.size() && i < first + static_cast<std::size_t>(kCalendarPerPage); ++i) shown.push_back(all[i]);
  int64_t left = 0;
  const CalEvent* next = calendarNextImportant(cal, nowMs, &left);
  bool nextShown = false;
  for (const DayRow& r : shown) nextShown = nextShown || r.e == next;
  drawHeader(f, nowMs, now, CalendarView::kDay, page, pages, cal, nextShown);
  if (nextShown || next == nullptr) {  // gdy odliczenie wraca do drugiej linii, nagłówki kolumn ustępują mu miejsca
    drawTextRight(f, 94, 8, "POP", kF3, color::kBeige);
    drawTextRight(f, 119, 8, "WYN", kF3, color::kBeige);
  }
  f.rect(0, 14, 128, 1, kSepLine);
  if (all.empty()) drawTextCentered(f, 64, 34, "BRAK ZDARZEN", kF3, kDim);
  const int64_t nowMin = nowMs / kMinuteMs;
  int row = 0;
  bool tomorrowDrawn = false;
  for (const DayRow& r : shown) {
    const CalEvent& e = *r.e;
    if (r.tomorrow && !tomorrowDrawn) {
      const int yj = 16 + 9 * row++;
      int y = 0, m = 0, d = 0;
      civilFromDays(now.day + 1, y, m, d);
      const std::string text = std::string("JUTRO ") + kDays[weekdayOf(now.day + 1)] + " " + fmt("%02d.%02d", d, m);
      const int w = drawText(f, 2, yj + 1, text, kF3, color::kAmber);
      f.rect(w + 6, yj + 3, 128 - w - 6, 1, color::kAmber);
      tomorrowDrawn = true;
    }
    const int y = 16 + 9 * row++;
    if (!r.tomorrow && e.minute >= 0 && e.minute == now.minuteOfDay && now.t.second % 2 == 0) f.rect(0, y - 1, 128, 8, kBlink);
    drawTimeCell(f, e, 2, y + 1, false);
    drawFlag(f, 21, y + 1, e.country);
    if (e.importance > 0) bars(f, 30, y + 1, e.importance, color::kWhite);
    drawText(f, e.importance > 0 ? 37 : 30, y + 1, std::string(e.label) + (e.star ? "*" : ""), kF3,
             e.session ? color::kAmber : color::kWhite);
    if (e.note[0] != '\0') {
      drawTextRight(f, 119, y + 1, e.note, kF3, color::kBeige);
      continue;
    }
    if (e.session) continue;
    const bool published = e.actual[0] != '\0' && e.minute >= 0 && calendarEventMinute(e) <= nowMin;
    const bool countdownHere = nextShown && r.e == next;
    if (e.bank) {
      const std::string a = e.pop[0] != '\0' ? e.pop : "--";
      const std::string b = published ? e.actual : countdownHere ? countdownShort(left) : "--:--";
      const int x0 = 119 - textWidth(a + ">" + b, kF3) + 1;
      drawText(f, x0, y + 1, a, kF3, color::kBeige);
      drawText(f, x0 + textWidth(a, kF3) + 1, y + 1, ">", kF3, color::kBeige);
      drawText(f, x0 + textWidth(a + ">", kF3) + 2, y + 1, b, kF3, published ? color::kWhite : countdownHere ? color::kYellow : kDim);
      continue;
    }
    const bool hasPop = e.pop[0] != '\0';
    drawTextRight(f, 94, y + 1, hasPop ? e.pop : "B/D", kF3, hasPop && !(e.pop[0] == 'B' && e.pop[1] == '/') ? color::kBeige : kDim);
    if (published) {
      const double d = surprise(e);
      drawTextRight(f, 119, y + 1, e.actual, kF3, d > 0 ? color::kGreen : d < 0 ? color::kRed : color::kWhite);
      drawArrow(f, 122, y + 2, d, color::kGreen, color::kRed, kDim);
    } else if (countdownHere) {
      drawTextRight(f, 119, y + 1, countdownShort(left), kF3, color::kYellow);
    } else {
      drawTextRight(f, 119, y + 1, "--:--", kF3, kDim);
    }
  }
}

void drawWeek(Canvas& f, int64_t nowMs, int64_t screenMs, const Now& now, const CalendarData& cal) {
  drawHeader(f, nowMs, now, CalendarView::kWeek, 0, 1, cal, false);
  const int phase = static_cast<int>((screenMs < 0 ? 0 : screenMs) / kCalendarPageMs);
  // Sobota i niedziela pokazują nadchodzący tydzień.
  const int64_t monday = now.day - now.t.weekday + (now.t.weekday >= 5 ? 7 : 0);
  for (int i = 0; i < 5; ++i) {
    const int64_t day = monday + i;
    const int x = kCols[i], width = kCols[i + 1] - kCols[i];
    const bool today = day == now.day, past = day < now.day;
    int y0 = 0, m0 = 0, d0 = 0;
    civilFromDays(day, y0, m0, d0);
    if (i > 0) f.rect(x, 14, 1, 50, kSepLine);
    drawText(f, x + 2, 14, std::string(kDays[i]) + " " + fmt("%02d", d0), kF3, past ? kDim : color::kBeige);
    if (today) f.rect(x + 1, 20, width - 1, 1, color::kBlue);
    const std::vector<const CalEvent*> list = calendarDay(cal, static_cast<int32_t>(day));
    const int pages = (static_cast<int>(list.size()) + 1) / 2;
    const int p = pages > 0 ? phase % pages : 0;
    for (int j = 0; j < 2; ++j) {
      const std::size_t at = static_cast<std::size_t>(p * 2 + j);
      if (at >= list.size()) break;
      const CalEvent& e = *list[at];
      const int y = 22 + 18 * j, xx = x + 2;
      drawFlag(f, xx, y, e.country);
      if (e.importance > 0) bars(f, xx + 9, y, e.importance, past ? kDim : color::kWhite);
      drawText(f, xx, y + 6, std::string(e.week) + (e.star ? "*" : ""), kF3, past ? kDim : e.session ? color::kAmber : color::kWhite);
      drawTimeCell(f, e, xx, y + 12, past);
    }
    if (pages > 1) drawTextRight(f, x + width - 2, 58, fmt("%d/", p + 1) + fmt("%d", pages), kF3, color::kBeige);
  }
}

void drawMonth(Canvas& f, int64_t nowMs, int64_t screenMs, const Now& now, const CalendarData& cal) {
  drawHeader(f, nowMs, now, CalendarView::kMonth, 0, 1, cal, false);
  const int phase = static_cast<int>((screenMs < 0 ? 0 : screenMs) / kCalendarPageMs);
  for (int i = 0; i < 5; ++i) drawTextCentered(f, (kCols[i] + kCols[i + 1]) / 2.0, 14, kDays[i], kF3, color::kBeige);
  f.rect(0, 20, 128, 1, kSepLine);
  const int64_t first = now.day - (now.t.day - 1);
  const int64_t nextMonth = daysFromCivil(now.t.month == 12 ? now.t.year + 1 : now.t.year, now.t.month == 12 ? 1 : now.t.month + 1, 1);
  const int64_t start = first - weekdayOf(first);
  int row = 0;
  for (int64_t monday = start; monday < nextMonth && row < 5; monday += 7) {
    bool any = false;
    for (int i = 0; i < 5; ++i) any = any || (monday + i >= first && monday + i < nextMonth);
    if (!any) continue;
    for (int i = 0; i < 5; ++i) {
      const int64_t day = monday + i;
      if (day < first || day >= nextMonth) continue;
      const int x = kCols[i] + 1, y = 22 + 8 * row;
      const std::vector<const CalEvent*> list = calendarDay(cal, static_cast<int32_t>(day), true);
      // Dzień z sesją giełdy (zamkniętą albo skróconą) ma bursztynową datę, także gdy sesji nie ma na liście miesiąca.
      bool session = false;
      for (const CalEvent* e : calendarDay(cal, static_cast<int32_t>(day))) session = session || e->session;
      const bool past = day < now.day;
      int yy = 0, mm = 0, dd = 0;
      civilFromDays(day, yy, mm, dd);
      drawText(f, x, y + 1, fmt("%02d", dd), kF3, past ? kDim : session ? color::kAmber : color::kWhite);
      if (!list.empty()) {
        const std::size_t n = list.size();
        const std::size_t shown = static_cast<std::size_t>(phase) % n;
        const CalEvent& e = *list[shown];
        drawText(f, x + 9, y + 1, std::string(e.month) + (e.star ? "*" : ""), kF3,
                 past ? kDim : e.session ? color::kAmber : e.importance == 3 ? color::kWhite : color::kBeige);
        if (n > 1) {
          for (std::size_t j = 0; j < n && j < 4; ++j) f.set(kCols[i + 1] - 3, y + static_cast<int>(j) * 2, j == shown ? color::kBeige : kDim);
        }
      }
      if (day == now.day) f.rect(kCols[i] + 1, y + 6, kCols[i + 1] - kCols[i] - 2, 1, color::kBlue);
    }
    ++row;
  }
}

}  // namespace

const CalEvent* calendarNextImportant(const CalendarData& data, int64_t nowMs, int64_t* minutesLeft) {
  const int64_t nowMin = (nowMs < 0 ? 0 : nowMs) / kMinuteMs;
  const CalEvent* best = nullptr;
  int64_t bestMin = 0;
  for (const CalEvent& e : data.events) {
    if (e.importance != 3 || e.star || e.session || e.utcMs == kNoTime) continue;
    const int64_t m = calendarEventMinute(e);
    if (m > nowMin && (best == nullptr || m < bestMin)) {
      best = &e;
      bestMin = m;
    }
  }
  if (best != nullptr && minutesLeft != nullptr) *minutesLeft = bestMin - nowMin;
  return best;
}

void drawCalendarScreen(Canvas& f, int64_t nowMs, int64_t screenMs, const BoardData& data, const Settings& settings) {
  Now now;
  now.t = toWarsaw(nowMs);
  now.day = daysFromCivil(now.t.year, now.t.month, now.t.day);
  now.minuteOfDay = now.t.hour * 60 + now.t.minute;
  const CalendarView view = settings.calendarView == 1 ? CalendarView::kWeek : settings.calendarView == 2 ? CalendarView::kMonth : CalendarView::kDay;
  if (data.calendar == nullptr) {
    const CalendarData empty;
    drawHeader(f, nowMs, now, view, 0, 1, empty, false);
    drawTextCentered(f, 64, 34, "BRAK DANYCH", kF3, kDim);
    return;
  }
  switch (view) {
    case CalendarView::kDay: drawDay(f, nowMs, screenMs, now, *data.calendar); break;
    case CalendarView::kWeek: drawWeek(f, nowMs, screenMs, now, *data.calendar); break;
    case CalendarView::kMonth: drawMonth(f, nowMs, screenMs, now, *data.calendar); break;
  }
}

}  // namespace tablica
