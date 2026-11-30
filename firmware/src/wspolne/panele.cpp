#include "panele.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

using tablica::Canvas;
using tablica::Rgb;
namespace fw = tablica::fw;

namespace {
// Nakładka Seengreat Adapter (E) w wersji V2.x (docs/02_sprzet.md). E niepotrzebne dla skanu 1/16.
//                                  R1  G1 B1  R2  G2 B2  A  B   C  D   E   LAT OE CLK
const HUB75_I2S_CFG::i2s_pins kPins = {18, 8, 17, 16, 1, 15, 7, 48, 6, 47, -1, 21, 4, 5};

uint8_t brightness8(double percent) {
  if (!(percent > 0)) return 0;
  const int v = static_cast<int>(percent * 255.0 / 100.0);  // w dół: nigdy powyżej limitu
  return static_cast<uint8_t>(v < 1 ? 1 : v > 255 ? 255 : v);
}
}  // namespace

bool Panels::begin(int variant) {
  HUB75_I2S_CFG config(fw::kPanelWidth, fw::kPanelHeight, fw::kPanels, kPins);
  config.driver = variant < 2 ? HUB75_I2S_CFG::FM6126A
                  : variant < 4 ? HUB75_I2S_CFG::SHIFTREG : HUB75_I2S_CFG::ICN2038S;
  config.i2sspeed = (variant == 0 || variant == 2) ? HUB75_I2S_CFG::HZ_16M : HUB75_I2S_CFG::HZ_10M;
  config.clkphase = false;
  config.double_buff = true;
  config.min_refresh_rate = 120;
  delay(500);  // bez tej przerwy po włączeniu zasilania panele pokazują śmieci
  // Bufory obrazu muszą leżeć w pamięci wewnętrznej. Gdy 8 bitów na kolor się nie mieści, 6 wystarczy.
  for (const int bits : {8, 6}) {
    config.setPixelColorDepthBits(static_cast<uint8_t>(bits));
    panel_ = new MatrixPanel_I2S_DMA(config);
    if (panel_->begin()) break;
    delete panel_;
    panel_ = nullptr;
  }
  if (panel_ == nullptr) return false;
  panel_->setBrightness8(0);
  brightness_ = 0;
  panel_->clearScreen();
  panel_->flipDMABuffer();
  panel_->clearScreen();
  Serial.printf("panele: %d bitow na kolor, wolna pamiec wewnetrzna %u B\n", colorBits(),
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
  return true;
}

int Panels::colorBits() const { return panel_ != nullptr ? panel_->getCfg().getPixelColorDepthBits() : 8; }

// Zmiana jasności działa od razu na obie klatki, więc przyciemniamy przed zamianą buforów,
// a rozjaśniamy po niej: prąd nigdy nie przekracza policzonego dla widocznej klatki.
void Panels::present(double brightness, bool before) {
  const int target = brightness8(brightness);
  if (before ? target < brightness_ : target > brightness_) {
    panel_->setBrightness8(static_cast<uint8_t>(target));
    brightness_ = target;
  }
}

void Panels::show(const Canvas& frame, const fw::PanelLayout& layout, int colorOrder, double brightness) {
  if (panel_ == nullptr) return;
  present(brightness, true);
  for (int y = 0; y < tablica::kHeight; ++y) {
    for (int x = 0; x < tablica::kWidth; ++x) {
      const Rgb c = fw::reorder(frame.get(x, y), colorOrder);
      const fw::ChainPos p = fw::chainPosition(layout, x, y);
      panel_->drawPixelRGB888(static_cast<int16_t>(p.x), static_cast<int16_t>(p.y), c.r, c.g, c.b);
    }
  }
  panel_->flipDMABuffer();
  present(brightness, false);
}

void Panels::showChain(const Canvas& chain, int colorOrder, double brightness) {
  if (panel_ == nullptr) return;
  present(brightness, true);
  for (int y = 0; y < fw::kPanelHeight; ++y) {
    for (int x = 0; x < fw::kChainWidth; ++x) {
      const Rgb c = fw::reorder(chain.get(x, y), colorOrder);
      panel_->drawPixelRGB888(static_cast<int16_t>(x), static_cast<int16_t>(y), c.r, c.g, c.b);
    }
  }
  panel_->flipDMABuffer();
  present(brightness, false);
}
