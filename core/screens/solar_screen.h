#pragma once
// Układ Słoneczny (makieta F4, zrodla_js/uklad.js).
#include <cstdint>

#include "../data_model.h"
#include "../framebuffer.h"
#include "../render_cache.h"
#include "../settings.h"

namespace tablica {

// Po ilu dniach od pomiaru z JPL wracamy do modelu z makiety.
constexpr int kVoyagerFixMaxDays = 7;

// Odległość Voyagera 1 od Ziemi w km: z danych (liniowo), a gdy ich brak albo są stare, z modelu.
double voyagerDistanceKm(const BoardData& data, int64_t nowMs);

// Planety na 21:00 UTC wieczoru, do którego należy nowMs; licznik Voyagera co sekundę.
void drawSolarScreen(Canvas& frame, int64_t nowMs, const BoardData& data, const Settings& settings,
                     RenderCache* cache = nullptr);

}  // namespace tablica
