#pragma once
// Księżyc i niebo (makieta F3, zrodla_js/niebo.js).
#include <cstdint>

#include "../data_model.h"
#include "../framebuffer.h"
#include "../render_cache.h"
#include "../settings.h"

namespace tablica {

// Obraz zmienia się najwyżej raz na minutę. Po północy obowiązuje noc z poprzedniego wieczoru.
void drawSkyScreen(Canvas& frame, int64_t nowMs, const BoardData& data, const Settings& settings,
                   RenderCache* cache = nullptr);

// 18:00 czasu warszawskiego wieczoru, do którego należy chwila nowMs (do południa: poprzedniego dnia).
int64_t eveningOf(int64_t nowMs);

}  // namespace tablica
