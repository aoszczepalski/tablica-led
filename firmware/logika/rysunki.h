#pragma once
// Rysowanie z telefonu w firmware (C11, docs/18_rysowanie.md): jedna sesja rysowania naraz (właściciel to losowy numer
// strony), płótno i kolejka cofania z rdzenia (core/drawing.h), zapis rysunków .rys w pamięci plików (16 rysunków i
// "Szkic", core/drawing_codec.h), rysunek pokazywany na stałe, limit paczek 20 na sekundę i autozapis "Szkic" po 10 minutach
// bez rysowania. Bez Arduino i bez blokad: wołający (pilot_serwer.cpp) serializuje dostęp jednym mutexem. Pamięć plików
// jest wstrzykiwana (RysFiles), więc całość działa i jest testowana na komputerze (tests/test_rysowanie.cpp).
#include <cstddef>
#include <cstdint>
#include <string>

#include "drawing.h"
#include "drawing_codec.h"

namespace tablica {
namespace fw {

constexpr int kDrawSlots = 16;                    // rysunki 1-16; 0 to "Szkic"
constexpr int64_t kDrawIdleMs = 10 * 60 * 1000;   // tyle bez żadnego zapytania rysowania kończy sesję
constexpr int kDrawRatePerSecond = 20;            // paczek na sekundę (ponad to 429)
constexpr uint32_t kDrawFreeReserve = 128 * 1024; // tyle wolnego miejsca w pamięci plików zostaje po zapisie
constexpr size_t kDrawListJsonCapacity = 2048;    // stały bufor odpowiedzi GET /api/rysunki (jeden blok w PSRAM)
constexpr const char* kDrawSketchName = "Szkic";

// Pamięć plików rysunków (na tablicy LittleFS, w testach pamięć). Numer pliku: 0 Szkic, 1-16 rysunki.
class RysFiles {
 public:
  virtual int32_t size(int slot) = 0;  // rozmiar pliku albo -1, gdy go nie ma
  virtual bool read(int slot, uint32_t offset, uint8_t* dst, size_t count) = 0;
  virtual bool writeBegin(int slot) = 0;  // zapis do pliku tymczasowego
  virtual bool write(const uint8_t* data, size_t count) = 0;
  virtual bool writeCommit(int slot) = 0;  // zamiana pliku tymczasowego na właściwy (atomowo)
  virtual void writeAbort() = 0;
  virtual bool remove(int slot) = 0;
  virtual uint32_t freeBytes() = 0;

 protected:
  ~RysFiles() = default;
};

enum class DrawStatus : uint8_t {
  kOk, kDuplicate, kBusy, kNoSession, kBadPacket, kBadSeq, kTooMany, kNoMemory, kBadName, kBadSlot, kFull, kNoSpace, kIo,
  kNotFound, kCorrupt
};

struct DrawSlotInfo {
  bool present = false;  // jest plik z poprawnym nagłówkiem
  uint32_t bytes = 0;
  uint32_t savedAt = 0;
  uint32_t crc = 0;
  uint16_t colors = 0;
  uint8_t mode = 0;
  char name[kRysNameBytes + 1] = {};
};

class DrawingService {
 public:
  explicit DrawingService(RysFiles& files, const DrawAlloc* alloc = nullptr) : files_(files), alloc_(alloc != nullptr ? *alloc : DrawAlloc{nullptr, nullptr}), hasAlloc_(alloc != nullptr) {}

  // Sesja. start: owner != 0; ten sam właściciel odnawia, inny dostaje kBusy. Odpowiedź niesie lastSeq().
  DrawStatus start(uint32_t owner, int64_t nowMs);
  DrawStatus stop(uint32_t owner, int64_t nowMs, uint32_t epochS);
  // Sprawdza właściciela i odnawia czas bezczynności (pobranie płótna, lista, zapis).
  DrawStatus touch(uint32_t owner, int64_t nowMs);
  DrawStatus packet(uint32_t owner, const uint8_t* data, size_t size, int64_t nowMs);

  // Rysunki. slot 0 przy zapisie: pierwszy wolny z 1-16. Zwraca numer zapisanego w *slotOut.
  DrawStatus save(uint32_t owner, int slot, const char* name, uint32_t epochS, int64_t nowMs, int* slotOut);
  DrawStatus open(uint32_t owner, int slot, int64_t nowMs);
  DrawStatus remove(uint32_t owner, int slot);
  // Rysunek pokazywany na stałe: wczytuje go do osobnego bufora (24 KB). unpin zwalnia bufor.
  DrawStatus pin(int slot);
  void unpin();
  // Co obieg pętli: koniec sesji po bezczynności (autozapis Szkicu) i zwolnienie płótna, którego nikt nie pokazuje.
  void tick(int64_t nowMs, uint32_t epochS, bool liveShown);

  bool sessionActive() const { return owner_ != 0; }
  bool hasLiveCanvas() const { return live_.hasCanvas(); }
  const Rgb* livePixels() const { return live_.pixels(); }
  const Rgb* pinnedPixels() const { return pinnedSlot_ >= 0 ? pinned_.pixels() : nullptr; }
  int pinnedSlot() const { return pinnedSlot_; }
  bool takePinChanged() { const bool c = pinChanged_; pinChanged_ = false; return c; }
  uint16_t lastSeq() const { return live_.lastSeq(); }
  int undoCount() const { return live_.undoCount(); }
  int redoCount() const { return live_.redoCount(); }
  bool dirty() const { return live_.dirty(); }
  uint32_t liveRevision() const { return live_.revision(); }
  int savedCount() const;  // rysunki 1-16
  const DrawSlotInfo& info(int slot) const { return infos_[slot >= 0 && slot <= kDrawSlots ? slot : 0]; }
  uint32_t freeBytes() { return files_.freeBytes(); }
  int32_t fileSize(int slot) { return files_.size(slot); }
  bool readFile(int slot, uint32_t offset, uint8_t* dst, size_t count) { return files_.read(slot, offset, dst, count); }

  // Odczyt nagłówków wszystkich plików (start tablicy, potem tylko po zmianach).
  void refreshList();
  // Odpowiedź GET /api/rysunki do stałego bufora (bez zwalniania pojemności).
  void listJson(std::string& out);

 private:
  DrawStatus checkOwner(uint32_t owner, int64_t nowMs);
  DrawStatus writeFile(int slot, const char* name, uint32_t epochS);
  void refreshSlot(int slot);
  void endSession(int64_t nowMs, uint32_t epochS, bool autosave);
  bool limiterAllow(int64_t nowMs);

  RysFiles& files_;
  DrawAlloc alloc_;
  bool hasAlloc_;
  Drawing live_;
  Drawing pinned_;
  uint32_t owner_ = 0;
  int64_t lastActivityMs_ = 0;
  int64_t windowStartMs_ = -1000000;
  int windowCount_ = 0;
  int pinnedSlot_ = -1;
  bool pinChanged_ = false;
  DrawSlotInfo infos_[kDrawSlots + 1];
};

}  // namespace fw
}  // namespace tablica
