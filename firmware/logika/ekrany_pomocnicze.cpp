#include "ekrany_pomocnicze.h"

#include <string>

#include "fonts/fonts_gen.h"
#include "power_estimate.h"
#include "text.h"

namespace tablica {
namespace fw {

void drawMessage(Canvas& frame, std::string_view title, std::string_view line1, std::string_view line2,
                 std::string_view line3, std::string_view line4) {
  frame.clear();
  drawText(frame, 2, 2, title, kF5, color::kBlue);
  frame.rect(0, 11, kWidth, 1, color::kSep);
  const std::string_view lines[4] = {line1, line2, line3, line4};
  for (int i = 0; i < 4; ++i) {
    if (!lines[i].empty()) drawText(frame, 2, 15 + i * 9, lines[i], kF3, color::kWhite);
  }
}

void drawSetupScreen(Canvas& frame, std::string_view network, std::string_view password, std::string_view address) {
  frame.clear();
  drawText(frame, 2, 0, "USTAWIENIA", kF5, color::kBlue);
  drawText(frame, 2, 9, "SIEC WIFI W TELEFONIE", kF3, color::kGray);
  drawText(frame, 2, 15, network, kF5, color::kWhite);
  drawText(frame, 2, 24, "HASLO", kF3, color::kGray);
  drawText(frame, 2, 30, password, kF5, color::kAmber);
  drawText(frame, 2, 40, "POTEM STRONA", kF3, color::kGray);
  drawText(frame, 2, 46, address, kF5, color::kWhite);
  drawText(frame, 2, 57, "BOOT: WYJSCIE", kF3, color::kGray);
}

void drawSegmentNumbers(Canvas& chain) {
  chain.clear();
  const Rgb frames[kPanels] = {color::kRed, color::kGreen, color::kBlue, color::kYellow};
  for (int k = 0; k < kPanels; ++k) {
    const int x = k * kPanelWidth;
    chain.rect(x, 0, kPanelWidth, 1, frames[k]);
    chain.rect(x, kPanelHeight - 1, kPanelWidth, 1, frames[k]);
    chain.rect(x, 0, 1, kPanelHeight, frames[k]);
    chain.rect(x + kPanelWidth - 1, 0, 1, kPanelHeight, frames[k]);
    const char digit[2] = {static_cast<char>('1' + k), 0};
    drawText(chain, x + 8, 6, digit, kF5, color::kWhite, 3);
    // Strzałka w górę i podpis: widać, czy panel nie jest do góry nogami.
    for (int row = 0; row < 5; ++row) chain.rect(x + 44 - row, 8 + row, 2 * row + 1, 1, color::kWhite);
    chain.rect(x + 43, 13, 3, 8, color::kWhite);
    drawText(chain, x + 36, 23, "GORA", kF3, color::kWhite);
  }
}

void drawLayoutCheck(Canvas& frame, int preset) {
  frame.clear();
  frame.rect(0, 0, kWidth, 1, color::kWhite);
  frame.rect(0, kHeight - 1, kWidth, 1, color::kWhite);
  frame.rect(0, 0, 1, kHeight, color::kWhite);
  frame.rect(kWidth - 1, 0, 1, kHeight, color::kWhite);
  // Linie przez środek: na dobrze ułożonej tablicy są ciągłe.
  for (int x = 4; x < kWidth - 4; x += 2) frame.set(x, kHeight / 2 - 1 + (x / 2) % 2, color::kGray);
  drawText(frame, 3, 3, "LG", kF5, color::kRed);
  drawTextRight(frame, kWidth - 4, 3, "PG", kF5, color::kGreen);
  drawText(frame, 3, kHeight - 10, "LD", kF5, color::kBlue);
  drawTextRight(frame, kWidth - 4, kHeight - 10, "PD", kF5, color::kYellow);
  const std::string label = preset < 0 ? std::string("UKLAD WLASNY") : "UKLAD " + std::to_string(preset + 1);
  drawTextCentered(frame, kWidth / 2.0, 16, label, kF5, color::kWhite);
  // Skosy: ciągłość między rzędami i kolumnami.
  for (int i = 0; i < 20; ++i) {
    frame.set(54 + i, 26 + i, color::kAmber);
    frame.set(73 - i, 26 + i, color::kAmber);
  }
}

void drawColorCheck(Canvas& frame, int colorOrder) {
  frame.clear();
  const Rgb bars[3] = {rgb(0xff0000), rgb(0x00ff00), rgb(0x0000ff)};
  const char* const names[3] = {"CZERWONY", "ZIELONY", "NIEBIESKI"};
  for (int i = 0; i < 3; ++i) {
    frame.rect(2, 2 + i * 17, 56, 13, bars[i]);
    drawText(frame, 62, 6 + i * 17, names[i], kF5, color::kWhite);
  }
  drawText(frame, 2, 56, std::string("KOLEJNOSC ") + colorOrderName(colorOrder), kF3, color::kGray);
}

void drawDriverPage(Canvas& frame, std::string_view driver) {
  drawMessage(frame, "STEROWNIK", driver, "PRZYTRZYMAJ BOOT:", "NASTEPNY WARIANT");
  // Kratka pokazuje błędy: przesunięte, powielone albo migające kolumny.
  for (int x = 0; x < kWidth; ++x) {
    for (int y = 48; y < kHeight; ++y) {
      if (((x / 4) + (y / 4)) % 2 == 0) frame.set(x, y, color::kGray);
    }
  }
}

void drawCalibrationBlack(Canvas& frame) {
  frame.clear();
  frame.set(0, 0, rgb(0x303030));  // jedna ciemna dioda: wiadomo, że program działa
}

void drawCalibrationGray(Canvas& frame) {
  const auto v = static_cast<uint8_t>(kCalibrationGray);
  frame.clear({v, v, v});
}

}  // namespace fw
}  // namespace tablica
