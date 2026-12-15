#include "render.h"

#include "civil_time.h"
#include "screens/day_screen.h"
#include "screens/f8_screen.h"
#include "screens/calendar_screen.h"
#include "screens/heat_screen.h"
#include "screens/mandelbrot_screen.h"
#include "screens/map_screen.h"
#include "screens/sky_screen.h"
#include "screens/solar_screen.h"
#include "screens/spolki_screen.h"
#include "screens/test_card.h"
#include "screens/text_screen.h"
#include "screens/xmas_screen.h"
#include "strip_motion.h"

namespace tablica {

void renderScreen(Canvas& frame, Screen screen, int64_t nowMs, int64_t screenMs, const BoardData& data,
                  const Settings& settings, RenderCache* cache) {
  frame.clear();
  switch (screen) {
    case Screen::kDay: {
      DayOptions options;
      options.changePalette = settings.changePalette;
      options.pinnedCountry = settings.pinnedCountry;
      options.tickerPaused = settings.tickerPaused;
      options.tickerSpeed = settings.tickerSpeed;
      options.custom = &settings.custom;
      options.textOnStrip = settings.textOnStrip;
      drawDayScreen(frame, nowMs, screenMs, data, options);
      break;
    }
    case Screen::kMap: {
      const Sgp4Track track(data.iss);
      const int64_t age = nowMs - data.iss.epochMs();
      const bool fresh = data.mock || (age > -kTleMaxAgeDays * kDayMs && age < kTleMaxAgeDays * kDayMs);
      drawMapScreen(frame, nowMs, screenMs, data.iss.valid() && fresh ? &track : nullptr, cache);
      break;
    }
    case Screen::kSky: drawSkyScreen(frame, nowMs, data, settings, cache); break;
    case Screen::kSolar: drawSolarScreen(frame, nowMs, data, settings, cache); break;
    case Screen::kTest: drawTestCard(frame); break;
    case Screen::kWarsaw: {
      F8Layers* layers = cache != nullptr ? cache->f8 : nullptr;
      if (layers == nullptr) {
        static F8Layers* const own = createF8Layers(nullptr);
        layers = own;
      }
      if (layers == nullptr) break;
      F8Scene scene;
      scene.clockMs = nowMs;
      scene.animMs = screenMs;
      scene.part = f8DayPart(nowMs);
      scene.weather = &data.weather;
      scene.denied = data.accessDenied;
      if (settings.homeShown) scene.home = f8HomeAt(settings.homeLatitude, settings.homeLongitude);
      scene.traffic = cache != nullptr ? cache->f8View : nullptr;
      drawF8(frame, scene, *layers);
      break;
    }
    case Screen::kHeat: drawHeatScreen(frame, nowMs, screenMs, data, settings); break;
    case Screen::kWig20: drawWig20Screen(frame, nowMs, screenMs, data); break;
    case Screen::kMag7: drawMag7Screen(frame, nowMs, screenMs, data); break;
    case Screen::kCalendar: drawCalendarScreen(frame, nowMs, screenMs, data, settings); break;
    case Screen::kDrawing:
      if (data.drawingPixels != nullptr) {
        Canvas view(const_cast<Rgb*>(data.drawingPixels), kWidth, kHeight);
        frame.copy(view);
      }
      break;
    case Screen::kText: drawTextScreen(frame, nowMs, screenMs, settings.custom, settings.viewEndMs); break;
    case Screen::kMandelbrot: {
      MandelbrotLayers* layers = cache != nullptr ? cache->mandelbrot : nullptr;
      if (layers == nullptr) {
        static MandelbrotLayers* const own = createMandelbrotLayers(nullptr);
        layers = own;
      }
      if (layers != nullptr) drawMandelbrotScreen(frame, nowMs, screenMs, settings, *layers);
      break;
    }
    case Screen::kXmas: {
      // Z pamięcią tablicy niebo powstaje po kawałku; bez niej (symulator, testy) od razu w całości.
      XmasLayers* layers = cache != nullptr ? cache->xmas : nullptr;
      const bool incremental = layers != nullptr;
      if (layers == nullptr) {
        static XmasLayers* const own = createXmasLayers(nullptr);
        layers = own;
      }
      if (layers != nullptr) drawXmasScreen(frame, nowMs, screenMs, data, settings, *layers, incremental);
      break;
    }
  }
}

bool prewarmCaches(const Settings& settings, const BoardData& data, int64_t nowMs, RenderCache* cache) {
  if (cache == nullptr) return false;
  const LocalTime t = toWarsaw(nowMs);
  if (isHolidaySeason(t.month, t.day) && cache->xmas != nullptr) return prewarmXmas(*cache->xmas, nowMs, data, settings, 1);
  return prewarmMap(*cache, nowMs, 1);
}

int64_t frameWaitMs(Screen screen, const Settings& settings, int64_t screenMs) {
  switch (screen) {
    case Screen::kDay:
      if (!settings.tickerPaused && settings.tickerSpeed == 1) return stripStepWaitMs(screenMs, kTickerSpeed);
      return 33;
    case Screen::kWig20:
    case Screen::kMag7: return stripStepWaitMs(screenMs, kSpolkiTickerSpeed);
    case Screen::kXmas:
    case Screen::kMandelbrot: return 50;
    default: return 100;
  }
}

}  // namespace tablica