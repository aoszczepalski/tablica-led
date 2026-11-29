#pragma once
// Jedno wejście do rysowania dla tablicy i symulatora. Czas wchodzi parametrami.
#include <cstdint>

#include "framebuffer.h"
#include "scheduler.h"
#include "settings.h"

namespace tablica {

// nowMs: chwila UTC pokazywana na ekranie. screenMs: ile milisekund ekran jest już widoczny
// (zegar animacji, w symulatorze biegnie w prawdziwym tempie także przy przyspieszonym czasie).
// Dane z dane.json dojdą jako kolejny parametr w Etapie 3.
void renderScreen(Canvas& frame, Screen screen, int64_t nowMs, int64_t screenMs, const Settings& settings);

}  // namespace tablica
