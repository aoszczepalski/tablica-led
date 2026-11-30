#include "framebuffer.h"

namespace tablica {

void Canvas::clear(Rgb c) {
  for (int i = 0; i < width_ * height_; ++i) pixels_[i] = c;
}

void Canvas::copy(const Canvas& from) {
  if (from.width_ != width_ || from.height_ != height_) return;
  for (int i = 0; i < width_ * height_; ++i) pixels_[i] = from.pixels_[i];
}

void Canvas::set(int x, int y, Rgb c) {
  if (x >= 0 && y >= 0 && x < width_ && y < height_) pixels_[y * width_ + x] = c;
}

Rgb Canvas::get(int x, int y) const {
  if (x >= 0 && y >= 0 && x < width_ && y < height_) return pixels_[y * width_ + x];
  return color::kBlack;
}

void Canvas::rect(int x, int y, int w, int h, Rgb c) {
  const int x0 = x > 0 ? x : 0;
  const int y0 = y > 0 ? y : 0;
  const int x1 = x + w < width_ ? x + w : width_;
  const int y1 = y + h < height_ ? y + h : height_;
  for (int j = y0; j < y1; ++j) {
    for (int i = x0; i < x1; ++i) pixels_[j * width_ + i] = c;
  }
}

void drawArrow(Canvas& canvas, int x, int y, double delta, Rgb up, Rgb down, Rgb flat) {
  if (delta > kFlatThreshold) {
    canvas.set(x + 2, y, up);
    canvas.rect(x + 1, y + 1, 3, 1, up);
    canvas.rect(x, y + 2, 5, 1, up);
  } else if (delta < -kFlatThreshold) {
    canvas.rect(x, y, 5, 1, down);
    canvas.rect(x + 1, y + 1, 3, 1, down);
    canvas.set(x + 2, y + 2, down);
  } else {
    canvas.rect(x + 1, y + 1, 3, 1, flat);
  }
}

}  // namespace tablica
