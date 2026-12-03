#pragma once
// Automatyczna jasność z czujnika światła (docs/12_obudowa_czujnik_zasilanie.md). Rdzeń dostaje odczyt
// w luksach (z czujnika na tablicy albo z suwaka w symulatorze) i oddaje jasność w procentach.
// Domyślnie wyłączona (Settings::autoBrightness). Wartości krzywej to punkt startowy do dostrojenia
// na sprzęcie, nie pomiary.
#include <cstdint>

#include "framebuffer.h"
#include "settings.h"

namespace tablica {

// Wynik dla reszty rdzenia: valid = false oznacza "użyj planu doby" (wyłączone, brak czujnika, stary odczyt).
struct AutoLight {
  bool valid = false;
  double percent = 0;  // jasność 0-100 przed jasnością ręczną z pilota i ogranicznikiem prądu
};

// Starszy niż tyle odczyt traktujemy jak brak czujnika.
constexpr int64_t kLightStaleMs = 120 * 1000;

// Krzywa: poniżej lightDarkLux jasność minimalna, powyżej lightBrightLux maksymalna, pomiędzy
// interpolacja liniowa względem logarytmu luksów (oko widzi światło logarytmicznie).
double lightTargetPercent(double lux, const Settings& settings);

// Ile luksów z odczytu to światło samych paneli: lightSelfLuxFull przy pełnej jasności i białej ramce.
double estimateSelfLux(const Canvas& frame, double brightnessPercent, const Settings& settings);

// Jasność według Słońca: brightnessNight przy Słońcu poniżej sunNightAltitude, brightnessDay powyżej
// sunDayAltitude, pomiędzy liniowo względem wysokości Słońca (bez skoków). Bez wygaszenia na brzegach planu.
double sunBrightnessPercent(int64_t utcMs, const Settings& settings);

class LightController {
 public:
  void reset();
  // Wołać po każdym odczycie (ok. raz na sekundę). lux < 0 albo NaN: brak odczytu (nic się nie zmienia).
  void update(int64_t nowMs, double lux, double selfLux, const Settings& settings);
  AutoLight state(int64_t nowMs, const Settings& settings) const;
  double ambientLux() const;  // wygładzone światło otoczenia po odjęciu światła paneli

 private:
  bool have_ = false;
  bool moving_ = false;
  double filteredLog_ = 0;  // log10(1 + lux)
  double percent_ = 0;
  int64_t lastMs_ = 0;
};

}  // namespace tablica
