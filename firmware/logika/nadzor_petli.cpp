#include "nadzor_petli.h"

namespace tablica {
namespace fw {

bool LoopWatchdog::stalled(uint32_t beats, uint32_t nowMs) {
  if (beats == 0) return false;
  if (!armed_ || beats != lastBeats_) {
    armed_ = true;
    lastBeats_ = beats;
    changedMs_ = nowMs;
    return false;
  }
  return nowMs - changedMs_ >= kLoopStallMs;
}

std::string loopStallLogText(uint32_t stalledSeconds, bool rolledBack) {
  std::string text = "restart nadzoru: petla rysowania stala " + std::to_string(stalledSeconds) + " s";
  if (rolledBack) text += "; wersja nie byla potwierdzona, bootloader wrocil do poprzedniej";
  return text;
}

}  // namespace fw
}  // namespace tablica
