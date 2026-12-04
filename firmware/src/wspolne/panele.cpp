#include "panele.h"

#include <Arduino.h>
#include <cstring>
#include <esp_heap_caps.h>

#include "konfiguracja.h"
#include "panel_model.h"

using tablica::Canvas;
using tablica::Rgb;
namespace fw = tablica::fw;

namespace {
// Nakładka Seengreat Adapter (E) w wersji V2.x (docs/02_sprzet.md). E niepotrzebne dla skanu 1/16.
//                                  R1  G1 B1  R2  G2 B2  A  B   C  D   E   LAT OE CLK
const HUB75_I2S_CFG::i2s_pins kPins = {18, 8, 17, 16, 1, 15, 7, 48, 6, 47, -1, 21, 4, 5};

// Warianty sterownika w kolejności z tablica::fw::driverName. Pierwszy działa na naszym
// panelu (RUL6024, sprawdzone na sprzęcie 2.12.2026), drugi to konfiguracja potwierdzona przez innych
// (zgłoszenie #793 w repozytorium biblioteki). Szczegóły: docs/02_sprzet.md, "Scalaki paneli".
struct DriverSetup {
  HUB75_I2S_CFG::shift_driver driver;
  HUB75_I2S_CFG::clk_speed speed;
  // Liczba taktów z wyłączonym OE na początku i końcu wiersza. 0 = zostaw domyślną z konstruktora
  // biblioteki (4). B1 w nazwie wariantu = 1.
  uint8_t latchBlanking;
};
const DriverSetup kSetups[] = {
    // Sprawdzone na sprzęcie 2.12.2026 (jeden panel, RUL6024): działa od razu, domyślny wariant.
    {HUB75_I2S_CFG::FM6126A, HUB75_I2S_CFG::HZ_16M, 0},    // FM6126A 16 MHZ
    {HUB75_I2S_CFG::SHIFTREG, HUB75_I2S_CFG::HZ_10M, 1},   // SHIFTREG 10 MHZ B1
    {HUB75_I2S_CFG::FM6126A, HUB75_I2S_CFG::HZ_10M, 1},    // FM6126A 10 MHZ B1
    // Jedyny sterownik biblioteki, który trzyma LAT przez 3 ostatnie takty wiersza (pozostałe: 1 takt).
    // Bierze też własną inicjalizację rejestrów DP3246 i clkphase = true, więc to wariant doświadczalny.
    {HUB75_I2S_CFG::DP3246, HUB75_I2S_CFG::HZ_10M, 1},     // LAT 3 TAKTY 10 MHZ
    {HUB75_I2S_CFG::SHIFTREG, HUB75_I2S_CFG::HZ_10M, 0},   // SHIFTREG 10 MHZ
    {HUB75_I2S_CFG::SHIFTREG, HUB75_I2S_CFG::HZ_16M, 0},   // SHIFTREG 16 MHZ
};
static_assert(sizeof(kSetups) / sizeof(kSetups[0]) == tablica::fw::kDriverVariants, "tabela i nazwy wariantow");

uint8_t brightness8(double percent) {
  if (!(percent > 0)) return 0;
  const int v = static_cast<int>(percent * 255.0 / 100.0);  // w dół: nigdy powyżej limitu
  return static_cast<uint8_t>(v < 1 ? 1 : v > 255 ? 255 : v);
}
}  // namespace

