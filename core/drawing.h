#pragma once
// Płótno rysowania z telefonu (C11, docs/18_rysowanie.md): 128x64 RGB, kolejka cofania i ponawiania (50 kroków, budżet
// 256 KB) i parser paczek z pilota. Cała pamięć (płótno 24 576 B, kolejka 256 KB, bufor roboczy 8 KB) to trzy duże bloki
// brane raz przy begin() i oddawane w end(): na tablicy trafiają do PSRAM (jawna alokacja albo próg 2048 B), a w pętli
// rysowania nie ma żadnej alokacji. Obiekt nie blokuje: wołający serializuje dostęp (na tablicy mutex).
//
// Paczka (bajty): [op][seq u16 LE] i dalej
//   0x01 linia łamana: [flagi][r][g][b][n][n x (x,y)], n 1-120; flagi: bit 0 koniec pociągnięcia, bit 1 gumka,
//        bity 2-3 grubość minus 1 (0-2). Długość 8 + 2n. Kwadratowy pędzel, odcinki Bresenhama.
//   0x02 cofnij, 0x03 ponów, 0x04 wyczyść: tylko 3 bajty.
// seq rośnie o 1; powtórzony ostatni numer jest potwierdzany bez wykonania (kDuplicate), inny numer to kBadSeq.
#include <cstddef>
#include <cstdint>

#include "colors.h"
#include "framebuffer.h"

namespace tablica {

constexpr int kDrawUndoSteps = 50;
constexpr size_t kDrawUndoBudget = 256 * 1024;
constexpr size_t kDrawCanvasBytes = static_cast<size_t>(kWidth) * kHeight * sizeof(Rgb);
constexpr size_t kDrawWorkBytes = 8 * 1024;
constexpr size_t kDrawPacketMax = 256;
constexpr int kDrawMaxPoints = 120;
constexpr size_t kDrawEntryBytes = 5;  // pozycja (2) i poprzedni kolor (3) jednej zmienionej diody w kroku

enum class DrawResult : uint8_t { kOk, kDuplicate, kBadPacket, kBadSeq, kNoSession };

// Skąd brać duże bloki. nullptr w begin(): operator new (nothrow) i delete.
struct DrawAlloc {
  void* (*alloc)(size_t size);
  void (*release)(void* block);
};

class Drawing {
 public:
  Drawing() = default;
  ~Drawing() { end(); }
  Drawing(const Drawing&) = delete;
  Drawing& operator=(const Drawing&) = delete;

  // Bierze płótno (czarne), kolejkę i bufor roboczy. false: brak pamięci (nic nie zostaje zajęte).
  bool begin(const DrawAlloc* alloc = nullptr);
  // Płótno bez kolejki i bufora roboczego (tylko do pokazywania). Kolejny begin() dobiera resztę i zachowuje obraz.
  bool beginCanvasOnly(const DrawAlloc* alloc = nullptr);
  // Oddaje kolejkę i bufor roboczy (płótno zostaje, jeśli keepCanvas).
  void releaseWork();
  void end();
  bool hasCanvas() const { return canvas_ != nullptr; }
  bool active() const { return undo_ != nullptr; }  // pełna sesja: można rysować

  DrawResult apply(const uint8_t* data, size_t size);
  uint16_t lastSeq() const { return seq_; }
  void resetSeq() { seq_ = 0; }

  const Rgb* pixels() const { return canvas_; }
  // Bufor roboczy kodeka (po bitmapie kroku): kRysScratchBytes i więcej; nullptr bez sesji.
  uint8_t* scratch() { return work_ != nullptr ? work_ + kDrawWorkBytes / 8 : nullptr; }
  size_t scratchBytes() const { return kDrawWorkBytes - kDrawWorkBytes / 8; }
  // Zapis obrazu z zewnątrz (otwarcie rysunku): czyści historię, obraz uznany za niezmieniony.
  Rgb* writablePixels() { return canvas_; }
  void afterExternalLoad();
  void clearCanvas();  // czarne płótno, bez historii

  int undoCount() const { return static_cast<int>(cur_); }
  int redoCount() const { return static_cast<int>(steps_ - cur_); }
  size_t undoBytes() const { return used_; }
  bool dirty() const { return dirty_; }
  void markClean() { dirty_ = false; }
  uint32_t revision() const { return revision_; }  // rośnie z każdą zmianą obrazu (do odświeżania ekranu)

 private:
  bool takeCanvas();
  void* take(size_t size);
  void give(void* block);
  void closeStep();
  void openStep(size_t worstEntries);
  void touch(int x, int y, Rgb c);
  void stamp(int x, int y, int size, Rgb c);
  void line(int x0, int y0, int x1, int y1, int size, Rgb c);
  void swapStep(size_t index);
  void dropOldest();

  DrawAlloc alloc_ = {nullptr, nullptr};
  Rgb* canvas_ = nullptr;
  uint8_t* undo_ = nullptr;
  uint8_t* work_ = nullptr;  // pierwszy 1 KB: bitmapa "dioda ruszona w otwartym kroku"
  size_t used_ = 0;          // bajty w kolejce (kroki zamknięte i otwarty)
  size_t offsets_[kDrawUndoSteps + 2] = {};  // początki kroków zamkniętych; offsets_[steps_] to początek otwartego
  size_t steps_ = 0;         // kroki zamknięte
  size_t cur_ = 0;           // kroki do cofnięcia; [cur_, steps_) do ponowienia
  bool open_ = false;
  size_t openEntries_ = 0;
  uint16_t seq_ = 0;
  bool dirty_ = false;
  uint32_t revision_ = 0;
};

}  // namespace tablica
