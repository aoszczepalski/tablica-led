#include "settings.h"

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
  s.brightnessDay = clampInt(s.brightnessDay, 0, 100);
  s.brightnessNight = clampInt(s.brightnessNight, 0, 100);
  s.colorBits = clampInt(s.colorBits, 1, 8);
  s.fadeMs = clampInt(s.fadeMs, 0, 5000);
  s.mandelbrotPalette = clampInt(s.mandelbrotPalette, 0, 2);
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
  if (!(s.latitude >= -89 && s.latitude <= 89)) s.latitude = base.latitude;
  if (!(s.longitude >= -180 && s.longitude <= 180)) s.longitude = base.longitude;
  return s;
}

}  // namespace tablica
