// Ogranicznik prądu na każdym ekranie, także na heat mapach i pełnej bieli (audyt firmware, docs/audyt/C_firmware.md).
// Klatka po ograniczniku nigdy nie przekracza limitu faktycznego (min z ustawień i sufitu 4,0 A), dla 6 i 8 bitów,
// dla modelu domyślnego i skalibrowanego watomierzem (5,15 W czarny, 11,4 W szary z docs/02_sprzet.md).
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "framebuffer.h"
#include "heat_data.h"
#include "power_estimate.h"
#include "render.h"
#include "testing.h"

using namespace tablica;

namespace {

void checkFrame(const FrameBuffer& frame, const PowerModel& model) {
  for (const int bits : {6, 8}) {
    for (const double setting : {3.5, 4.0, 5.0}) {
      const double limit = effectiveLimitAmps(setting);
      const double shown = limitedBrightness(frame, bits, 100, setting, model);
      CHECK(shown >= 0 && shown <= 100);
      CHECK(estimateAmps(frame, bits, shown, model) <= limit + 1e-9);
    }
  }
}

}  // namespace

TEST(ogranicznik_pradu_na_kazdym_ekranie_i_heat_mapach) {
  static FrameBuffer frame;
  const PowerModel measured = calibratedPower(5.15, 11.4, 6);
  const PowerModel models[] = {PowerModel{}, measured};
  const int64_t now = fromWarsaw(2026, 12, 5, 9, 41);
  const Settings settings;

  BoardData data;
  {
    std::ifstream in("mock/dane.json", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!text.empty()) parseBoardData(text, data);
  }
  HeatBoards boards;
  {
    std::ifstream in("mock/heatmapy.json", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!text.empty() && parseHeatBoards(text, boards) == ParseStatus::kOk) data.heat = &boards;
  }

  for (const PowerModel& model : models) {
    for (int s = 0; s < kScreenCount; ++s) {
      renderScreen(frame, static_cast<Screen>(s), now, 3000, data, settings);
      checkFrame(frame, model);
    }
    for (int board = 0; board < 4; ++board) {  // plansze heat map po kolei
      Settings s = settings;
      s.heatBoard = board;
      renderScreen(frame, Screen::kHeat, now + 7000, 0, data, s);
      checkFrame(frame, model);
    }
    frame.rect(0, 0, 128, 64, rgb(0xffffff));  // pełna biel
    checkFrame(frame, model);
    // Pełna biel na pełnej jasności musi zostać przyciemniona poniżej 25%: to ona jest najgorszym przypadkiem.
    CHECK(limitedBrightness(frame, 6, 100, 3.5, model) < 25);
  }
}
