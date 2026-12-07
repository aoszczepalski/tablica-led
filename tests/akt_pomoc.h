#pragma once
// Atrapa sprzętu dla aktualizacji z pilota (logika/aktualizacja.h): serwer wydań w pamięci, "slot" licznik i suma
// zapisanych bajtów, partycja startowa jako flaga. Stałe tablice: sama nie alokuje poza buforami, o które prosi logika
// (new[], więc widzi je licznik pamięci z test_wytrzymalosc.cpp).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>

#include "aktualizacja.h"

namespace akt_test {

using namespace tablica::fw;

// Bajt udawanego programu na pozycji i.
inline uint8_t imageByte(size_t i) { return static_cast<uint8_t>((i * 31 + 7) % 251); }

class FakePort : public UpdatePort {
 public:
  // ---- ustawienia scenariusza ----
  uint32_t imageSize = 20000;
  char text[1200] = {};  // treść wersja.json
  size_t releaseLength = 0;
  bool wifi = true;
  bool pending = false;
  size_t block = 40000;
  uint32_t slot = 0x330000;
  bool releaseMissing = false;
  bool imageMissing = false;
  int64_t declaredLength = -1;   // -1: prawdziwa
  uint32_t dropAt = 0xffffffffu;  // bajt, przy którym połączenie pada
  bool dropAsEnd = false;         // zerwanie jako "koniec odpowiedzi" zamiast błędu
  int timeoutsBeforeData = 0;     // tyle przekroczeń czasu przed każdym kawałkiem pliku
  int64_t msPerRead = 10;
  uint32_t corruptAt = 0xffffffffu;
  size_t maxPerRead = 4096;
  bool failBegin = false, failWrite = false, failEnd = false, failActivate = false, failBuffer = false;
  // ---- co się stało ----
  bool bootSwitched = false;  // jedyne, co zmienia partycję startową
  int begins = 0, ends = 0, aborts = 0, activations = 0;
  int liveBuffers = 0;
  size_t liveInternalBytes = 0, peakInternalBytes = 0;
  uint32_t written = 0;
  size_t largestWrite = 0;
  int64_t now = 1000;
  uint8_t* internalBuffer = nullptr;

  // Opis wydania zgodny z obrazem o imageSize bajtach.
  void publish(const char* version, long long number) {
    Sha256 sha;
    uint8_t byte = 0;
    for (uint32_t i = 0; i < imageSize; ++i) {
      byte = imageByte(i);
      sha.update(&byte, 1);
    }
    uint8_t digest[kSha256Bytes] = {};
    sha.finish(digest);
    char hex[65] = {};
    for (int i = 0; i < 32; ++i) std::snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    const int n = std::snprintf(text, sizeof text,
                                "{\"wersja\":\"%s\",\"numer\":%lld,\"rozmiar\":%u,\"sha256\":\"%s\","
                                "\"czas\":\"2026-12-07T10:00:00Z\",\"opis\":\"wydanie testowe\"}",
                                version, number, static_cast<unsigned>(imageSize), hex);
    releaseLength = n > 0 ? static_cast<size_t>(n) : 0;
  }

  int64_t nowMs() override { return now; }
  bool online() override { return wifi; }
  bool pendingVerify() override { return pending; }
  size_t largestInternalBlock() override { return block; }
  uint8_t* allocate(size_t bytes, bool internal) override {
    if (internal && failBuffer) return nullptr;
    uint8_t* p = new (std::nothrow) uint8_t[bytes];
    ++liveBuffers;
    if (internal) {
      internalBuffer = p;
      liveInternalBytes += bytes;
      if (liveInternalBytes > peakInternalBytes) peakInternalBytes = liveInternalBytes;
    }
    return p;
  }
  void release(uint8_t* p) override {
    --liveBuffers;
    if (p == internalBuffer) {
      liveInternalBytes -= kOtaBufferBytes;
      internalBuffer = nullptr;
    }
    delete[] p;
  }

  bool open(const char* url, int64_t& contentLength) override {
    image_ = std::strstr(url, "tablica.ota.bin") != nullptr;
    onlyOurAddress = onlyOurAddress && std::strncmp(url, TABLICA_INSTALLER, std::strlen(TABLICA_INSTALLER)) == 0;
    at_ = 0;
    waited_ = 0;
    if (image_ ? imageMissing : releaseMissing) return false;
    contentLength = image_ ? (declaredLength >= 0 ? declaredLength : imageSize) : static_cast<int64_t>(releaseLength);
    return true;
  }
  int read(uint8_t* dst, size_t capacity) override {
    now += msPerRead;
    if (!image_) {
      const size_t left = releaseLength - at_;
      const size_t n = left < capacity ? left : capacity;
      std::memcpy(dst, text + at_, n);
      at_ += n;
      return static_cast<int>(n);
    }
    if (waited_ < timeoutsBeforeData) {
      ++waited_;
      return kReadTimeout;
    }
    waited_ = 0;
    if (at_ >= dropAt) return dropAsEnd ? 0 : kReadError;
    size_t n = imageSize - at_;
    if (n > capacity) n = capacity;
    if (n > maxPerRead) n = maxPerRead;
    if (n > dropAt - at_) n = dropAt - at_;  // ostatni kawałek urywa się dokładnie w miejscu zerwania
    for (size_t i = 0; i < n; ++i) {
      dst[i] = imageByte(at_ + i);
      if (at_ + i == corruptAt) dst[i] = static_cast<uint8_t>(dst[i] ^ 1u);
    }
    at_ += n;
    return static_cast<int>(n);
  }
  void close() override {}
  uint32_t slotBytes() override { return slot; }
  bool otaBegin() override {
    ++begins;
    written = 0;
    return !failBegin;
  }
  bool otaWrite(const uint8_t*, size_t size) override {
    written += static_cast<uint32_t>(size);
    if (size > largestWrite) largestWrite = size;
    return !failWrite;
  }
  bool otaEnd() override {
    ++ends;
    return !failEnd;
  }
  void otaAbort() override { ++aborts; }
  bool otaActivate() override {
    ++activations;
    if (failActivate) return false;
    bootSwitched = true;
    return true;
  }

  bool onlyOurAddress = true;

 private:
  bool image_ = false;
  size_t at_ = 0;
  int waited_ = 0;
};

}  // namespace akt_test
