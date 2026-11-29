#pragma once
// Ekran dzienny (makieta F1, zrodla_js/dzien.js): zegar, faza GPW, stopy i 10Y, przewijany pasek.
#include <cstdint>
#include <vector>

#include "../data_model.h"
#include "../framebuffer.h"

namespace tablica {

// Prędkość paska w diodach na sekundę.
constexpr int kTickerSpeed = 22;

// PRÓG ŚWIEŻOŚCI (do zmiany tutaj): rentowność jest bieżąca (biała), gdy ma najwyżej tyle dni
// roboczych (poniedziałek-piątek, bez świąt), licząc dni po dacie wartości aż do dzisiaj włącznie.
// Przy 2: dane z czwartku są białe do poniedziałku, z piątku do wtorku.
constexpr int kFreshYieldMaxBusinessDays = 2;

// PROPORCJA ROTACJI (do zmiany tutaj): ile razy w jednym obiegu pojawia się kraj z bieżącą dzienną
// rentownością na każde jedno pojawienie się kraju opóźnionego, miesięcznego albo bez danych.
// 1 = wszystkie tak samo często.
constexpr int kFreshRotationWeight = 3;

// Kraje w rotacji (bez PL i USA, które są zawsze na ekranie).
constexpr int kRotationCountries = 36;

// Czy rentowność przekroczyła próg świeżości (data liczona w Warszawie). Dane przykładowe nie
// starzeją się: liczone są względem chwili ich wygenerowania. Bez daty: false.
bool yieldIsOutdated(const BoardData& data, const CountryData& country, int64_t nowMs);

// Kraj z bieżącą, dzienną rentownością (częściej pokazywany w rotacji).
bool yieldIsFresh(const BoardData& data, const CountryData* country, int64_t nowMs);

// Kolejność jednego obiegu rotacji: kraje świeże powtarzają się kFreshRotationWeight razy, rozłożone
// równomiernie. Gdy wszystkie są świeże albo wszystkie opóźnione, każdy występuje raz.
std::vector<const char*> countryRotation(const BoardData& data, int64_t nowMs);

// Numer pary krajów (od 0, z `pairs`) pokazywanej o danej godzinie; zmienia się co godzinę.
int countryPairIndex(int dayOfYear, int hour, int pairs);

void drawDayScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data);

}  // namespace tablica
