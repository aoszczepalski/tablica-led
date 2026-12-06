#include "calendar_data.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "civil_time.h"
#include "json_reader.h"

namespace tablica {

namespace {

template <std::size_t N>
void copyText(char (&dst)[N], const std::string& src) {
  const std::size_t n = src.size() < N - 1 ? src.size() : N - 1;
  std::memcpy(dst, src.data(), n);
  dst[n] = '\0';
}

bool readTimeField(JsonReader& r, int64_t& out) {
  std::string text;
  int64_t ms = 0;
  if (r.string(text) && parseUtc(text, ms)) {
    out = ms;
    return true;
  }
  return false;
}

// "RRRR-MM-DD" na dni od 1.01.1970; false dla innego zapisu.
bool readDay(JsonReader& r, int32_t& out) {
  std::string t;
  if (!r.string(t) || t.size() != 10 || t[4] != '-' || t[7] != '-') return false;
  const int digits[8] = {0, 1, 2, 3, 5, 6, 8, 9};
  for (int i : digits) {
    const char c = t[static_cast<std::size_t>(i)];
    if (c < '0' || c > '9') return false;
  }
  const auto num = [&](int at, int len) {
    int v = 0;
    for (int i = 0; i < len; ++i) v = v * 10 + (t[static_cast<std::size_t>(at + i)] - '0');
    return v;
  };
  const int y = num(0, 4), m = num(5, 2), d = num(8, 2);
  if (m < 1 || m > 12 || d < 1 || d > 31) return false;
  out = static_cast<int32_t>(daysFromCivil(y, m, d));
  return true;
}

void setTime(CalEvent& e, int64_t utcMs) {
  e.utcMs = utcMs;
  const LocalTime t = toWarsaw(utcMs);
  e.minute = static_cast<int16_t>(t.hour * 60 + t.minute);
}

void readEvent(JsonReader& r, CalendarData& out) {
  CalEvent e;
  bool hasDay = false;
  std::string kind, country, label, week, month, pop, actual, note, timeText;
  double importance = 0;
  double noResult = 0;
  int64_t utc = kNoTime;
  r.object([&](std::string_view key) {
    if (key == "dzien") hasDay = readDay(r, e.day);
    else if (key == "utc") readTimeField(r, utc);
    else if (key == "kraj") r.string(country);
    else if (key == "etykieta") r.string(label);
    else if (key == "tydzien") r.string(week);
    else if (key == "miesiac") r.string(month);
    else if (key == "waznosc") r.number(importance);
    else if (key == "rodzaj") r.string(kind);
    else if (key == "pop") r.string(pop);
    else if (key == "wyn") r.string(actual);
    else if (key == "opis") r.string(note);
    else if (key == "godzina_tekst") r.string(timeText);
    else if (key == "bez_zrodla") r.number(noResult);
    else if (key == "gwiazdka") {
      double v = 0;
      r.number(v);
      e.star = v != 0;
    } else if (key == "godzina_status") {
      std::string s;
      r.string(s);
      e.hourStatus = static_cast<uint8_t>(s == "potwierdzona" ? 2 : s == "zwyczajowa" ? 1 : 0);
    }
  });
  if (!hasDay || label.empty()) return;
  e.importance = static_cast<uint8_t>(importance < 0 ? 0 : importance > 3 ? 3 : importance);
  e.bank = kind == "bank";
  e.noResult = noResult != 0;
  if (utc != kNoTime) setTime(e, utc);
  copyText(e.country, country);
  copyText(e.label, label);
  copyText(e.week, week.empty() ? label : week);
  copyText(e.month, month);
  copyText(e.pop, pop);
  copyText(e.actual, actual);
  copyText(e.note, note);
  copyText(e.timeText, timeText);
  out.events.push_back(e);
}

// Dzień giełdy: GPW (PL) albo NYSE (US); skrócona sesja ma godzinę zamknięcia.
void readSession(JsonReader& r, std::vector<CalEvent>& out) {
  CalEvent e;
  bool hasDay = false;
  std::string exchange, state;
  int64_t closeMs = kNoTime;
  r.object([&](std::string_view key) {
    if (key == "dzien") hasDay = readDay(r, e.day);
    else if (key == "gielda") r.string(exchange);
    else if (key == "stan") r.string(state);
    else if (key == "zamkniecie_utc") readTimeField(r, closeMs);
  });
  if (!hasDay || exchange.empty()) return;
  e.session = true;
  e.closed = state != "skrocona";
  if (!e.closed && closeMs != kNoTime) setTime(e, closeMs);
  const bool nyse = exchange == "NYSE";
  copyText(e.country, nyse ? std::string("US") : exchange == "GPW" ? std::string("PL") : std::string("EZ"));
  copyText(e.label, exchange + (e.closed ? " ZAM" : " 1/2"));
  copyText(e.week, exchange);
  copyText(e.month, e.closed ? (nyse ? std::string("NYS") : exchange) : std::string("1/2"));
  out.push_back(e);
}

}  // namespace

ParseStatus parseCalendar(std::string_view json, CalendarData& out) {
  CalendarData data;
  std::vector<CalEvent> sessions;
  JsonReader r(json);
  double version = 0;
  bool hasList = false;
  const bool isObject = r.object([&](std::string_view key) {
    if (key == "wersja") r.number(version);
    else if (key == "wygenerowano_utc") readTimeField(r, data.generatedMs);
    else if (key == "mock") r.boolean(data.mock);
    else if (key == "zdarzenia") {
      hasList = true;
      r.array([&]() { readEvent(r, data); });
    } else if (key == "sesje") {
      r.array([&]() { readSession(r, sessions); });
    } else if (key == "bez_daty") {
      r.array([&]() {
        std::vector<std::string> pair;
        r.array([&]() {
          std::string s;
          r.string(s);
          pair.push_back(s);
        });
        if (pair.size() == 2 && data.undated.size() < static_cast<std::size_t>(kCalMaxUndated)) {
          data.undated.push_back(pair[0] + " " + pair[1]);
        }
      });
    }
  });
  if (!r.ok() || !r.atEnd()) return ParseStatus::kBadJson;
  if (!isObject || version != 1 || !hasList) return ParseStatus::kNotData;
  data.events.insert(data.events.end(), sessions.begin(), sessions.end());
  out = std::move(data);
  return ParseStatus::kOk;
}

std::vector<const CalEvent*> calendarDay(const CalendarData& data, int32_t day, bool monthOnly) {
  std::vector<const CalEvent*> list;
  for (const CalEvent& e : data.events) {
    if (e.day == day && (!monthOnly || e.month[0] != '\0')) list.push_back(&e);
  }
  std::stable_sort(list.begin(), list.end(), [](const CalEvent* a, const CalEvent* b) {
    const int ma = a->minute >= 0 ? a->minute : 9999, mb = b->minute >= 0 ? b->minute : 9999;
    if (ma != mb) return ma < mb;
    return a->importance > b->importance;
  });
  return list;
}

std::vector<std::string> calendarDiagnostics(const CalendarData& data, int64_t nowMs) {
  std::vector<std::string> lines;
  if (nowMs < 0) return lines;
  for (const CalEvent& e : data.events) {
    if (!e.bank || e.session || e.noResult || e.utcMs == kNoTime || e.importance < 2 || e.actual[0] != '\0') continue;
    const int64_t late = nowMs - e.utcMs;
    if (late <= kBankLateAfterMs || late >= kBankLateUntilMs) continue;
    if (lines.size() >= static_cast<std::size_t>(kCalMaxLate)) break;
    const LocalTime t = toWarsaw(e.utcMs);
    char text[96];
    std::snprintf(text, sizeof text, "%s %s: decyzja %02d:%02d (%02d.%02d), brak WYN %lld min po terminie", e.country, e.label,
                  t.hour, t.minute, t.day, t.month, static_cast<long long>(late / kMinuteMs));
    lines.push_back(text);
  }
  return lines;
}

int64_t calendarEventMinute(const CalEvent& e) { return e.utcMs == kNoTime ? -1 : e.utcMs / kMinuteMs; }

}  // namespace tablica
