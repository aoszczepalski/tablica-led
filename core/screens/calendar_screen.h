#pragma once
// Ekran KALENDARZ w trzech widokach (DZIEN, TYDZIEN, MIESIAC), wzorzec: tools/podglad/makieta_kalendarz.js,
// opis i decyzje właściciela: docs/15_kalendarz_makiety.md. Dane: kalendarz.json (core/calendar_data.h).
#include <cstdint>

#include "../calendar_data.h"
#include "../data_model.h"
#include "../framebuffer.h"
#include "../settings.h"

namespace tablica {

enum class CalendarView : uint8_t { kDay = 0, kWeek = 1, kMonth = 2 };

constexpr int64_t kCalendarPageMs = 6000;  // strona widoku dnia, kolumna tygodnia i komórka miesiąca zmieniają się co tyle
constexpr int kCalendarPerPage = 4;        // zdarzeń na stronie widoku dnia

// Najbliższe zdarzenie ważności 3 z godziną (bez gwiazdki) po minucie nowMs; nullptr, gdy nie ma.
// minutesLeft: ile minut do niego.
const CalEvent* calendarNextImportant(const CalendarData& data, int64_t nowMs, int64_t* minutesLeft);

void drawCalendarScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data, const Settings& settings);

}  // namespace tablica