bool Panels::begin(int variant, int memoryMode) {
  const fw::PanelMemory memory = fw::panelMemory(memoryMode);
  HUB75_I2S_CFG config(fw::kPanelWidth, fw::kPanelHeight, fw::kPanels, kPins);
  const DriverSetup& setup = kSetups[variant >= 0 && variant < tablica::fw::kDriverVariants ? variant : 0];
  config.driver = setup.driver;
  config.i2sspeed = setup.speed;
  if (setup.latchBlanking != 0) config.latch_blanking = setup.latchBlanking;
  config.clkphase = false;  // sterowniki z własną inicjalizacją (FM6126A, DP3246) ustawiają je same
  config.double_buff = memory.doubleBuffer;  // pojedynczy bufor: rysowanie na wyświetlanym obrazie
  config.min_refresh_rate = 120;
  delay(500);  // bez tej przerwy po włączeniu zasilania panele pokazują śmieci
  // Bufory obrazu muszą leżeć w pamięci wewnętrznej. Gdy 8 bitów na kolor się nie mieści, 6 wystarczy.
  memoryMode_ = memoryMode;
  const uint32_t freeBefore = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  for (const int bits : {memory.bits, 6}) {
    config.setPixelColorDepthBits(static_cast<uint8_t>(bits));
    fellBack_ = bits != memory.bits;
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
  buffers_ = panel_->getCfg().double_buff ? 2 : 1;
  {
    const uint32_t freeAfter = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    dmaBytes_ = freeBefore > freeAfter ? freeBefore - freeAfter : 0;
  }
  for (int i = 0; i < buffers_; ++i) {
    history_[i] = static_cast<tablica::Rgb*>(
        heap_caps_malloc(sizeof(tablica::Rgb) * tablica::kWidth * tablica::kHeight, MALLOC_CAP_SPIRAM));
    historyValid_[i] = false;
  }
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

// Z NO_CIE1931 (env tablica) biblioteka tylko skaluje liniowo, więc gamma CIE i dithering 4x4 są tutaj,
// przed obcięciem do głębi koloru panelu (core/panel_model). Bez tej flagi (program testowy) działa gamma biblioteki.
void Panels::drawPixel(int16_t px, int16_t py, const tablica::Rgb& c, int x, int y, int bits, bool dither) {
#ifdef NO_CIE1931
  panel_->drawPixelRGB888(px, py, tablica::codeToPanelValue(tablica::ditheredCode(c.r, bits, x, y, dither), bits),
                          tablica::codeToPanelValue(tablica::ditheredCode(c.g, bits, x, y, dither), bits),
                          tablica::codeToPanelValue(tablica::ditheredCode(c.b, bits, x, y, dither), bits));
#else
  (void)x;
  (void)y;
  (void)bits;
  (void)dither;
  panel_->drawPixelRGB888(px, py, c.r, c.g, c.b);
#endif
}

void Panels::show(const tablica::Canvas& frame, const tablica::fw::PanelLayout& layout, int colorOrder, double brightness,
                  bool dither) {
  if (panel_ == nullptr) return;
  const uint32_t startUs = micros();
  present(brightness, true);
  const int bits = colorBits();
  // Zmiana układu, kolejności barw, głębi albo ditheringu zmienia wynik dla tych samych diod: zapis całości.
  if (colorOrder != lastOrder_ || bits != lastBits_ || dither != lastDither_ ||
      memcmp(&layout, &lastLayout_, sizeof layout) != 0) {
    historyValid_[0] = historyValid_[1] = false;
    lastOrder_ = colorOrder;
    lastBits_ = bits;
    lastDither_ = dither;
    lastLayout_ = layout;
  }
  tablica::Rgb* hist = history_[writeIndex_];
  const bool useHistory = hist != nullptr && historyValid_[writeIndex_];
  const tablica::Rgb* src = frame.data();
  uint32_t changed = 0;
  for (int y = 0; y < tablica::kHeight; ++y) {
    for (int x = 0; x < tablica::kWidth; ++x) {
      const int i = y * tablica::kWidth + x;
      const tablica::Rgb c = src[i];
      if (useHistory && hist[i].r == c.r && hist[i].g == c.g && hist[i].b == c.b) continue;
      if (hist != nullptr) hist[i] = c;
      ++changed;
      const tablica::Rgb out = fw::reorder(c, colorOrder);
      const fw::ChainPos p = fw::chainPosition(layout, x, y);
      drawPixel(static_cast<int16_t>(p.x), static_cast<int16_t>(p.y), out, x, y, bits, dither);
    }
  }
  if (hist != nullptr) historyValid_[writeIndex_] = true;
  const uint32_t drawnUs = micros();
  panel_->flipDMABuffer();
  writeIndex_ = (writeIndex_ + 1) % buffers_;
  present(brightness, false);
  changed_ = changed;
  drawUs_ = drawnUs - startUs;
  flipUs_ = micros() - drawnUs;
}

void Panels::showChain(const Canvas& chain, int colorOrder, double brightness) {
  if (panel_ == nullptr) return;
  present(brightness, true);
  const int bits = colorBits();
  for (int y = 0; y < fw::kPanelHeight; ++y) {
    for (int x = 0; x < fw::kChainWidth; ++x) {
      const Rgb c = fw::reorder(chain.get(x, y), colorOrder);
      drawPixel(static_cast<int16_t>(x), static_cast<int16_t>(y), c, x, y, bits, true);
    }
  }
  panel_->flipDMABuffer();
  present(brightness, false);
  historyValid_[0] = historyValid_[1] = false;  // bufory zawierają teraz obraz testowy
}
