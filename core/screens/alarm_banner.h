#pragma once
// Baner alarmu ceny zamiast paska Notowań (C6, układ z makiety: tools/podglad/c5_c6_render.cpp). Nie miga; kilka
// alarmów zmienia się co kAlarmRotateMs z licznikiem. Kierunek podaje kształt trójkąta, nie sam kolor.
#include <cstdint>

#include "../alarms.h"
#include "../framebuffer.h"

namespace tablica {

constexpr int64_t kAlarmRotateMs = 3000;

// Wiersze 53-63. Pusta lista: nic nie rysuje.
void drawAlarmBanner(Canvas& frame, int64_t screenMs, const AlarmBanners& banners);

}  // namespace tablica
