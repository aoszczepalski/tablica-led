#include "render.h"

#include "civil_time.h"
#include "screens/day_screen.h"
#include "screens/map_screen.h"
#include "screens/sky_screen.h"
#include "screens/solar_screen.h"
#include "screens/test_card.h"
#include "screens/xmas_screen.h"

namespace tablica {

void renderScreen(Canvas& frame, Screen screen, int64_t nowMs, int64_t screenMs, const BoardData& data,
                  const Settings& settings, RenderCache* cache) {
  frame.clear();
  switch (screen) {
    case Screen::kDay: drawDayScreen(frame, nowMs, screenMs, data); break;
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
    case Screen::kXmas: drawXmasScreen(frame, nowMs, data); break;
  }
}

}  // namespace tablica
