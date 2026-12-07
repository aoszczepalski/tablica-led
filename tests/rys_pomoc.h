#pragma once
// Pomoce testów rysowania (C11): pamięć plików w RAM (bez alokacji przy zapisie i odczycie) i budowa paczek.
#include <cstdint>
#include <cstring>

#include "rysunki.h"

namespace rystest {

using tablica::fw::RysFiles;

// 17 plików po najwyżej 24 700 B w pamięci statycznej: zapis i odczyt nie alokują.
class MemFiles : public RysFiles {
 public:
  static constexpr size_t kMax = 24700;
  int32_t size(int slot) override { return len_[slot]; }
  bool read(int slot, uint32_t offset, uint8_t* dst, size_t count) override {
    if (len_[slot] < 0 || offset + count > static_cast<uint32_t>(len_[slot])) return false;
    std::memcpy(dst, data_[slot] + offset, count);
    return true;
  }
  bool writeBegin(int) override {
    tmpLen_ = 0;
    return !failWrites;
  }
  bool write(const uint8_t* d, size_t n) override {
    if (failWrites || tmpLen_ + n > kMax) return false;
    std::memcpy(tmp_ + tmpLen_, d, n);
    tmpLen_ += n;
    return true;
  }
  bool writeCommit(int slot) override {
    std::memcpy(data_[slot], tmp_, tmpLen_);
    len_[slot] = static_cast<int32_t>(tmpLen_);
    ++commits;
    return true;
  }
  void writeAbort() override { tmpLen_ = 0; }
  bool remove(int slot) override {
    len_[slot] = -1;
    return true;
  }
  uint32_t freeBytes() override { return free; }
  void reset() {
    for (int i = 0; i < 17; ++i) len_[i] = -1;
    free = 1000000;
    failWrites = false;
    commits = 0;
  }
  uint8_t* raw(int slot) { return data_[slot]; }

  uint32_t free = 1000000;
  bool failWrites = false;
  int commits = 0;

 private:
  uint8_t data_[17][kMax];
  int32_t len_[17] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
  uint8_t tmp_[kMax];
  size_t tmpLen_ = 0;
};

// Paczka linii łamanej: seq, flagi, kolor i punkty (x, y); zwraca długość.
inline size_t linePacket(uint8_t* out, uint16_t seq, uint8_t flags, uint8_t r, uint8_t g, uint8_t b, const uint8_t* xy, int points) {
  out[0] = 1;
  out[1] = static_cast<uint8_t>(seq & 0xFF);
  out[2] = static_cast<uint8_t>(seq >> 8);
  out[3] = flags;
  out[4] = r;
  out[5] = g;
  out[6] = b;
  out[7] = static_cast<uint8_t>(points);
  std::memcpy(out + 8, xy, static_cast<size_t>(points) * 2);
  return 8 + static_cast<size_t>(points) * 2;
}

inline size_t simplePacket(uint8_t* out, uint8_t op, uint16_t seq) {
  out[0] = op;
  out[1] = static_cast<uint8_t>(seq & 0xFF);
  out[2] = static_cast<uint8_t>(seq >> 8);
  return 3;
}

}  // namespace rystest
