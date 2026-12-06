#include "rysunki.h"

#include <cstdio>
#include <cstring>

namespace tablica {
namespace fw {
namespace {

class FileSink : public ByteSink {
 public:
  explicit FileSink(RysFiles& files) : files_(files) {}
  bool put(const uint8_t* data, size_t size) override { return files_.write(data, size); }

 private:
  RysFiles& files_;
};

class FileSource : public ByteSource {
 public:
  FileSource(RysFiles& files, int slot) : files_(files), slot_(slot) {}
  bool readAt(uint32_t offset, uint8_t* dst, size_t size) override { return files_.read(slot_, offset, dst, size); }

 private:
  RysFiles& files_;
  int slot_;
};

bool slotOk(int slot) { return slot >= 0 && slot <= kDrawSlots; }

}  // namespace

bool DrawingService::limiterAllow(int64_t nowMs) {
  if (nowMs - windowStartMs_ >= 1000 || nowMs < windowStartMs_) {
    windowStartMs_ = nowMs;
    windowCount_ = 0;
  }
  if (windowCount_ >= kDrawRatePerSecond) return false;
  ++windowCount_;
  return true;
}

DrawStatus DrawingService::checkOwner(uint32_t owner, int64_t nowMs) {
  if (owner == 0) return DrawStatus::kNoSession;
  if (owner_ == 0) return DrawStatus::kNoSession;
  if (owner_ != owner) return DrawStatus::kBusy;
  lastActivityMs_ = nowMs;
  return DrawStatus::kOk;
}

DrawStatus DrawingService::start(uint32_t owner, int64_t nowMs) {
  if (owner == 0) return DrawStatus::kNoSession;
  if (owner_ != 0 && owner_ != owner) return DrawStatus::kBusy;
  if (owner_ == 0) {
    if (!live_.begin(hasAlloc_ ? &alloc_ : nullptr)) return DrawStatus::kNoMemory;
    owner_ = owner;
  }
  lastActivityMs_ = nowMs;
  return DrawStatus::kOk;
}

void DrawingService::endSession(int64_t nowMs, uint32_t epochS, bool autosave) {
  (void)nowMs;
  if (autosave && live_.dirty() && live_.active()) writeFile(0, kDrawSketchName, epochS);
  live_.releaseWork();  // płótno zostaje, dopóki ktoś je pokazuje (tick)
  owner_ = 0;
}

DrawStatus DrawingService::stop(uint32_t owner, int64_t nowMs, uint32_t epochS) {
  const DrawStatus s = checkOwner(owner, nowMs);
  if (s != DrawStatus::kOk) return s;
  endSession(nowMs, epochS, true);
  return DrawStatus::kOk;
}

DrawStatus DrawingService::touch(uint32_t owner, int64_t nowMs) { return checkOwner(owner, nowMs); }

DrawStatus DrawingService::packet(uint32_t owner, const uint8_t* data, size_t size, int64_t nowMs) {
  const DrawStatus s = checkOwner(owner, nowMs);
  if (s != DrawStatus::kOk) return s;
  if (!limiterAllow(nowMs)) return DrawStatus::kTooMany;
  switch (live_.apply(data, size)) {
    case DrawResult::kOk: return DrawStatus::kOk;
    case DrawResult::kDuplicate: return DrawStatus::kDuplicate;
    case DrawResult::kBadPacket: return DrawStatus::kBadPacket;
    case DrawResult::kBadSeq: return DrawStatus::kBadSeq;
    case DrawResult::kNoSession: return DrawStatus::kNoSession;
  }
  return DrawStatus::kBadPacket;
}

void DrawingService::refreshSlot(int slot) {
  DrawSlotInfo& i = infos_[slot];
  i = DrawSlotInfo();
  const int32_t size = files_.size(slot);
  if (size < 0) return;
  FileSource source(files_, slot);
  RysMeta meta;
  if (rysReadHeader(source, static_cast<uint32_t>(size), meta) != RysStatus::kOk) return;
  if (!rysNameValid(meta.name)) return;
  i.present = true;
  i.bytes = static_cast<uint32_t>(size);
  i.savedAt = meta.savedAt;
  i.crc = meta.crc;
  i.colors = meta.colors;
  i.mode = meta.mode;
  std::memcpy(i.name, meta.name, sizeof i.name);
}

void DrawingService::refreshList() {
  for (int s = 0; s <= kDrawSlots; ++s) refreshSlot(s);
}

int DrawingService::savedCount() const {
  int n = 0;
  for (int s = 1; s <= kDrawSlots; ++s) n += infos_[s].present ? 1 : 0;
  return n;
}

DrawStatus DrawingService::writeFile(int slot, const char* name, uint32_t epochS) {
  const int32_t old = files_.size(slot);
  const uint32_t room = files_.freeBytes() + (old > 0 ? static_cast<uint32_t>(old) : 0);
  if (room < kRysMaxFileBytes + kDrawFreeReserve) return DrawStatus::kNoSpace;
  if (!files_.writeBegin(slot)) return DrawStatus::kIo;
  FileSink sink(files_);
  if (!rysEncode(live_.pixels(), name, epochS, live_.scratch(), live_.scratchBytes(), sink)) {
    files_.writeAbort();
    return DrawStatus::kIo;
  }
  if (!files_.writeCommit(slot)) {
    files_.writeAbort();
    return DrawStatus::kIo;
  }
  live_.markClean();
  refreshSlot(slot);
  if (slot == pinnedSlot_ && pinned_.hasCanvas()) std::memcpy(pinned_.writablePixels(), live_.pixels(), kDrawCanvasBytes);
  return DrawStatus::kOk;
}

DrawStatus DrawingService::save(uint32_t owner, int slot, const char* name, uint32_t epochS, int64_t nowMs, int* slotOut) {
  const DrawStatus s = checkOwner(owner, nowMs);
  if (s != DrawStatus::kOk) return s;
  if (slot < 0 || slot > kDrawSlots) return DrawStatus::kBadSlot;
  char clean[kRysNameBytes + 1];
  rysNameClean(name != nullptr ? name : "", name != nullptr ? std::strlen(name) : 0, clean, sizeof clean);
  if (!rysNameValid(clean)) return DrawStatus::kBadName;
  if (slot == 0) {
    for (int i = 1; i <= kDrawSlots && slot == 0; ++i) {
      if (!infos_[i].present) slot = i;
    }
    if (slot == 0) return DrawStatus::kFull;
  }
  const DrawStatus w = writeFile(slot, clean, epochS);
  if (w == DrawStatus::kOk && slotOut != nullptr) *slotOut = slot;
  return w;
}

DrawStatus DrawingService::open(uint32_t owner, int slot, int64_t nowMs) {
  const DrawStatus s = checkOwner(owner, nowMs);
  if (s != DrawStatus::kOk) return s;
  if (!slotOk(slot)) return DrawStatus::kBadSlot;
  if (!infos_[slot].present) return DrawStatus::kNotFound;
  FileSource source(files_, slot);
  const RysStatus r = rysDecode(source, infos_[slot].bytes, live_.writablePixels());
  if (r == RysStatus::kIo) return DrawStatus::kIo;
  if (r != RysStatus::kOk) return DrawStatus::kCorrupt;
  live_.afterExternalLoad();
  return DrawStatus::kOk;
}

DrawStatus DrawingService::remove(uint32_t owner, int slot) {
  if (!slotOk(slot)) return DrawStatus::kBadSlot;
  if (owner_ != 0 && owner_ != owner) return DrawStatus::kBusy;
  if (!infos_[slot].present && files_.size(slot) < 0) return DrawStatus::kNotFound;
  if (!files_.remove(slot)) return DrawStatus::kIo;
  refreshSlot(slot);
  if (slot == pinnedSlot_) unpin();
  return DrawStatus::kOk;
}

DrawStatus DrawingService::pin(int slot) {
  if (!slotOk(slot)) return DrawStatus::kBadSlot;
  if (!infos_[slot].present) return DrawStatus::kNotFound;
  if (!pinned_.beginCanvasOnly(hasAlloc_ ? &alloc_ : nullptr)) return DrawStatus::kNoMemory;
  FileSource source(files_, slot);
  const RysStatus r = rysDecode(source, infos_[slot].bytes, pinned_.writablePixels());
  if (r != RysStatus::kOk) {
    if (pinnedSlot_ < 0) pinned_.end();
    return r == RysStatus::kIo ? DrawStatus::kIo : DrawStatus::kCorrupt;
  }
  if (pinnedSlot_ != slot) pinChanged_ = true;
  pinnedSlot_ = slot;
  return DrawStatus::kOk;
}

void DrawingService::unpin() {
  if (pinnedSlot_ >= 0) pinChanged_ = true;
  pinnedSlot_ = -1;
  pinned_.end();
}

void DrawingService::tick(int64_t nowMs, uint32_t epochS, bool liveShown) {
  if (owner_ != 0 && nowMs - lastActivityMs_ >= kDrawIdleMs) endSession(nowMs, epochS, true);
  if (owner_ == 0 && live_.hasCanvas() && !liveShown) live_.end();
}

void DrawingService::listJson(std::string& out) {
  out.clear();
  char text[160];
  std::snprintf(text, sizeof text, "{\"max\":%d,\"wolne\":%u,\"pin\":%d,\"sesja\":%d,\"r\":[", kDrawSlots,
                static_cast<unsigned>(files_.freeBytes()), pinnedSlot_, owner_ != 0 ? 1 : 0);
  out += text;
  bool first = true;
  for (int s = 0; s <= kDrawSlots; ++s) {
    const DrawSlotInfo& i = infos_[s];
    if (!i.present) continue;
    std::snprintf(text, sizeof text, "%s{\"n\":%d,\"nazwa\":\"%s\",\"b\":%u,\"k\":%u,\"m\":%u,\"t\":%u,\"c\":\"%08x\"}", first ? "" : ",", s,
                  i.name, static_cast<unsigned>(i.bytes), static_cast<unsigned>(i.colors), static_cast<unsigned>(i.mode),
                  static_cast<unsigned>(i.savedAt), static_cast<unsigned>(i.crc));
    out += text;
    first = false;
  }
  out += "]}";
}

}  // namespace fw
}  // namespace tablica
