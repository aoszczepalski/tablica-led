#include "drawing.h"

#include <cstdlib>
#include <cstring>
#include <new>

namespace tablica {
namespace {

constexpr int kPixelCount = kWidth * kHeight;
constexpr size_t kBitmapBytes = kPixelCount / 8;  // 1 KB

void put16(uint8_t* p, uint32_t v) {
  p[0] = static_cast<uint8_t>(v & 0xFF);
  p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}
uint32_t get16(const uint8_t* p) { return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8); }
int absInt(int v) { return v < 0 ? -v : v; }

}  // namespace

void* Drawing::take(size_t size) {
  if (alloc_.alloc != nullptr) return alloc_.alloc(size);
  return new (std::nothrow) uint8_t[size];
}

void Drawing::give(void* block) {
  if (block == nullptr) return;
  if (alloc_.release != nullptr) alloc_.release(block);
  else delete[] static_cast<uint8_t*>(block);
}

bool Drawing::takeCanvas() {
  if (canvas_ != nullptr) return true;
  canvas_ = static_cast<Rgb*>(take(kDrawCanvasBytes));
  if (canvas_ == nullptr) return false;
  std::memset(canvas_, 0, kDrawCanvasBytes);
  return true;
}

bool Drawing::beginCanvasOnly(const DrawAlloc* alloc) {
  if (canvas_ == nullptr) {
    alloc_ = alloc != nullptr ? *alloc : DrawAlloc{nullptr, nullptr};
    return takeCanvas();
  }
  return true;
}

bool Drawing::begin(const DrawAlloc* alloc) {
  if (active()) return true;
  const bool hadCanvas = canvas_ != nullptr;
  if (!hadCanvas) alloc_ = alloc != nullptr ? *alloc : DrawAlloc{nullptr, nullptr};
  if (!takeCanvas()) return false;
  undo_ = static_cast<uint8_t*>(take(kDrawUndoBudget));
  work_ = static_cast<uint8_t*>(take(kDrawWorkBytes));
  if (undo_ == nullptr || work_ == nullptr) {
    give(undo_);
    give(work_);
    undo_ = work_ = nullptr;
    if (!hadCanvas) {
      give(canvas_);
      canvas_ = nullptr;
    }
    return false;
  }
  used_ = steps_ = cur_ = openEntries_ = 0;
  offsets_[0] = 0;
  open_ = false;
  seq_ = 0;
  return true;
}

void Drawing::releaseWork() {
  give(undo_);
  give(work_);
  undo_ = work_ = nullptr;
  used_ = steps_ = cur_ = openEntries_ = 0;
  offsets_[0] = 0;
  open_ = false;
}

void Drawing::end() {
  releaseWork();
  give(canvas_);
  canvas_ = nullptr;
  dirty_ = false;
  seq_ = 0;
}

void Drawing::afterExternalLoad() {
  used_ = steps_ = cur_ = openEntries_ = 0;
  offsets_[0] = 0;
  open_ = false;
  dirty_ = false;
  ++revision_;
}

void Drawing::clearCanvas() {
  if (canvas_ != nullptr) std::memset(canvas_, 0, kDrawCanvasBytes);
  afterExternalLoad();
}

void Drawing::dropOldest() {
  if (steps_ == 0) return;
  const size_t cut = offsets_[1];
  std::memmove(undo_, undo_ + cut, used_ - cut);
  used_ -= cut;
  for (size_t i = 0; i < steps_; ++i) offsets_[i] = offsets_[i + 1] - cut;
  --steps_;
  if (cur_ > 0) --cur_;
  // offsets_[steps_] (początek otwartego kroku) jest już przesunięty pętlą powyżej.
}

// Otwiera krok (jeśli jeszcze nie otwarty) i gwarantuje miejsce na najwyżej worstEntries nowych wpisów.
void Drawing::openStep(size_t worstEntries) {
  if (!open_) {
    steps_ = cur_;  // nowa zmiana kasuje to, co było do ponowienia
    used_ = offsets_[steps_];
    while (steps_ >= static_cast<size_t>(kDrawUndoSteps)) dropOldest();
    std::memset(work_, 0, kBitmapBytes);
    openEntries_ = 0;
    open_ = true;
  }
  const size_t room = static_cast<size_t>(kPixelCount) - openEntries_;
  const size_t need = (worstEntries < room ? worstEntries : room) * kDrawEntryBytes;
  while (used_ + need > kDrawUndoBudget && steps_ > 0) dropOldest();
}

void Drawing::closeStep() {
  if (!open_) return;
  open_ = false;
  uint8_t* base = undo_ + offsets_[steps_];
  size_t kept = 0;
  for (size_t i = 0; i < openEntries_; ++i) {
    const uint8_t* e = base + i * kDrawEntryBytes;
    const Rgb& now = canvas_[get16(e)];
    if (now.r != e[2] || now.g != e[3] || now.b != e[4]) {
      if (kept != i) std::memmove(base + kept * kDrawEntryBytes, e, kDrawEntryBytes);
      ++kept;
    }
  }
  openEntries_ = 0;
  used_ = offsets_[steps_] + kept * kDrawEntryBytes;
  if (kept == 0) return;
  offsets_[steps_ + 1] = used_;
  ++steps_;
  cur_ = steps_;
}

