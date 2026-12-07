#include "rysowanie.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cstdio>
#include <cstring>

#include "siec.h"
#include "wspolne/pamiec.h"

using namespace tablica;

namespace {

constexpr const char* kDir = "/r";
constexpr const char* kTmp = "/r/tmp.rys";

// Duze bloki wprost do PSRAM (bez cofania sie do pamieci wewnetrznej): brak PSRAM to czytelny blad "brak pamieci".
void* psramAlloc(size_t size) { return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
void psramFree(void* block) { heap_caps_free(block); }
const DrawAlloc kAlloc = {psramAlloc, psramFree};

void pathOf(int slot, char* out, size_t capacity) { std::snprintf(out, capacity, "%s/%02d.rys", kDir, slot); }

// Pamiec plikow rysunkow w LittleFS. Plik do odczytu zostaje otwarty miedzy kolejnymi odczytami tego samego numeru.
class LittleFiles : public fw::RysFiles {
 public:
  int32_t size(int slot) override {
    char path[24];
    pathOf(slot, path, sizeof path);
    if (!LittleFS.exists(path)) return -1;
    File f = LittleFS.open(path, "r");
    if (!f) return -1;
    const int32_t n = static_cast<int32_t>(f.size());
    f.close();
    return n;
  }
  bool read(int slot, uint32_t offset, uint8_t* dst, size_t count) override {
    if (!reading_ || readSlot_ != slot) {
      closeRead();
      char path[24];
      pathOf(slot, path, sizeof path);
      readFile_ = LittleFS.open(path, "r");
      if (!readFile_) return false;
      reading_ = true;
      readSlot_ = slot;
    }
    if (!readFile_.seek(offset)) return false;
    return readFile_.read(dst, count) == count;
  }
  bool writeBegin(int) override {
    closeRead();
    writeFile_ = LittleFS.open(kTmp, "w");
    writing_ = static_cast<bool>(writeFile_);
    return writing_;
  }
  bool write(const uint8_t* data, size_t count) override { return writing_ && writeFile_.write(data, count) == count; }
  bool writeCommit(int slot) override {
    if (!writing_) return false;
    writeFile_.close();
    writing_ = false;
    char path[24];
    pathOf(slot, path, sizeof path);
    closeRead();
    return LittleFS.rename(kTmp, path);
  }
  void writeAbort() override {
    if (writing_) writeFile_.close();
    writing_ = false;
    LittleFS.remove(kTmp);
  }
  bool remove(int slot) override {
    closeRead();
    char path[24];
    pathOf(slot, path, sizeof path);
    return !LittleFS.exists(path) || LittleFS.remove(path);
  }
  uint32_t freeBytes() override { return static_cast<uint32_t>(LittleFS.totalBytes() - LittleFS.usedBytes()); }
  void closeRead() {
    if (reading_) readFile_.close();
    reading_ = false;
    readSlot_ = -1;
  }

 private:
  File readFile_;
  File writeFile_;
  bool reading_ = false;
  bool writing_ = false;
  int readSlot_ = -1;
};

LittleFiles littleFiles;
fw::DrawingService service(littleFiles, &kAlloc);
SemaphoreHandle_t lock = nullptr;
volatile bool ready = false, sessionNow = false, liveShownNow = false;
volatile int savedNow = 0, pinnedNow = -1, undoNow = 0;
volatile int savedPin = -2;  // ostatnio zapisany w NVS numer rysunku na stale

int64_t monoMs() { return esp_timer_get_time() / 1000; }

void mirror() {
  sessionNow = service.sessionActive();
  savedNow = service.savedCount();
  pinnedNow = service.pinnedSlot();
  undoNow = service.undoCount();
}

}  // namespace

bool drawingBegin() {
  lock = xSemaphoreCreateMutex();
  if (lock == nullptr) return false;
  if (!LittleFS.exists(kDir)) LittleFS.mkdir(kDir);
  LittleFS.remove(kTmp);  // niedokonczony zapis po zaniku pradu
  ready = psramFound();
  service.refreshList();
  const int pin = loadDrawingPin();
  if (pin >= 0 && ready && service.pin(pin) == fw::DrawStatus::kOk) {
    savedPin = pin;
  } else {
    if (pin >= 0) saveDrawingPin(-1);  // plik zniknal albo jest uszkodzony: wybor na stale tez przepadnie (validateChoice)
    savedPin = -1;
  }
  service.takePinChanged();
  mirror();
  return true;
}

DrawingLock::DrawingLock() { xSemaphoreTake(lock, portMAX_DELAY); }
DrawingLock::~DrawingLock() {
  mirror();
  xSemaphoreGive(lock);
}
fw::DrawingService& DrawingLock::service() { return ::service; }

bool drawingTryLock(uint32_t waitMs) { return lock != nullptr && xSemaphoreTake(lock, pdMS_TO_TICKS(waitMs)) == pdTRUE; }
void drawingUnlock() { xSemaphoreGive(lock); }

const Rgb* drawingPixels(bool timed) { return timed ? service.livePixels() : service.pinnedPixels(); }

void drawingSetShown(bool liveShown) { liveShownNow = liveShown; }

void drawingTick() {
  if (lock == nullptr) return;
  int pin = -1;
  {
    DrawingLock guard;
    const int64_t wall = utcNowMs();
    service.tick(monoMs(), wall > 0 ? static_cast<uint32_t>(wall / 1000) : 0, liveShownNow);
    service.takePinChanged();
    pin = service.pinnedSlot();
  }
  if (pin != savedPin) {  // zapis do NVS poza blokada, tylko po zmianie
    saveDrawingPin(pin);
    savedPin = pin;
  }
}

DrawingStats drawingStats() { return DrawingStats{ready, sessionNow, savedNow, pinnedNow, undoNow}; }
