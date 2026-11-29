#pragma once
// Ekran dzienny (makieta F1, zrodla_js/dzien.js): zegar, faza GPW, stopy i 10Y, przewijany pasek.
#include <cstdint>

#include "../data_model.h"
#include "../framebuffer.h"

namespace tablica {

// Prędkość paska w diodach na sekundę.
constexpr int kTickerSpeed = 22;

// Numer pary krajów (od 0) pokazywanej o danej godzinie; zmienia się co godzinę.
int countryPairIndex(int dayOfYear, int hour);
constexpr int kCountryPairs = 18;

void drawDayScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data);

}  // namespace tablica