void Drawing::touch(int x, int y, Rgb c) {
  if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) return;
  const size_t pos = static_cast<size_t>(y) * kWidth + static_cast<size_t>(x);
  uint8_t& bits = work_[pos >> 3];
  const uint8_t mask = static_cast<uint8_t>(1u << (pos & 7));
  if ((bits & mask) == 0) {
    bits = static_cast<uint8_t>(bits | mask);
    uint8_t* e = undo_ + used_;
    put16(e, static_cast<uint32_t>(pos));
    e[2] = canvas_[pos].r;
    e[3] = canvas_[pos].g;
    e[4] = canvas_[pos].b;
    used_ += kDrawEntryBytes;
    ++openEntries_;
  }
  canvas_[pos] = c;
}

void Drawing::stamp(int x, int y, int size, Rgb c) {
  const int a = -((size - 1) >> 1);
  for (int dy = 0; dy < size; ++dy)
    for (int dx = 0; dx < size; ++dx) touch(x + a + dx, y + a + dy, c);
}

void Drawing::line(int x0, int y0, int x1, int y1, int size, Rgb c) {
  const int dx = absInt(x1 - x0), dy = -absInt(y1 - y0);
  const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
  int e = dx + dy;
  for (;;) {
    stamp(x0, y0, size, c);
    if (x0 == x1 && y0 == y1) break;
    const int e2 = 2 * e;
    if (e2 >= dy) {
      e += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      e += dx;
      y0 += sy;
    }
  }
}

void Drawing::swapStep(size_t index) {
  uint8_t* base = undo_ + offsets_[index];
  const size_t count = (offsets_[index + 1] - offsets_[index]) / kDrawEntryBytes;
  for (size_t i = 0; i < count; ++i) {
    uint8_t* e = base + i * kDrawEntryBytes;
    Rgb& px = canvas_[get16(e)];
    const Rgb old{e[2], e[3], e[4]};
    e[2] = px.r;
    e[3] = px.g;
    e[4] = px.b;
    px = old;
  }
}

DrawResult Drawing::apply(const uint8_t* data, size_t size) {
  if (!active()) return DrawResult::kNoSession;
  if (data == nullptr || size < 3 || size > kDrawPacketMax) return DrawResult::kBadPacket;
  const uint8_t op = data[0];
  const uint16_t seq = static_cast<uint16_t>(get16(data + 1));
  // Najpierw kształt paczki: błędna nie zużywa numeru.
  int points = 0;
  if (op == 0x01) {
    if (size < 8) return DrawResult::kBadPacket;
    points = data[7];
    if (points < 1 || points > kDrawMaxPoints || size != 8 + 2 * static_cast<size_t>(points)) return DrawResult::kBadPacket;
    if (((data[3] >> 2) & 3) > 2) return DrawResult::kBadPacket;
    for (int i = 0; i < points; ++i) {
      if (data[8 + 2 * i] >= kWidth || data[9 + 2 * i] >= kHeight) return DrawResult::kBadPacket;
    }
  } else if (op >= 0x02 && op <= 0x04) {
    if (size != 3) return DrawResult::kBadPacket;
  } else {
    return DrawResult::kBadPacket;
  }
  if (seq == seq_) return DrawResult::kDuplicate;
  if (seq != static_cast<uint16_t>(seq_ + 1)) return DrawResult::kBadSeq;
  seq_ = seq;

  if (op == 0x01) {
    const uint8_t flags = data[3];
    const int thick = ((flags >> 2) & 3) + 1;
    const Rgb color = (flags & 2) != 0 ? Rgb{0, 0, 0} : Rgb{data[4], data[5], data[6]};
    uint32_t worst = static_cast<uint32_t>(thick * thick);
    for (int i = 1; i < points; ++i) {
      const int ddx = absInt(data[8 + 2 * i] - data[8 + 2 * (i - 1)]);
      const int ddy = absInt(data[9 + 2 * i] - data[9 + 2 * (i - 1)]);
      worst += static_cast<uint32_t>((ddx > ddy ? ddx : ddy) + 1) * static_cast<uint32_t>(thick * thick);
      if (worst > static_cast<uint32_t>(kPixelCount)) worst = kPixelCount;
    }
    openStep(worst);
    const int x0 = data[8], y0 = data[9];
    stamp(x0, y0, thick, color);
    for (int i = 1; i < points; ++i) line(data[8 + 2 * (i - 1)], data[9 + 2 * (i - 1)], data[8 + 2 * i], data[9 + 2 * i], thick, color);
    if ((flags & 1) != 0) closeStep();
    dirty_ = true;
    ++revision_;
  } else if (op == 0x02) {
    closeStep();
    if (cur_ > 0) {
      swapStep(cur_ - 1);
      --cur_;
      dirty_ = true;
      ++revision_;
    }
  } else if (op == 0x03) {
    closeStep();
    if (cur_ < steps_) {
      swapStep(cur_);
      ++cur_;
      dirty_ = true;
      ++revision_;
    }
  } else {
    closeStep();
    openStep(kPixelCount);
    for (int i = 0; i < kPixelCount; ++i) {
      if (canvas_[i].r != 0 || canvas_[i].g != 0 || canvas_[i].b != 0) touch(i % kWidth, i / kWidth, Rgb{0, 0, 0});
    }
    closeStep();
    dirty_ = true;
    ++revision_;
  }
  return DrawResult::kOk;
}

}  // namespace tablica
