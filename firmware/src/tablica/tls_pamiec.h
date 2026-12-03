#pragma once
#include <cstdint>
// Duże bufory mbedTLS (rekordy TLS do ok. 16,6 KB, parsowanie certyfikatów) w pamięci zewnętrznej PSRAM zamiast
// w skąpnej pamięci wewnętrznej (docs/11_odpornosc.md, punkt 5). Wołać raz, na początku setup(), przed
// jakimkolwiek połączeniem TLS. Zwraca false, gdy biblioteka nie pozwala podmienić alokatora (zostaje domyślny).
bool tlsUseExternalMemory();
// Zliczanie alokacji mbedTLS (czy podmieniony alokator w ogóle jest używany i ile idzie do PSRAM).
struct TlsAllocStats {
  uint32_t calls = 0;          // wywołania podmienionego alokatora
  uint32_t external = 0;       // z tego do PSRAM
  uint32_t internalLarge = 0;  // duże (>= 1 KB), które mimo to trafiły do pamięci wewnętrznej
  uint32_t externalBytes = 0;  // suma bajtów przydzielonych w PSRAM od startu
};
TlsAllocStats tlsAllocStats();
