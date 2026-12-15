#pragma once
// SHA-256 (FIPS 180-4) liczone przyrostowo, bez bibliotek: ten sam kod na tablicy, w testach i w symulatorze.
// Cały stan to ok. 110 B, bez alokacji. Używa go aktualizacja z pilota (logika/aktualizacja.h).
#include <cstddef>
#include <cstdint>

namespace tablica {
namespace fw {

constexpr size_t kSha256Bytes = 32;

class Sha256 {
 public:
  Sha256() { reset(); }
  void reset();
  void update(const uint8_t* data, size_t size);
  // Kończy liczenie; przed następnym użyciem wołać reset().
  void finish(uint8_t out[kSha256Bytes]);

 private:
  void block(const uint8_t* data);

  uint32_t state_[8] = {};
  uint64_t total_ = 0;
  uint8_t pending_[64] = {};
  size_t used_ = 0;
};

// 64 znaki szesnastkowe (małe lub duże) do 32 bajtów. false: zła długość albo znak.
bool sha256FromHex(const char* hex, size_t length, uint8_t out[kSha256Bytes]);

}  // namespace fw
}  // namespace tablica
