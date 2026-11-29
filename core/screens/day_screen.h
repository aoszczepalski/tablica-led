#pragma once
// Ekran dzienny (makieta F1, zrodla_js/dzien.js): zegar, faza GPW, stopy i 10Y, przewijany pasek.
#include <cstdint>
#include <vector>

#include "../data_model.h"
#include "../framebuffer.h"

namespace tablica {

// Prędkość paska w diodach na sekundę.
constexpr int kTickerSpeed = 22;

// PROPORCJA ROTACJI (do zmiany tutaj): ile razy w jednym obiegu pojawia się kraj z bieżącą dzienną
// rentownością na każde jedno pojawienie się kraju opóźnionego, miesięcznego albo bez danych.
// 1 = wszystkie tak samo często.
constexpr int kFreshRotationWeight = 3;

// Kraje w rotacji (bez PL i USA, które są zawsze na ekranie).
constexpr int kRotationCountries = 36;

// Kolejność jednego obiegu rotacji: kraje świeże powtarzają się kFreshRotationWeight razy, rozłożone
// równomiernie. Gdy wszystkie są świeże albo wszystkie opóźnione, każdy występuje raz.
std::vector<const char*> countryRotation(const BoardData& data, int64_t nowMs);

// Numer pary krajów (od 0, z `pairs`) pokazywanej o danej godzinie; zmienia się co godzinę.
int countryPairIndex(int dayOfYear, int hour, int pairs);

void drawDayScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data);

}  // namespace tablica
