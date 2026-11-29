#pragma once
// Jedno wejście do rysowania dla tablicy i symulatora. Czas i dane wchodzą parametrami.
#include <cstdint>

#include "data_model.h"
#include "framebuffer.h"
#include "scheduler.h"
#include "settings.h"

namespace tablica {

// Po ilu dniach od epoki orbity ISS przestajemy ją pokazywać.
constexpr int kTleMaxAgeDays = 3;

// nowMs: chwila UTC pokazywana na ekranie. screenMs: ile milisekund ekran jest już widoczny
// (zegar animacji, w symulatorze biegnie w prawdziwym tempie także przy przyspieszonym czasie).
// data: ostatnio wczytany dane.json; przed pierwszym pobraniem puste BoardData.
void renderScreen(Canvas& frame, Screen screen, int64_t nowMs, int64_t screenMs, const BoardData& data,
                  const Settings& settings);

}  // namespace tablica
