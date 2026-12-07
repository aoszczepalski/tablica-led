#pragma once
// Ekran NAPIS I ODLICZANIE (C5) i elementy paska Notowań: napis zamiast paska i odliczania jako pozycje paska.
// Układ z zaakceptowanej makiety (tools/podglad/c5_c6_render.cpp, docs/20_c5_napis_odliczanie.md). Bez alokacji na stercie.
#include <cstdint>
#include <string_view>

#include "../custom_content.h"
#include "../framebuffer.h"

namespace tablica {

constexpr int64_t kTextPageMs = 8000;  // każda strona ekranu tyle widać (jedna strona stoi bez zmian)

// Zawinięcie napisu na pełny ekran: F5 w skali 2 (do 3 wierszy, tylko po słowach), a gdy się nie mieści, w skali 1
// (do 5 wierszy, za długie słowo łamane). start i length wskazują fragmenty napisu.
struct TextLayout {
  int scale = 1;
  int lines = 0;
  int start[5] = {};
  int length[5] = {};
};
TextLayout layoutText(std::string_view text);

// screenMs: od kiedy ekran jest widoczny (zmiana stron). returnMs: koniec wyboru na czas (UTC), 0: bez napisu "WRACA ZA".
void drawTextScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const CustomContent& content, int64_t returnMs);

// Napis zamiast paska (wiersze 53-63): krótki stoi wyśrodkowany, dłuższy przewija się od prawej krawędzi z prędkością
// paska (pixelsPerSecond).
void drawStripText(Canvas& frame, int64_t screenMs, const CustomText& text, int pixelsPerSecond);

// Odliczania z włączonym paskiem jako pozycje paska od kolumny x (może być poza ekranem), nazwa w wierszu y.
// Zwraca kolumnę za ostatnią pozycją (x, gdy nie ma żadnej).
int drawStripCountdowns(Canvas& frame, int x, int y, int64_t nowMs, const CustomContent& content);

}  // namespace tablica
