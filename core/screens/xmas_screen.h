#pragma once
// Ekran świąteczny F5 (makieta F5_Swieta, zrodla_js/xmas.js).
#include <cstdint>

#include "../data_model.h"
#include "../framebuffer.h"

namespace tablica {

// Cała animacja zależy od chwili nowMs (jak w makiecie), rysować co 50 ms.
// Z danych potrzebuje tylko obecnej pogody; bez niej prawy górny róg zostaje pusty.
void drawXmasScreen(Canvas& frame, int64_t nowMs, const BoardData& data);

}  // namespace tablica
