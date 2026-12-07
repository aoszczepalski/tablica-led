#include "samotest.h"

#include <cstdio>
#include <cstring>

namespace tablica {
namespace fw {

namespace {

// Kopia tekstu bez znaków, które psułyby JSON (cudzysłów, ukośnik, sterujące). Za długi tekst jest skracany.
void plainText(char* out, size_t capacity, const char* text) {
  size_t length = 0;
  for (const char* c = text; c != nullptr && *c != '\0' && length + 1 < capacity; ++c) {
    const bool letter = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9');
    if (letter || std::strchr(" ()._-", *c) != nullptr) out[length++] = *c;
  }
  out[length] = '\0';
}

}  // namespace

size_t selfTestJson(char* out, size_t capacity, const SelfTestSample& s) {
  if (out == nullptr || capacity == 0) return 0;
  char version[24];
  char reason[40];
  plainText(version, sizeof version, s.version);
  plainText(reason, sizeof reason, s.resetReason);
  const int length = std::snprintf(
      out, capacity,
      "{\"wolna\":%lu,\"blok\":%lu,\"minimum\":%lu,\"buforPoj\":%lu,\"buforZmian\":%lu,\"buforSzczyt\":%lu,"
      "\"buforZbudowano\":%lu,\"gniazda\":%lu,\"gniazdaMax\":%lu,\"zamkKlient\":%lu,\"zamkSerwer\":%lu,\"zamkInne\":%lu,"
      "\"zapytania\":%lu,\"odStartuS\":%lld,\"start\":%lu,\"wersja\":\"%s\",\"restart\":\"%s\",\"sym\":%d}",
      static_cast<unsigned long>(s.freeInternal), static_cast<unsigned long>(s.largestBlock),
      static_cast<unsigned long>(s.minFreeInternal), static_cast<unsigned long>(s.bufferCapacity),
      static_cast<unsigned long>(s.bufferChanges), static_cast<unsigned long>(s.bufferPeak),
      static_cast<unsigned long>(s.bufferBuilds), static_cast<unsigned long>(s.openSockets),
      static_cast<unsigned long>(s.peakSockets), static_cast<unsigned long>(s.closedByClient),
      static_cast<unsigned long>(s.closedByServer), static_cast<unsigned long>(s.closedOther),
      static_cast<unsigned long>(s.requests), static_cast<long long>(s.uptimeS), static_cast<unsigned long>(s.bootId),
      version, reason, s.simulated ? 1 : 0);
  if (length < 0 || static_cast<size_t>(length) >= capacity) {
    out[0] = '\0';
    return 0;
  }
  return static_cast<size_t>(length);
}

}  // namespace fw
}  // namespace tablica
