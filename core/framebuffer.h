#pragma once
// Bufor ramki i prymitywy. Zachowanie 1:1 z funkcjami make/set/rect/arrow z core.js.
#include "colors.h"

namespace tablica {

constexpr int kWidth = 128;
constexpr int kHeight = 64;

// Prostokąt diod w cudzej pamięci. Rysowanie poza brzegami jest po cichu przycinane.
class Canvas {
 public:
  Canvas(Rgb* pixels, int width, int height) : pixels_(pixels), width_(width), height_(height) {}
  Canvas(const Canvas&) = delete;
  Canvas& operator=(const Canvas&) = delete;

  int width() const { return width_; }
  int height() const { return height_; }
  // Wiersz po wierszu od góry, width() * height() elementów.
  const Rgb* data() const { return pixels_; }

  void clear(Rgb c = color::kBlack);
  // Przepisuje obraz z płótna tego samego rozmiaru (inne rozmiary: nic nie robi).
  void copy(const Canvas& from);
  void set(int x, int y, Rgb c);
  // Poza brzegami zwraca czerń.
  Rgb get(int x, int y) const;
  void rect(int x, int y, int w, int h, Rgb c);

 private:
  Rgb* pixels_;
  int width_;
  int height_;
};

// Cała tablica 128x64 (24 KB). Na ESP32 trzymać statycznie, nie na stosie.
class FrameBuffer : public Canvas {
 public:
  FrameBuffer() : Canvas(storage_, kWidth, kHeight) { clear(); }

 private:
  Rgb storage_[kWidth * kHeight];
};

// Próg, poniżej którego zmiana liczy się jako "płasko".
constexpr double kFlatThreshold = 0.004;

// Strzałka 5x3: w górę dla delta > próg, w dół dla delta < -próg, inaczej kreska 3x1.
void drawArrow(Canvas& canvas, int x, int y, double delta, Rgb up, Rgb down, Rgb flat);

}  // namespace tablica
