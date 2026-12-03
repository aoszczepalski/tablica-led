#include "tls_pamiec.h"

#include <esp_heap_caps.h>

#include <cstddef>
#include <cstdint>

// Funkcja z mbedTLS (platform.h), zadeklarowana tu jako słaba: jeśli zbudowana biblioteka jej nie ma,
// program się linkuje i zostaje domyślny alokator (false).
extern "C" int mbedtls_platform_set_calloc_free(void* (*calloc_func)(size_t, size_t),
                                                void (*free_func)(void*)) __attribute__((weak));

namespace {
TlsAllocStats stats;
// Od tylu bajtów bufor idzie do PSRAM; małe (struktury, kontekst) zostają w pamięci wewnętrznej.
constexpr size_t kExternalFrom = 1024;

void* tlsCalloc(size_t count, size_t size) {
  if (size != 0 && count > SIZE_MAX / size) return nullptr;
  const size_t total = count * size;
  ++stats.calls;
  if (total >= kExternalFrom) {
    void* block = heap_caps_calloc(count, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (block != nullptr) {
      ++stats.external;
      stats.externalBytes += static_cast<uint32_t>(total);
      return block;
    }
    ++stats.internalLarge;
  }
  return heap_caps_calloc(count, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

void tlsFree(void* block) { heap_caps_free(block); }
}  // namespace

bool tlsUseExternalMemory() {
  if (mbedtls_platform_set_calloc_free == nullptr) return false;
  return mbedtls_platform_set_calloc_free(tlsCalloc, tlsFree) == 0;
}

TlsAllocStats tlsAllocStats() { return stats; }
