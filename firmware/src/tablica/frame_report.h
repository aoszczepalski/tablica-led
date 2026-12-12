#pragma once
// Po narysowaniu klatki: stan dla strony pilota (raz na sekundę) i pomiary klatki (Diagnostyka).
#include "app_state.h"

namespace tablica {
namespace app {

struct FrameReport {
  const Settings& settings;
  const Settings& drawing;
  const Remote& remote;
  const Shown& shown;
  const AutoLight& autoLight;
  const ChoiceAvailability& choiceAvail;
  Screen screen;
  int64_t now;
  double brightness, requestedBrightness, lux;
  uint32_t planVersion;
};

struct FrameTiming {
  uint32_t spent, started, startedUs;
  uint32_t phaseLockUs, phaseRenderUs, phaseRenderEndUs, showStartUs, phaseShowEndUs;
};

void reportStatus(const FrameReport& in);
void recordFrame(const FrameTiming& in, Screen screen, double brightness);

}  // namespace app
}  // namespace tablica
