#pragma once
// Ekrany WIG20 i MAG 7 (makiety zaakceptowane 5.12.2026: docs/14_spolki_makiety.md, tools/podglad/makieta_spolki.js).
// Dane z osobnego pliku spolki.json (core/spolki_data.h). Tylko z wyboru w pilocie, poza planem doby.
#include <cstdint>

#include "../data_model.h"
#include "../framebuffer.h"
#include "../strip_motion.h"

namespace tablica {

// Prędkość paska na dole w diodach na sekundę (makieta: obieg WIG20 ok. 3 min).
constexpr int kSpolkiTickerSpeed = 22;

// Miejsce ikony braku WiFi: wolny odcinek nagłówka między czasem kursów a zegarem.
constexpr int kSpolkiWifiX = 84, kSpolkiWifiY = 1;

void drawWig20Screen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data);
void drawMag7Screen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data);

// Ruch paska z ostatniej klatki (testy): mag7 = false WIG20, true MAG 7.
const StripMotion& spolkiStrip(bool mag7);

}  // namespace tablica
