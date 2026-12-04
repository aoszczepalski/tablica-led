#pragma once
// Cztery panele HUB75 przez bibliotekę ESP32-HUB75-MatrixPanel-DMA, z podwójnym buforem.
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

#include "colors.h"
#include "framebuffer.h"
#include "uklad_paneli.h"

class Panels {
 public:
  // variant: numer z tablica::fw::driverName. false, gdy zabrakło pamięci na bufory.
  // memoryMode: tablica::fw::panelMemory (0 = 8 bitów, podwójny bufor, dotychczasowy).
  bool begin(int variant, int memoryMode = 0);
  // Klatka 128x64 według układu paneli. brightness w procentach (po ograniczniku prądu).
  void show(const tablica::Canvas& frame, const tablica::fw::PanelLayout& layout, int colorOrder, double brightness,
            bool dither = true);
  // Bufor łańcucha 256x32 bez przestawiania (numery paneli w programie testowym).
  void showChain(const tablica::Canvas& chain, int colorOrder, double brightness);
  // Głębia koloru, której biblioteka faktycznie używa (do szacunku prądu).
  int colorBits() const;
  // Pomiar ostatniej klatki (Diagnostyka): rysowanie do bufora, zamiana buforów, ile diod faktycznie zapisano.
  uint32_t lastDrawUs() const { return drawUs_; }
  uint32_t lastFlipUs() const { return flipUs_; }
  uint32_t lastChanged() const { return changed_; }
  // Tryb pamięci paneli (Diagnostyka): zamówiony, faktyczna liczba buforów i bajtów pamięci wewnętrznej, które zajęły bufory DMA.
  int memoryMode() const { return memoryMode_; }
  int buffers() const { return buffers_; }
  uint32_t dmaBytes() const { return dmaBytes_; }
  bool fellBackTo6Bits() const { return fellBack_; }

 private:
  void present(double brightness, bool before);
  void drawPixel(int16_t px, int16_t py, const tablica::Rgb& c, int x, int y, int bits, bool dither);

  MatrixPanel_I2S_DMA* panel_ = nullptr;
  int brightness_ = 0;
  // Co zawiera każdy z buforów (obraz źródłowy tablicy, RGB), żeby zapisywać tylko zmienione diody. Przy podwójnym
  // buforze tylna strona trzyma klatkę sprzed dwóch zamian. Pamięć w PSRAM; bez niej każda klatka pełna.
  tablica::Rgb* history_[2] = {nullptr, nullptr};
  bool historyValid_[2] = {false, false};
  int writeIndex_ = 0;
  int buffers_ = 2;
  int memoryMode_ = 0;
  uint32_t dmaBytes_ = 0;
  bool fellBack_ = false;
  int lastOrder_ = -1, lastBits_ = -1;
  bool lastDither_ = false;
  tablica::fw::PanelLayout lastLayout_;
  uint32_t drawUs_ = 0, flipUs_ = 0, changed_ = 0;
};
