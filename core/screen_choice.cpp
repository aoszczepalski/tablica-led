#include "screen_choice.h"

#include "data_model.h"
#include "calendar_data.h"
#include "heat_data.h"
#include "spolki_data.h"

namespace tablica {
namespace {

constexpr ChoiceEntry kEntries[kChoiceEntries] = {
    // Grupa NOTOWANIA: stan bez wyboru (plan doby; na tablicy domyślnie sam ekran Notowania).
    {ChoiceGroup::kQuotes, 0, "notowania", true, Screen::kDay, -1, ChoiceNeed::kNothing},
    // HEAT MAPY: kolejność plansz jak w heatmapy.json (docs/13_heat_mapy.md).
    {ChoiceGroup::kHeat, 0, "heat.sp500", true, Screen::kHeat, 0, ChoiceNeed::kHeatBoard},
    {ChoiceGroup::kHeat, 1, "heat.wig", true, Screen::kHeat, 1, ChoiceNeed::kHeatBoard},
    {ChoiceGroup::kHeat, 2, "heat.stoxx600", true, Screen::kHeat, 2, ChoiceNeed::kHeatBoard},
    {ChoiceGroup::kHeat, 3, "heat.krypto", true, Screen::kHeat, 3, ChoiceNeed::kHeatBoard},
    // OMOWIENIA: WIG20 i MAG 7 (docs/14_spolki_makiety.md), wymagają spolki.json.
    {ChoiceGroup::kDiscussions, 0, "omowienia.wig20", true, Screen::kWig20, -1, ChoiceNeed::kSpolkiWig20},
    {ChoiceGroup::kDiscussions, 1, "omowienia.mag7", true, Screen::kMag7, -1, ChoiceNeed::kSpolkiMag7},
    // KALENDARZ: widok w grupie to Settings::calendarView (core/remote.cpp, withRemote); potrzebny wczytany kalendarz.json.
    {ChoiceGroup::kCalendar, 0, "kalendarz.dzien", true, Screen::kCalendar, -1, ChoiceNeed::kCalendarData},
    {ChoiceGroup::kCalendar, 1, "kalendarz.tydzien", true, Screen::kCalendar, -1, ChoiceNeed::kCalendarData},
    {ChoiceGroup::kCalendar, 2, "kalendarz.miesiac", true, Screen::kCalendar, -1, ChoiceNeed::kCalendarData},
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

std::string pinnedChoiceText(int index) {
  // Grupa NOTOWANIA to brak wyboru, więc nie ma czego zapisywać.
  if (index < 0 || index >= kChoiceEntries || kEntries[index].group == ChoiceGroup::kQuotes) return {};
  return std::string(kVersionPrefix) + kEntries[index].id;
}

int pinnedChoiceFromText(std::string_view text) {
  if (text.size() <= kVersionPrefix.size() || text.substr(0, kVersionPrefix.size()) != kVersionPrefix) return -1;
  const int index = choiceIndexFromId(text.substr(kVersionPrefix.size()));
  return index >= 0 && kEntries[index].group != ChoiceGroup::kQuotes ? index : -1;
}

}  // namespace tablica
