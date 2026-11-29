#pragma once
// Ocena warunków do patrzenia w niebo (funkcja rate() z niebo.js, tabela w docs/01_ekrany.md).
#include <cstdint>

#include "data_model.h"

namespace tablica {

// Pogoda w chwili ms: interpolacja liniowa między godzinami prognozy. Poza prognozą tej nocy
// trzyma skrajną wartość. false, gdy w danych nie ma ani jednego punktu z nocy zaczynającej się
// w eveningMs (18:00 czasu warszawskiego).
bool forecastAt(const Weather& weather, int64_t eveningMs, int64_t ms, NightPoint& out);

// Wilgotność względna w procentach z temperatury i punktu rosy.
double relativeHumidity(double temp, double dew);

struct SkyRating {
  double effectiveClouds;  // 0-1
  double humidity;         // %
  double dewMargin;        // T - Td
  bool fog;
  int cloudScore;    // 1-5
  int transparency;  // 1-5
  int seeing;        // 1-5
  double points;     // 0-10
};

SkyRating rateSky(const NightPoint& weather);

}  // namespace tablica
