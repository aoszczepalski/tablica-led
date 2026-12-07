// Plan własny doby (UserPlan): przedziały, północ, zmiana czasu, święta, F5, brak danych, pierwszeństwo, ustawienia
// i kodek zapisu (firmware/logika/plan_zapis). Opis: docs/19_plan_doby_edytor.md.
#include <cstdio>
#include <cstring>
#include <string>

#include "civil_time.h"
#include "plan_zapis.h"
#include "remote.h"
#include "scheduler.h"
#include "screen_choice.h"
#include "settings.h"
#include "testing.h"
#include "user_plan.h"

using namespace tablica;

namespace {

// Wiersze tabeli wyboru (core/screen_choice.cpp).
constexpr int kRowHeatWig = 2, kRowWig20 = 5, kRowCalWeek = 8, kRowMap = 10, kRowSky = 11,
              kRowSolar = 12, kRowF5 = 13, kRowF8 = 14, kRowMandelbrot = 15, kRowDrawing = 16;

struct E {
  int start;  // kwadrans 0-95
  int code;
  int flags;
};

// h:m na kwadrans
constexpr int q(int h, int m = 0) { return h * 4 + m / 15; }

UserPlan makePlan(const E* work, int nWork, const E* weekend, int nWeekend) {
  UserPlan plan;
  plan.enabled = true;
  plan.count[0] = static_cast<unsigned char>(nWork);
  plan.count[1] = static_cast<unsigned char>(nWeekend);
  for (int i = 0; i < nWork; ++i)
    plan.entries[0][i] = {static_cast<unsigned char>(work[i].start), static_cast<unsigned char>(work[i].code),
                          static_cast<unsigned char>(work[i].flags)};
  for (int i = 0; i < nWeekend; ++i)
    plan.entries[1][i] = {static_cast<unsigned char>(weekend[i].start), static_cast<unsigned char>(weekend[i].code),
                          static_cast<unsigned char>(weekend[i].flags)};
  return plan;
}

Settings withPlan(const UserPlan& plan) {
  Settings s;
  s.schedule.plan = plan;
  return sanitized(s);
}

ChoiceAvailability fullData() {
  ChoiceAvailability a;
  a.heatBoards = 4;
  a.spolkiWig20 = 20;
  a.spolkiMag7 = 7;
  a.calendarEvents = 5;
  return a;
}

int64_t at(int y, int mo, int d, int h, int mi = 0) { return fromWarsaw(y, mo, d, h, mi); }

Segment seg(const Settings& s, int64_t t) { return segmentAt(t, s.schedule); }

bool screenIs(const Settings& s, int64_t t, Screen expected) {
  const Segment g = seg(s, t);
  if (g.screen != expected) {
    const LocalTime l = toWarsaw(t);
    std::printf("  %04d-%02d-%02d %02d:%02d: ekran %d zamiast %d\n", l.year, l.month, l.day, l.hour, l.minute,
                static_cast<int>(g.screen), static_cast<int>(expected));
  }
  return g.screen == expected;
}

// Plan A: dni robocze 0:00 NOTOWANIA, 6:00 mapa, 9:30 F5, 12:00 WIG20, 20:00 cykl nocny; weekend: 0:00 niebo, 10:00 Układ.
const E kWork[] = {{q(0), 0, 0}, {q(6), kRowMap, 0}, {q(9, 30), kRowF5, 0}, {q(12), kRowWig20, 0}, {q(20), kPlanCodeNight, 0}};
const E kWeekend[] = {{q(0), kRowSky, 0}, {q(10), kRowSolar, 0}};

TEST(user_plan_przedzialy_i_polnoc) {
  const Settings s = withPlan(makePlan(kWork, 5, kWeekend, 2));
  CHECK(s.schedule.plan.enabled);
  const ChoiceAvailability avail = fullData();
  // wtorek 1.12.2026 (sezon świąteczny)
  CHECK(screenIs(s, at(2026, 12, 1, 0, 0), Screen::kDay));
  CHECK(screenIs(s, at(2026, 12, 1, 5, 59), Screen::kDay));
  CHECK(screenIs(s, at(2026, 12, 1, 6, 0), Screen::kMap));
  CHECK(screenIs(s, at(2026, 12, 1, 9, 29), Screen::kMap));
  CHECK(screenIs(s, at(2026, 12, 1, 9, 30), Screen::kXmas));
  CHECK(screenIs(s, at(2026, 12, 1, 11, 59), Screen::kXmas));
  CHECK(screenIs(s, at(2026, 12, 1, 12, 0), Screen::kWig20));
  CHECK(screenIs(s, at(2026, 12, 1, 19, 59), Screen::kWig20));
  CHECK(screenIs(s, at(2026, 12, 1, 20, 0), Screen::kSky));  // cykl nocny zaczyna się Księżycem
  CHECK(screenIs(s, at(2026, 12, 1, 20, 31), Screen::kSolar));
  CHECK(!seg(s, at(2026, 12, 1, 20, 31)).night);  // jasność nocna według godzin dnia i nocy (7-22), nie planu
  CHECK(!seg(s, at(2026, 12, 1, 12, 0)).night);
  // przedział trwa do początku następnego; granice odcinka
  const Segment map = seg(s, at(2026, 12, 1, 7, 0));
  CHECK(map.startMs == at(2026, 12, 1, 7, 0) || map.startMs == at(2026, 12, 1, 6, 0));  // cięcie na świcie (7:00) dopuszczalne
  CHECK(map.endMs == at(2026, 12, 1, 9, 30));
  // północ: piątek -> sobota (cykl nocny kończy się, o północy plan weekendu)
  CHECK(seg(s, at(2026, 12, 4, 23, 59)).screen == Screen::kMap);  // cykl nocny od 20:00: 3 h 59 min, reszta 29 z 40 min
  CHECK(screenIs(s, at(2026, 12, 5, 0, 0), Screen::kSky));
  CHECK(seg(s, at(2026, 12, 4, 23, 59)).endMs == at(2026, 12, 5, 0, 0));
  CHECK(screenIs(s, at(2026, 12, 5, 9, 59), Screen::kSky));
  CHECK(screenIs(s, at(2026, 12, 5, 10, 0), Screen::kSolar));
  // niedziela -> poniedziałek: o północy plan następnego dnia (dni robocze), choć przedział weekendu trwał do 24:00
  CHECK(screenIs(s, at(2026, 12, 6, 23, 59), Screen::kSolar));
  CHECK(screenIs(s, at(2026, 12, 7, 0, 0), Screen::kDay));
  CHECK(seg(s, at(2026, 12, 6, 23, 59)).endMs == at(2026, 12, 7, 0, 0));
  // planNextChange i planMomentAt zgadzają się z segmentAt
  const PlanMoment m = planMomentAt(s, at(2026, 12, 1, 12, 30), avail);
  CHECK(m.screen == Screen::kWig20 && m.row == kRowWig20);
  PlanMoment next;
  CHECK(planNextChange(s, at(2026, 12, 1, 12, 30), avail, next));
  CHECK(next.startMs > at(2026, 12, 1, 12, 30));
}

TEST(user_plan_swieto_jak_roboczy_i_f5_poza_sezonem) {
  const Settings s = withPlan(makePlan(kWork, 5, kWeekend, 2));
  // Poniedziałek Wielkanocny 6.04.2026 to dzień roboczy planu (weekdays), poza sezonem F5 zamienia się na NOTOWANIA.
  CHECK(screenIs(s, at(2026, 4, 6, 6, 30), Screen::kMap));
  CHECK(screenIs(s, at(2026, 4, 6, 10, 0), Screen::kDay));
  // 26.12.2026 to sobota i święto: plan weekendu
  CHECK(screenIs(s, at(2026, 12, 26, 12, 0), Screen::kSolar));
  // Granice sezonu: 30.11 jeszcze nie, 1.12 tak; 6.01 tak, 7.01 nie
  CHECK(screenIs(s, at(2026, 11, 30, 10, 0), Screen::kDay));
  CHECK(screenIs(s, at(2026, 12, 1, 10, 0), Screen::kXmas));
  CHECK(screenIs(s, at(2027, 1, 6, 10, 0), Screen::kXmas));
  CHECK(screenIs(s, at(2027, 1, 7, 10, 0), Screen::kDay));
}

TEST(user_plan_brak_danych_to_notowania) {
  const Settings s = withPlan(makePlan(kWork, 5, kWeekend, 2));
  const int64_t t = at(2026, 12, 1, 13, 0);
  CHECK(seg(s, t).screen == Screen::kWig20 && seg(s, t).choice == kRowWig20);
  const PlanMoment none = planMomentAt(s, t, ChoiceAvailability());
  CHECK(none.screen == Screen::kDay && none.row == -1);
  const PlanMoment some = planMomentAt(s, t, fullData());
  CHECK(some.screen == Screen::kWig20 && some.row == kRowWig20);
  // jeszcze nieznane (kBoardsUnknown) także zamienia się na NOTOWANIA
  ChoiceAvailability waiting;
  waiting.spolkiWig20 = kBoardsUnknown;
  CHECK(planMomentAt(s, t, waiting).screen == Screen::kDay);

  // Widoki: heat (plansza), kalendarz (widok)
  const E heat[] = {{q(0), kRowHeatWig, 0}};
  const E cal[] = {{q(0), kRowCalWeek, 0}};
  const Settings sh = withPlan(makePlan(heat, 1, cal, 1));
  const Segment h = seg(sh, at(2026, 12, 1, 12, 0));
  CHECK(h.screen == Screen::kHeat && planViewBoard(h) == 1 && planViewCalendar(h) == -1);
  const Segment c = seg(sh, at(2026, 12, 5, 12, 0));
  CHECK(c.screen == Screen::kCalendar && planViewCalendar(c) == 1 && planViewBoard(c) == -1);
  CHECK(planMomentAt(sh, at(2026, 12, 1, 12, 0), ChoiceAvailability()).screen == Screen::kDay);
}

TEST(user_plan_okienka_mapy_i_pierwszenstwo_onlyMandelbrot) {
  // NOTOWANIA z okienkami od 7:00 do 22:00, cykl nocny od 22:00 i od północy (ciągły)
  const E work[] = {{q(7), 0, kPlanFlagMapWindows}, {q(22), kPlanCodeNight, 0}};
  const E weekend[] = {{q(0), 0, 0}};
  Settings s = withPlan(makePlan(work, 2, weekend, 1));
  CHECK(screenIs(s, at(2026, 6, 2, 10, 0), Screen::kMap));
  CHECK(screenIs(s, at(2026, 6, 2, 10, 1), Screen::kMap));
  CHECK(screenIs(s, at(2026, 6, 2, 10, 2), Screen::kDay));
  CHECK(screenIs(s, at(2026, 6, 2, 10, 29), Screen::kDay));
  CHECK(screenIs(s, at(2026, 6, 2, 10, 30), Screen::kMap));
  CHECK(screenIs(s, at(2026, 12, 2, 10, 0), Screen::kXmas));  // w sezonie F5 zamiast mapy
  // onlyMandelbrot ponad planem własnym
  s.schedule.onlyMandelbrot = true;
  CHECK(screenIs(s, at(2026, 6, 2, 10, 0), Screen::kMandelbrot));
  CHECK(screenIs(s, at(2026, 6, 2, 23, 0), Screen::kMandelbrot));
  s.schedule.onlyMandelbrot = false;
  // plan własny ponad onlyQuotes
  s.schedule.onlyQuotes = true;
  CHECK(screenIs(s, at(2026, 6, 2, 10, 0), Screen::kMap));
  CHECK(screenIs(s, at(2026, 6, 2, 23, 0), Screen::kMap));  // cykl nocny z planu, nie "sama noc Notowań"
}

TEST(user_plan_pierwszenstwo_w_resolve) {
  const E work[] = {{q(0), kRowSky, 0}};
  const Settings s = withPlan(makePlan(work, 1, work, 1));
  const ChoiceAvailability avail = fullData();
  const int64_t now = at(2026, 6, 2, 12, 0);
  Remote r;
  Shown shown = resolve(r, now, s, AutoLight(), avail);
  CHECK(shown.screen == Screen::kSky && !shown.manual && !shown.pinned);
  // wybór na stałe wygrywa z planem własnym
  CHECK(applyCommand(r, {CommandKind::kPinScreen, kRowMap, 0}, now, s, avail));
  shown = resolve(r, now, s, AutoLight(), avail);
  CHECK(shown.screen == Screen::kMap && shown.pinned);
  // wybór z czasem wygrywa z wyborem na stałe
  CHECK(applyCommand(r, {CommandKind::kPinScreen, kRowSolar, 10}, now, s, avail));
  shown = resolve(r, now, s, AutoLight(), avail);
  CHECK(shown.screen == Screen::kSolar && shown.timed);
  // nadpisanie ekranu wygrywa ze wszystkim poniżej
  CHECK(applyCommand(r, {CommandKind::kShowScreen, static_cast<int>(Screen::kDay), 0}, now, s, avail));
  shown = resolve(r, now, s, AutoLight(), avail);
  CHECK(shown.screen == Screen::kDay && shown.manual);
  // "Wróć do planu doby" kończy nadpisanie; wybór z czasem i na stałe zostają (bez zmian w tej wersji)
  CHECK(applyCommand(r, {CommandKind::kResume, 0, 0}, now, s, avail));
  shown = resolve(r, now, s, AutoLight(), avail);
  CHECK(!shown.manual);
  // po czasie wyboru i usunięciu wyboru wraca plan własny
  Remote clean;
  CHECK(resolve(clean, now + 3 * kMinuteMs, s, AutoLight(), avail).screen == Screen::kSky);
  // plan z ekranem WIG20 bez danych: resolve pokazuje NOTOWANIA, z danymi WIG20 i bez zmiany widoku
  const E wig[] = {{q(0), kRowWig20, 0}};
  const Settings sw = withPlan(makePlan(wig, 1, wig, 1));
  CHECK(resolve(clean, now, sw, AutoLight(), ChoiceAvailability()).screen == Screen::kDay);
  CHECK(resolve(clean, now, sw, AutoLight(), avail).screen == Screen::kWig20);
  // widoki planu trafiają do Shown i do ustawień rysowania
  const E cal[] = {{q(0), kRowCalWeek, 0}};
  const Settings sc = withPlan(makePlan(cal, 1, cal, 1));
  const Shown sh = resolve(clean, now, sc, AutoLight(), avail);
  CHECK(sh.screen == Screen::kCalendar && sh.planCalendarView == 1);
  Settings drawing = sc;
  applyPlanView(drawing, sh);
  CHECK(drawing.calendarView == 1);
}

TEST(user_plan_zmiana_czasu_doby_23_i_25_godzin) {
  const E weekendDst[] = {{q(0), kRowSky, 0}, {q(2, 30), kRowMap, 0}, {q(4), kRowSolar, 0}};
  const Settings s = withPlan(makePlan(kWork, 5, weekendDst, 3));
  // Wiosna: niedziela 29.03.2026, doba trwa 23 godziny, godzina 2:30 nie istnieje.
  {
    const int64_t start = at(2026, 3, 29, 0, 0), end = at(2026, 3, 30, 0, 0);
    CHECK(end - start == 23 * 60 * kMinuteMs);
    int64_t previousEnd = start;
    int segments = 0;
    for (int64_t t = start; t < end; t += kMinuteMs) {
      const Segment g = seg(s, t);
      if (!CHECK(g.startMs <= t && t < g.endMs)) break;
      if (t == g.startMs) {  // początek odcinka dochodzi do poprzedniego bez dziury
        CHECK(g.startMs == previousEnd);
        previousEnd = g.endMs;
        ++segments;
      }
    }
    CHECK(previousEnd == end);
    CHECK(segments >= 3);
    // granica 2:30 przesunięta o godzinę (03:30 czasu letniego), Układ od 4:00
    CHECK(screenIs(s, at(2026, 3, 29, 3, 29), Screen::kSky));
    CHECK(screenIs(s, at(2026, 3, 29, 3, 30), Screen::kMap));
    CHECK(screenIs(s, at(2026, 3, 29, 4, 0), Screen::kSolar));
  }
  // Jesień: niedziela 25.10.2026, doba trwa 25 godzin, godzina 2:00-3:00 występuje dwa razy.
  {
    const int64_t start = at(2026, 10, 25, 0, 0), end = at(2026, 10, 26, 0, 0);
    CHECK(end - start == 25 * 60 * kMinuteMs);
    int64_t previousEnd = start;
    for (int64_t t = start; t < end; t += kMinuteMs) {
      const Segment g = seg(s, t);
      if (!CHECK(g.startMs <= t && t < g.endMs)) break;
      if (t == g.startMs) {
        CHECK(g.startMs == previousEnd);
        previousEnd = g.endMs;
      }
    }
    CHECK(previousEnd == end);
    // 2:30 liczy się przy pierwszym wystąpieniu (czas letni): mapa trwa przez powtórzoną godzinę do 4:00
    const int64_t mapStart = at(2026, 10, 25, 2, 30);
    CHECK(screenIs(s, mapStart - kMinuteMs, Screen::kSky));
    CHECK(screenIs(s, mapStart, Screen::kMap));
    CHECK(screenIs(s, mapStart + 90 * kMinuteMs, Screen::kMap));  // 2:00 drugi raz (czas zimowy)
    const Segment map = seg(s, mapStart + 5 * kMinuteMs);
    CHECK(map.startMs == mapStart);
    CHECK(map.endMs == at(2026, 10, 25, 4, 0));
    CHECK(map.endMs - map.startMs == 150 * kMinuteMs);
  }
}

// Plan odtwarzający plan wbudowany: te same ekrany co segmentAt bez planu.
TEST(user_plan_odtwarza_plan_wbudowany) {
  const E work[] = {{q(7), 0, kPlanFlagMapWindows}, {q(22), kPlanCodeNight, 0}};
  const Settings own = withPlan(makePlan(work, 2, work, 2));
  const Settings builtin = sanitized(Settings());
  CHECK(!builtin.schedule.plan.enabled);
  const int days[][3] = {{2026, 12, 1}, {2026, 12, 5}, {2027, 1, 6}, {2026, 3, 28}, {2026, 3, 29}, {2026, 10, 24}, {2026, 10, 25}, {2026, 6, 2}};
  int mismatches = 0;
  for (const auto& d : days) {
    const int64_t from = at(d[0], d[1], d[2], 0, 0), to = at(d[0], d[1], d[2] + 2, 0, 0);
    for (int64_t t = from; t < to; t += kMinuteMs) {
      const Segment a = seg(own, t), b = seg(builtin, t);
      if (a.screen != b.screen || a.night != b.night) {
        if (mismatches < 5) {
          const LocalTime l = toWarsaw(t);
          std::printf("  roznica %04d-%02d-%02d %02d:%02d: plan %d/%d, wbudowany %d/%d\n", l.year, l.month, l.day,
                      l.hour, l.minute, static_cast<int>(a.screen), a.night, static_cast<int>(b.screen), b.night);
        }
        ++mismatches;
      }
    }
  }
  CHECK(mismatches == 0);
}

TEST(user_plan_walidacja_i_sanitized) {
  UserPlan ok = makePlan(kWork, 5, kWeekend, 2);
  CHECK(planValid(ok));
  CHECK(planValid(UserPlan()));  // wyłączony
  // niedozwolone ekrany: F8 (tylko na czas), Rysowanie (niezaprogramowane), poza tabelą, nieznany kod
  CHECK(planCodeAllowed(17));  // NAPIS I ODLICZANIE (C5)
  for (const int bad : {kRowF8, kRowDrawing, 18, 99, 199, 201, 255}) {
    UserPlan p = makePlan(kWork, 5, kWeekend, 2);
    p.entries[0][1].code = static_cast<unsigned char>(bad);
    CHECK(!planValid(p));
    CHECK(!sanitized(withPlan(p)).schedule.plan.enabled || planValid(sanitized(withPlan(p)).schedule.plan));
    Settings s;
    s.schedule.plan = p;
    CHECK(!sanitized(s).schedule.plan.enabled);  // odrzucony cały plan: wraca domyślny
  }
  CHECK(planCodeAllowed(kRowMandelbrot) && planCodeAllowed(kPlanCodeNight) && planCodeAllowed(kRowF5));
  CHECK(!planCodeAllowed(kRowF8) && !planCodeAllowed(kRowDrawing) && !planCodeAllowed(-1));
  // początki nie rosnące, poza zakresem, za mało i za dużo przedziałów, flaga okienek przy innym ekranie niż NOTOWANIA
  UserPlan p = makePlan(kWork, 5, kWeekend, 2);
  p.entries[0][2].start = p.entries[0][1].start;
  CHECK(!planValid(p));
  p = makePlan(kWork, 5, kWeekend, 2);
  p.entries[1][1].start = 96;
  CHECK(!planValid(p));
  p = makePlan(kWork, 5, kWeekend, 2);
  p.count[0] = 0;
  CHECK(!planValid(p));
  p.count[0] = kPlanMaxEntries + 1;
  CHECK(!planValid(p));
  p = makePlan(kWork, 5, kWeekend, 2);
  p.entries[0][1].flags = kPlanFlagMapWindows;  // mapa z okienkami: nie
  CHECK(!planValid(p));
  p = makePlan(kWork, 5, kWeekend, 2);
  p.entries[0][0].flags = 2;  // nieznana flaga
  CHECK(!planValid(p));
  // 12 przedziałów na rodzaj dnia: dozwolone
  E twelve[12];
  for (int i = 0; i < 12; ++i) twelve[i] = {i * 8, i % 2 == 0 ? kRowMap : kRowSky, 0};
  CHECK(planValid(makePlan(twelve, 12, twelve, 12)));
}

TEST(user_plan_kodek_zapisu) {
  using namespace tablica::fw;
  UserPlan plan = makePlan(kWork, 5, kWeekend, 2);
  plan.holidayF5 = false;
  uint8_t blob[kPlanBlobMax];
  const size_t n = encodePlanBlob(plan, blob, sizeof(blob));
  CHECK(n == 4 + 3 * 7 + 2);
  UserPlan back;
  CHECK(decodePlanBlob(blob, n, back) == PlanDecode::kOk);
  CHECK(back.enabled && !back.holidayF5 && back.count[0] == 5 && back.count[1] == 2);
  for (int i = 0; i < 5; ++i)
    CHECK(back.entries[0][i].start == plan.entries[0][i].start && back.entries[0][i].code == plan.entries[0][i].code);
  CHECK(back.entries[1][1].code == kRowSolar);
  // rozmiary: od 12 do 78 bajtów
  const E one[] = {{0, 0, 0}};
  CHECK(encodePlanBlob(makePlan(one, 1, one, 1), blob, sizeof(blob)) == 12);
  E twelve[12];
  for (int i = 0; i < 12; ++i) twelve[i] = {i * 8, kRowMap, 0};
  CHECK(encodePlanBlob(makePlan(twelve, 12, twelve, 12), blob, sizeof(blob)) == kPlanBlobMax);
  CHECK(kPlanBlobMax == 78);
  // plan wyłączony albo niepoprawny: nic nie koduje
  CHECK(encodePlanBlob(UserPlan(), blob, sizeof(blob)) == 0);
  // CRC, długość, wersja
  const size_t m = encodePlanBlob(plan, blob, sizeof(blob));
  blob[6] ^= 0x01;
  CHECK(decodePlanBlob(blob, m, back) == PlanDecode::kBadCrc);
  blob[6] ^= 0x01;
  CHECK(decodePlanBlob(blob, m - 1, back) == PlanDecode::kBadCrc || decodePlanBlob(blob, m - 1, back) == PlanDecode::kBadLength);
  CHECK(decodePlanBlob(blob, 3, back) == PlanDecode::kBadLength);
  CHECK(decodePlanBlob(blob, 0, back) == PlanDecode::kBadLength);
  CHECK(crc16(reinterpret_cast<const uint8_t*>("123456789"), 9) == 0x29B1);  // CCITT-FALSE
  // hex: round-trip i błędy
  uint8_t payload[kPlanPayloadMax];
  const size_t pn = encodePlanPayload(plan, payload, sizeof(payload));
  CHECK(pn == 4 + 3 * 7);
  std::string hex;
  static const char* digits = "0123456789abcdef";
  for (size_t i = 0; i < pn; ++i) {
    hex += digits[payload[i] >> 4];
    hex += digits[payload[i] & 15];
  }
  UserPlan viaHex;
  CHECK(decodePlanHex(hex, viaHex) == PlanDecode::kOk && viaHex.count[0] == 5);
  CHECK(decodePlanHex(hex + "\n", viaHex) == PlanDecode::kOk);
  std::string upper = hex;
  for (char& c : upper) c = static_cast<char>(c >= 'a' && c <= 'f' ? c - 32 : c);
  CHECK(decodePlanHex(upper, viaHex) == PlanDecode::kOk);
  CHECK(decodePlanHex(hex.substr(0, hex.size() - 1), viaHex) == PlanDecode::kBadHex);
  CHECK(decodePlanHex("zz" + hex.substr(2), viaHex) == PlanDecode::kBadHex);
  CHECK(decodePlanHex("", viaHex) != PlanDecode::kOk);
  CHECK(decodePlanHex(std::string(kPlanBodyMax + 1, 'a'), viaHex) != PlanDecode::kOk);
  std::string wrongVersion = hex;
  wrongVersion[1] = '9';
  CHECK(decodePlanHex(wrongVersion, viaHex) == PlanDecode::kBadVersion);
  // ten sam ciąg buduje strona pilota (tests/pilot_js/plan.test.js): 6:00 NOTOWANIA z okienkami, 12:00 niebo, 18:00 mapa,
  // 22:00 cykl nocny; weekend cały dzień niebo
  UserPlan fromPage;
  CHECK(decodePlanHex("01010401180001300b00480a0058c800000b00", fromPage) == PlanDecode::kOk);
  CHECK(fromPage.holidayF5 && fromPage.count[0] == 4 && fromPage.count[1] == 1);
  CHECK(fromPage.entries[0][0].start == 24 && fromPage.entries[0][0].flags == kPlanFlagMapWindows);
  CHECK(fromPage.entries[0][3].code == kPlanCodeNight && fromPage.entries[1][0].code == kRowSky);
  // niedozwolony ekran w ładunku (F8) odrzucony
  payload[4 + 3 + 1] = static_cast<uint8_t>(kRowF8);
  CHECK(decodePlanPayload(payload, pn, viaHex) == PlanDecode::kInvalid);
  CHECK(planDecodeText(PlanDecode::kBadCrc) != nullptr && std::strchr(planDecodeText(PlanDecode::kInvalid), '"') == nullptr);
}

TEST(user_plan_json) {
  using namespace tablica::fw;
  const Settings s = withPlan(makePlan(kWork, 5, kWeekend, 2));
  std::string json;
  json.reserve(kPlanJsonCapacity);
  const char* before = json.data();
  planJsonInto(json, s, false, 7, at(2026, 12, 1, 12, 30), fullData());
  CHECK(!json.empty() && json.size() < kPlanJsonCapacity);
  CHECK(json.data() == before);  // bez realokacji
  CHECK(json.find("\"wersja\":7") != std::string::npos);
  planJsonInto(json, s, true, 7, at(2026, 12, 1, 12, 30), fullData());
  CHECK(json.data() == before && json.size() < kPlanJsonCapacity);
  // największy plan też mieści się w stałym buforze
  E twelve[12];
  for (int i = 0; i < 12; ++i) twelve[i] = {i * 8, kRowMap, 0};
  const Settings big = withPlan(makePlan(twelve, 12, twelve, 12));
  planJsonInto(json, big, false, 4294967295u, at(2026, 12, 1, 12, 30), fullData());
  CHECK(json.size() < kPlanJsonCapacity);
  std::printf("  najdluzszy /api/plan: %zu B z %zu\n", json.size(), kPlanJsonCapacity);
}

}  // namespace
