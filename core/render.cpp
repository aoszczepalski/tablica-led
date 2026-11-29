#include "render.h"

#include "screens/placeholder.h"
#include "screens/test_card.h"

namespace tablica {

void renderScreen(Canvas& frame, Screen screen, int64_t nowMs, int64_t screenMs, const Settings& settings) {
  frame.clear();
  if (screen == Screen::kTest) {
    drawTestCard(frame);
  } else {
    drawPlaceholder(frame, screen, nowMs, screenMs, settings.schedule);
  }
}

}  // namespace tablica
