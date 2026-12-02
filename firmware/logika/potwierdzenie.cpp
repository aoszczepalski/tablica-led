#include "potwierdzenie.h"

namespace tablica {
namespace fw {

bool readyToConfirm(const ConfirmInputs& in) {
  return in.uptimeMs >= kConfirmAfterMs && in.panelsStarted && in.frames >= kConfirmMinFrames && in.wifiAnswered;
}

int secondsToConfirm(int64_t uptimeMs) {
  const int64_t left = kConfirmAfterMs - uptimeMs;
  return left > 0 ? static_cast<int>((left + 999) / 1000) : 0;
}

}  // namespace fw
}  // namespace tablica
