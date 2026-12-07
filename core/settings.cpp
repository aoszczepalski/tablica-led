#include "settings.h"

#include "screen_choice.h"
#include "user_plan.h"

namespace tablica {
namespace {
int clampInt(int v, int low, int high) { return v < low ? low : (v > high ? high : v); }
}  // namespace

Settings sanitized(const Settings& in) {
  Settings s = in;
  const Schedule defaults;
  Schedule& p = s.schedule;
  p.dayStartMin = clampInt(p.dayStartMin, 0, 1439);
  p.nightStartMin = clampInt(p.nightStartMin, 0, 1439);
  // Dzień musi się kończyć po rozpoczęciu (noc przechodzi przez północ).
  if (p.dayStartMin >= p.nightStartMin) {
    p.dayStartMin = defaults.dayStartMin;
    p.nightStartMin = defaults.nightStartMin;
  }
  p.mapEveryMin = clampInt(p.mapEveryMin, 0, 720);
  p.mapDayMin = clampInt(p.mapDayMin, 0, p.mapEveryMin > 0 ? p.mapEveryMin - 1 : 0);
  p.skyIntroMin = clampInt(p.skyIntroMin, 0, 600);
  p.solarMin = clampInt(p.solarMin, 0, 240);
  p.mapNightMin = clampInt(p.mapNightMin, 0, 240);
  p.skyMin = clampInt(p.skyMin, 0, 240);
  if (!planValid(p.plan)) p.plan = UserPlan();  // plan własny z niedozwolonym ekranem albo złymi granicami: plan domyślny
  // Napis i odliczania niepoprawne (znaki, długość, kolor, data): jak brak.
  if (!customTextValid(s.custom.text)) s.custom.text = CustomText();
  for (Countdown& countdown : s.custom.countdowns) {
    if (!countdownValid(countdown)) countdown = Countdown();
  }
  s.brightnessDay = clampInt(s.brightnessDay, 0, 100);
  s.brightnessNight = clampInt(s.brightnessNight, 0, 100);
  s.colorBits = clampInt(s.colorBits, 1, 8);
  s.fadeMs = clampInt(s.fadeMs, 0, 5000);
  s.mandelbrotPalette = clampInt(s.mandelbrotPalette, 0, 2);
  s.heatBoard = clampInt(s.heatBoard, -1, 3);
  s.calendarView = clampInt(s.calendarView, 0, 2);
  s.changePalette = clampInt(s.changePalette, 0, 1);
  s.pinnedCountry = s.pinnedCountry < 0 || s.pinnedCountry >= 36 ? -1 : s.pinnedCountry;
  s.tickerSpeed = clampInt(s.tickerSpeed, 0, 2);
  // Wybór ekranu: tylko para z tabeli i nie grupa NOTOWANIA (to brak wyboru), inaczej brak wyboru.
  {
    const int choice = choiceIndex(s.pinnedGroup, s.pinnedView);
    if (!choicePersistable(choice)) s.pinnedGroup = s.pinnedView = -1;
  }
  if (!(s.homeLatitude >= -89 && s.homeLatitude <= 89 && s.homeLongitude >= -180 && s.homeLongitude <= 180)) {
    s.homeShown = false;
    s.homeLatitude = s.homeLongitude = 0;
  }
  const Settings base;
  // Od 1 A (spoczynek to 0,8 A) do 5 A (bezpiecznik).
  if (!(s.powerLimitAmps >= 1 && s.powerLimitAmps <= 5)) s.powerLimitAmps = base.powerLimitAmps;
  const PowerModel plain;
  if (!(s.power.idleAmps >= 0.4 && s.power.idleAmps <= 1.6)) s.power.idleAmps = plain.idleAmps;
  if (!(s.power.fullWhiteAmps >= 8 && s.power.fullWhiteAmps <= 24)) s.power.fullWhiteAmps = plain.fullWhiteAmps;
  if (!(s.lightDarkLux >= 0.1 && s.lightDarkLux <= 10000)) s.lightDarkLux = base.lightDarkLux;
  if (!(s.lightBrightLux > s.lightDarkLux && s.lightBrightLux <= 100000)) {
    s.lightDarkLux = base.lightDarkLux;
    s.lightBrightLux = base.lightBrightLux;
  }
  s.lightMinPercent = clampInt(s.lightMinPercent, 0, 100);
  s.lightMaxPercent = clampInt(s.lightMaxPercent, s.lightMinPercent, 100);
  if (!(s.lightSmoothSec >= 1 && s.lightSmoothSec <= 600)) s.lightSmoothSec = base.lightSmoothSec;
  if (!(s.lightHysteresis >= 0 && s.lightHysteresis <= 50)) s.lightHysteresis = base.lightHysteresis;
  if (!(s.lightSlewPerSec >= 0.1 && s.lightSlewPerSec <= 100)) s.lightSlewPerSec = base.lightSlewPerSec;
  if (!(s.lightSelfLuxFull >= 0 && s.lightSelfLuxFull <= 100000)) s.lightSelfLuxFull = 0;
  if (!(s.sunDayAltitude >= -17 && s.sunDayAltitude <= 40)) s.sunDayAltitude = base.sunDayAltitude;
  if (!(s.sunNightAltitude >= -18 && s.sunNightAltitude < s.sunDayAltitude)) {
    s.sunDayAltitude = base.sunDayAltitude;
    s.sunNightAltitude = base.sunNightAltitude;
  }
  if (!(s.latitude >= -89 && s.latitude <= 89)) s.latitude = base.latitude;
  if (!(s.longitude >= -180 && s.longitude <= 180)) s.longitude = base.longitude;
  return s;
}

}  // namespace tablica
