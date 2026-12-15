#include "strip_motion.h"

#include <cmath>

namespace tablica {
namespace {

int64_t floorMod(int64_t value, int64_t length) { return ((value % length) + length) % length; }

}  // namespace

void StripMotion::tick(int64_t nowMs, bool paused, int speedMode) {
  const bool restart = lastMs_ < 0 || nowMs < lastMs_;
  const int64_t dt = restart ? 0 : nowMs - lastMs_;
  lastMs_ = nowMs;
  if (restart) shift_ = 0;
  // Przerwa w rysowaniu (inny ekran, nowy pokaz, kolejny test) konczy ciaglosc: pasek wraca do wzoru bez przesuniecia.
  if (dt > 2000) shift_ = 0;
  if (restart || dt > 2000) continuous_ = false;
  const double base = dt > 2000 ? 0 : static_cast<double>(dt) * speed_ / 1000.0;  // diody przy tempie 1x
  if (paused) shift_ -= base;
  else if (speedMode == 0) shift_ -= base / 2;
  else if (speedMode == 2) shift_ += base;
}

int StripMotion::place(int64_t screenMs, int length) {
  if (length <= 2) {
    continuous_ = false;
    prevScreenMs_ = -1;
    return -1;
  }
  const int64_t elapsed = screenMs > 0 ? screenMs : 0;
  if (prevScreenMs_ < 0 || elapsed < prevScreenMs_ || elapsed - prevScreenMs_ > 2000) continuous_ = false;
  prevScreenMs_ = elapsed;
  // Faza bez modulo: ile diod pasek przeszedl od poczatku ekranu, z przesunieciem za pauze i zmiany tempa.
  const int64_t phase = elapsed * speed_ / 1000 + static_cast<int64_t>(std::floor(shift_));
  offset_ = static_cast<int>(floorMod(continuous_ ? offset_ + (phase - prevPhase_) : phase, length));
  prevPhase_ = phase;
  length_ = length;
  continuous_ = true;
  return offset_;
}

int64_t stripStepWaitMs(int64_t screenMs, int speed) {
  if (speed <= 0) return 1;
  const int64_t elapsed = screenMs > 0 ? screenMs : 0;
  const int64_t next = elapsed * speed / 1000 + 1;                 // numer nastepnej diody
  const int64_t at = (next * 1000 + speed - 1) / speed;            // najmniejszy czas ms, od ktorego wzor daje `next`
  const int64_t wait = at - elapsed;
  return wait < 1 ? 1 : wait;
}

}  // namespace tablica
