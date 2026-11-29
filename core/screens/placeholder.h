#pragma once
// Ekrany zastępcze do czasu Etapu 3: nazwa, zegar i postęp odcinka planu.
#include <cstdint>

#include "../framebuffer.h"
#include "../scheduler.h"

namespace tablica {

void drawPlaceholder(Canvas& frame, Screen screen, int64_t nowMs, int64_t screenMs, const Schedule& schedule);

}  // namespace tablica
