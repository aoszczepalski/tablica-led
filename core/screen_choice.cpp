#include "screen_choice.h"

#include "data_model.h"
#include "calendar_data.h"
#include "heat_data.h"
#include "spolki_data.h"

namespace tablica {
namespace {

constexpr ChoiceEntry kEntries[kChoiceEntries] = {
    // Grupa NOTOWANIA: stan bez wyboru (plan doby; na tablicy domyślnie sam ekran Notowania).
    {ChoiceGroup::kQuotes, 0, "notowania", true, Screen::kDay, -1, ChoiceNeed::kNothing, false},
    // HEAT MAPY: kolejność plansz jak w heatmapy.json (docs/13_heat_mapy.md).
    {ChoiceGroup::kHeat, 0, "heat.sp500", true, Screen::kHeat, 0, ChoiceNeed::kHeatBoard, false},
    {ChoiceGroup::kHeat, 1, "heat.wig", true, Screen::kHeat, 1, ChoiceNeed::kHeatBoard, false},
    {ChoiceGroup::kHeat, 2, "heat.stoxx600", true, Screen::kHeat, 2, ChoiceNeed::kHeatBoard, false},
    {ChoiceGroup::kHeat, 3, "heat.krypto", true, Screen::kHeat, 3, ChoiceNeed::kHeatBoard, false},
    // OMOWIENIA: WIG20 i MAG 7 (docs/14_spolki_makiety.md), wymagają spolki.json.
    {ChoiceGroup::kDiscussions, 0, "omowienia.wig20", true, Screen::kWig20, -1, ChoiceNeed::kSpolkiWig20, false},
    {ChoiceGroup::kDiscussions, 1, "omowienia.mag7", true, Screen::kMag7, -1, ChoiceNeed::kSpolkiMag7, false},
    // KALENDARZ: widok w grupie to Settings::calendarView (core/remote.cpp, withRemote); potrzebny wczytany kalendarz.json.
    {ChoiceGroup::kCalendar, 0, "kalendarz.dzien", true, Screen::kCalendar, -1, ChoiceNeed::kCalendarData, false},
    {ChoiceGroup::kCalendar, 1, "kalendarz.tydzien", true, Screen::kCalendar, -1, ChoiceNeed::kCalendarData, false},
    {ChoiceGroup::kCalendar, 2, "kalendarz.miesiac", true, Screen::kCalendar, -1, ChoiceNeed::kCalendarData, false},
    // Nowe wiersze zawsze na końcu (docs/17_pilot_uklad.md). ŚWIAT I NIEBO: ekrany liczone z daty, bez danych z sieci.
    {ChoiceGroup::kWorld, 0, "swiat.mapa", true, Screen::kMap, -1, ChoiceNeed::kNothing, false},
    {ChoiceGroup::kWorld, 1, "swiat.niebo", true, Screen::kSky, -1, ChoiceNeed::kNothing, false},
    {ChoiceGroup::kWorld, 2, "swiat.uklad", true, Screen::kSolar, -1, ChoiceNeed::kNothing, false},
    // Świąteczny F5 do wyboru cały rok; plan doby pokazuje go sam tylko od 1.12 do 6.01 (core/scheduler.cpp).
    {ChoiceGroup::kWorld, 3, "swiat.swieta", true, Screen::kXmas, -1, ChoiceNeed::kNothing, false},
    // INNE: F8 tylko na czas (stałe odpytywanie adsb.fi jest poza zgodą), Mandelbrot, Rysowanie (C11, na stałe tylko zapisany rysunek).
    {ChoiceGroup::kOther, 0, "inne.f8", true, Screen::kWarsaw, -1, ChoiceNeed::kF8Enabled, true},
    {ChoiceGroup::kOther, 1, "inne.mandelbrot", true, Screen::kMandelbrot, -1, ChoiceNeed::kNothing, false},
    {ChoiceGroup::kOther, 2, "inne.rysowanie", true, Screen::kDrawing, -1, ChoiceNeed::kDrawing, false},
    // Własny napis i odliczania (C5, docs/20_c5_napis_odliczanie.md).
    {ChoiceGroup::kOther, 3, "inne.napis", true, Screen::kText, -1, ChoiceNeed::kCustomText, false},
};

constexpr std::string_view kVersionPrefix = "1:";

}  // namespace

const ChoiceEntry& choiceEntry(int index) { return kEntries[index >= 0 && index < kChoiceEntries ? index : 0]; }

int choiceIndex(int group, int view) {
  for (int i = 0; i < kChoiceEntries; ++i) {
    if (static_cast<int>(kEntries[i].group) == group && kEntries[i].view == view) return i;
  }
  return -1;
}

int choiceIndexFromId(std::string_view id) {
  for (int i = 0; i < kChoiceEntries; ++i) {
    if (id == kEntries[i].id) return i;
  }
  return -1;
}

ChoiceStatus choiceStatus(int index, const Settings& settings, const ChoiceAvailability& avail) {
  if (index < 0 || index >= kChoiceEntries) return ChoiceStatus::kNotProgrammed;
  const ChoiceEntry& e = kEntries[index];
  if (!e.programmed) return ChoiceStatus::kNotProgrammed;
  if (e.need == ChoiceNeed::kF8Enabled && !settings.f8Enabled) return ChoiceStatus::kDisabled;
  if (e.need == ChoiceNeed::kDrawing && !avail.drawingReady) return ChoiceStatus::kNoData;
  if (e.need == ChoiceNeed::kCustomText && avail.customPages <= 0) return ChoiceStatus::kNoData;
  if (e.need == ChoiceNeed::kHeatBoard) {
    if (!settings.heatEnabled) return ChoiceStatus::kDisabled;
    if (avail.heatBoards == kBoardsUnknown) return ChoiceStatus::kWaiting;
    if (e.board >= avail.heatBoards) return ChoiceStatus::kNoData;
  }
  if (e.need == ChoiceNeed::kSpolkiWig20 || e.need == ChoiceNeed::kSpolkiMag7) {
    const int count = e.need == ChoiceNeed::kSpolkiWig20 ? avail.spolkiWig20 : avail.spolkiMag7;
    if (count == kBoardsUnknown) return ChoiceStatus::kWaiting;
    if (count <= 0) return ChoiceStatus::kNoData;
    return ChoiceStatus::kAvailable;
  }
  if (e.need == ChoiceNeed::kCalendarData) {
    if (avail.calendarEvents == kBoardsUnknown) return ChoiceStatus::kWaiting;
    if (avail.calendarEvents <= 0) return ChoiceStatus::kNoData;
  }
  return ChoiceStatus::kAvailable;
}

ChoiceAvailability choiceAvailability(const BoardData& data, bool heatSettled, bool spolkiSettled, bool calendarSettled) {
  ChoiceAvailability a;
  if (data.heat != nullptr && !data.heat->boards.empty()) {
    a.heatBoards = static_cast<int>(data.heat->boards.size());
  } else {
    a.heatBoards = heatSettled ? 0 : kBoardsUnknown;
  }
  if (data.spolki != nullptr) {
    a.spolkiWig20 = static_cast<int>(data.spolki->wig20.items.size());
    a.spolkiMag7 = static_cast<int>(data.spolki->mag7.items.size());
  } else {
    a.spolkiWig20 = a.spolkiMag7 = spolkiSettled ? 0 : kBoardsUnknown;
  }
  if (data.calendar != nullptr && !data.calendar->events.empty()) {
    a.calendarEvents = static_cast<int>(data.calendar->events.size());
  } else {
    a.calendarEvents = calendarSettled ? 0 : kBoardsUnknown;
  }
  return a;
}

ChoiceAvailability choiceAvailability(const BoardData& data, bool dataSettled) {
  return choiceAvailability(data, dataSettled, dataSettled, dataSettled);
}

bool choicePersistable(int index) {
  return index >= 0 && index < kChoiceEntries && kEntries[index].group != ChoiceGroup::kQuotes && !kEntries[index].timedOnly;
}

std::string pinnedChoiceText(int index) {
  // Grupa NOTOWANIA to brak wyboru, a wiersz tylko na czas (F8) nie przeżywa restartu: nie ma czego zapisywać.
  if (!choicePersistable(index)) return {};
  return std::string(kVersionPrefix) + kEntries[index].id;
}

int pinnedChoiceFromText(std::string_view text) {
  if (text.size() <= kVersionPrefix.size() || text.substr(0, kVersionPrefix.size()) != kVersionPrefix) return -1;
  const int index = choiceIndexFromId(text.substr(kVersionPrefix.size()));
  return choicePersistable(index) ? index : -1;
}

}  // namespace tablica
