#pragma once
// Ekrany stanu tablicy i wzory programu testowego paneli. Rysowane tymi samymi czcionkami co reszta.
#include <string_view>

#include "framebuffer.h"
#include "uklad_paneli.h"

namespace tablica {
namespace fw {

// Krótki komunikat: tytuł dużą czcionką i do czterech wierszy małą. Napisy wielkimi literami bez
// polskich znaków.
void drawMessage(Canvas& frame, std::string_view title, std::string_view line1 = {}, std::string_view line2 = {},
                 std::string_view line3 = {}, std::string_view line4 = {});

// Tryb ustawień: jaką sieć i hasło wybrać w telefonie.
void drawSetupScreen(Canvas& frame, std::string_view network, std::string_view password, std::string_view address);

// Strony programu testowego. Numery paneli rysowane są wprost w buforze łańcucha 256x32.
void drawSegmentNumbers(Canvas& chain);
void drawLayoutCheck(Canvas& frame, int preset);
void drawColorCheck(Canvas& frame, int colorOrder);
void drawDriverPage(Canvas& frame, std::string_view driver);
void drawCalibrationBlack(Canvas& frame);
void drawCalibrationGray(Canvas& frame);

}  // namespace fw
}  // namespace tablica
