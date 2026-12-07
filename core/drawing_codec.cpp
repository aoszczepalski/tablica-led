#include "drawing_codec.h"

#include <cstring>

namespace tablica {
namespace {

constexpr size_t kPixels = static_cast<size_t>(kWidth) * kHeight;
constexpr size_t kChunk = 256;
constexpr uint32_t kEmpty = 0xFFFFFFFFu;
constexpr size_t kSlots = 512;  // tablica haszująca kolorów (najwyżej 256 różnych)

void put16(uint8_t* p, uint32_t v) {
  p[0] = static_cast<uint8_t>(v & 0xFF);
  p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}
void put32(uint8_t* p, uint32_t v) {
  put16(p, v & 0xFFFF);
  put16(p + 2, v >> 16);
}
uint32_t get16(const uint8_t* p) { return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8); }
uint32_t get32(const uint8_t* p) { return get16(p) | (get16(p + 2) << 16); }

uint32_t pack(Rgb c) { return (static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | c.b; }

// Paleta zbudowana w buforze roboczym: tablica haszująca kolor -> indeks i lista kolorów.
struct Palette {
  uint32_t* keys;
  uint8_t* index;
  uint8_t* colors;  // 3 B na kolor
  int count = 0;

  explicit Palette(uint8_t* scratch)
      : keys(reinterpret_cast<uint32_t*>(scratch)),
        index(scratch + kSlots * sizeof(uint32_t)),
        colors(scratch + kSlots * sizeof(uint32_t) + kSlots) {
    for (size_t i = 0; i < kSlots; ++i) keys[i] = kEmpty;
  }
  // Indeks koloru, dopisuje nowy; -1, gdy kolorów jest więcej niż 256.
  int find(Rgb c) {
    const uint32_t key = pack(c);
    size_t slot = (key * 2654435761u) >> 23 & (kSlots - 1);
    for (;;) {
      if (keys[slot] == key) return index[slot];
      if (keys[slot] == kEmpty) break;
      slot = (slot + 1) & (kSlots - 1);
    }
    if (count >= 256) return -1;
    keys[slot] = key;
    index[slot] = static_cast<uint8_t>(count);
    colors[count * 3] = c.r;
    colors[count * 3 + 1] = c.g;
    colors[count * 3 + 2] = c.b;
    return count++;
  }
};

// Bufor wyjściowy: zbiera bajty i oddaje sinkowi porcjami.
class Chunker {
 public:
  explicit Chunker(ByteSink& sink) : sink_(sink) {}
  bool put(const uint8_t* data, size_t size) {
    while (size > 0 && ok_) {
      const size_t room = kChunk - used_;
      const size_t n = size < room ? size : room;
      std::memcpy(buffer_ + used_, data, n);
      used_ += n;
      data += n;
      size -= n;
      if (used_ == kChunk) flush();
    }
    return ok_;
  }
  bool finish() {
    flush();
    return ok_;
  }

 private:
  void flush() {
    if (used_ > 0 && ok_) ok_ = sink_.put(buffer_, used_);
    used_ = 0;
  }
  ByteSink& sink_;
  uint8_t buffer_[kChunk];
  size_t used_ = 0;
  bool ok_ = true;
};

// Pierwsze przejście: liczy bajty i CRC.
class CrcCounter : public ByteSink {
 public:
  bool put(const uint8_t* data, size_t size) override {
    crc = crc32Update(crc, data, size);
    bytes += static_cast<uint32_t>(size);
    return true;
  }
  uint32_t crc = 0;
  uint32_t bytes = 0;
};

// Dane (paleta i przebiegi albo surowe RGB) do sinka.
bool emitData(const Rgb* px, int mode, Palette& pal, ByteSink& sink) {
  Chunker out(sink);
  if (mode == 0) {
    out.put(reinterpret_cast<const uint8_t*>(px), kRysRawBytes);
    return out.finish();
  }
  out.put(pal.colors, static_cast<size_t>(pal.count) * 3);
  size_t i = 0;
  while (i < kPixels) {
    const int idx = pal.find(px[i]);
    size_t run = 1;
    while (i + run < kPixels && run < 255 && px[i + run] == px[i]) ++run;
    const uint8_t pair[2] = {static_cast<uint8_t>(idx), static_cast<uint8_t>(run)};
    out.put(pair, 2);
    i += run;
  }
  return out.finish();
}

}  // namespace

uint32_t crc32Update(uint32_t state, const uint8_t* data, size_t size) {
  uint32_t crc = ~state;
  for (size_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (~(crc & 1) + 1));
  }
  return ~crc;
}

bool rysNameValid(const char* name) {
  if (name == nullptr) return false;
  const size_t n = std::strlen(name);
  if (n == 0 || n > kRysNameBytes) return false;
  int chars = 0;
  for (size_t i = 0; i < n;) {
    const uint8_t c = static_cast<uint8_t>(name[i]);
    size_t len = 1;
    if (c < 0x20 || c == 0x7F || c == '"' || c == '\\') return false;
    if (c >= 0xF0) return false;  // znaki spoza BMP odrzucamy
    if (c >= 0xE0) len = 3;
    else if (c >= 0xC2) len = 2;
    else if (c >= 0x80) return false;
    if (i + len > n) return false;
    for (size_t k = 1; k < len; ++k) {
      if ((static_cast<uint8_t>(name[i + k]) & 0xC0) != 0x80) return false;
    }
    i += len;
    ++chars;
  }
  return chars >= 1 && chars <= kRysNameChars;
}

size_t rysNameClean(const char* in, size_t inSize, char* out, size_t outSize) {
  size_t used = 0;
  int chars = 0;
  if (outSize == 0) return 0;
  for (size_t i = 0; i < inSize && in[i] != '\0';) {
    const uint8_t c = static_cast<uint8_t>(in[i]);
    size_t len = 1;
    if (c >= 0xF0) len = 4;
    else if (c >= 0xE0) len = 3;
    else if (c >= 0xC2) len = 2;
    bool good = len > 1 ? i + len <= inSize && len <= 3 : c < 0x80;
    for (size_t k = 1; good && k < len; ++k) good = (static_cast<uint8_t>(in[i + k]) & 0xC0) == 0x80;
    if (!good) {  // zły bajt: spacja, idziemy o jeden
      len = 1;
    }
    if (chars >= kRysNameChars || used + (good ? len : 1) > kRysNameBytes || used + (good ? len : 1) + 1 > outSize) break;
    if (!good || c < 0x20 || c == 0x7F || c == '"' || c == '\\') {
      out[used++] = ' ';
    } else {
      std::memcpy(out + used, in + i, len);
      used += len;
    }
    i += len;
    ++chars;
  }
  out[used] = '\0';
  return used;
}

bool rysEncode(const Rgb* pixels, const char* name, uint32_t savedAt, uint8_t* scratch, size_t scratchSize, ByteSink& sink) {
  if (pixels == nullptr || scratch == nullptr || scratchSize < kRysScratchBytes || !rysNameValid(name)) return false;
  Palette pal(scratch);
  bool paletteOk = true;
  for (size_t i = 0; i < kPixels && paletteOk; ++i) paletteOk = pal.find(pixels[i]) >= 0;
  const int mode = paletteOk ? 1 : 0;
  CrcCounter counter;
  if (!emitData(pixels, mode, pal, counter)) return false;
  uint8_t header[kRysHeaderBytes] = {};
  std::memcpy(header, "RYS1", 4);
  header[4] = kRysVersion;
  header[5] = static_cast<uint8_t>(mode);
  put16(header + 6, kWidth);
  put16(header + 8, kHeight);
  put16(header + 10, mode == 1 ? static_cast<uint32_t>(pal.count) : 0u);
  put32(header + 12, counter.bytes);
  put32(header + 16, counter.crc);
  put32(header + 20, savedAt);
  std::memcpy(header + 24, name, std::strlen(name));
  if (!sink.put(header, sizeof header)) return false;
  return emitData(pixels, mode, pal, sink);
}

RysStatus rysReadHeader(ByteSource& source, uint32_t fileSize, RysMeta& meta) {
  if (fileSize < kRysHeaderBytes) return RysStatus::kTooShort;
  uint8_t h[kRysHeaderBytes];
  if (!source.readAt(0, h, sizeof h)) return RysStatus::kIo;
  if (std::memcmp(h, "RYS1", 4) != 0) return RysStatus::kBadMagic;
  if (h[4] != kRysVersion) return RysStatus::kBadVersion;
  if (h[5] > 1 || get16(h + 6) != kWidth || get16(h + 8) != kHeight) return RysStatus::kBadHeader;
  meta.mode = h[5];
  meta.colors = static_cast<uint16_t>(get16(h + 10));
  meta.dataLen = get32(h + 12);
  meta.crc = get32(h + 16);
  meta.savedAt = get32(h + 20);
  std::memcpy(meta.name, h + 24, kRysNameBytes);
  meta.name[kRysNameBytes] = '\0';
  if (meta.dataLen != fileSize - kRysHeaderBytes) return RysStatus::kBadHeader;
  if (meta.mode == 0 && meta.dataLen != kRysRawBytes) return RysStatus::kBadHeader;
  if (meta.mode == 1 && (meta.colors < 1 || meta.colors > 256 || meta.dataLen < static_cast<uint32_t>(meta.colors) * 3 + 2)) {
    return RysStatus::kBadHeader;
  }
  return RysStatus::kOk;
}

RysStatus rysDecode(ByteSource& source, uint32_t fileSize, Rgb* out) {
  RysMeta meta;
  const RysStatus head = rysReadHeader(source, fileSize, meta);
  if (head != RysStatus::kOk) return head;
  uint8_t chunk[kChunk];
  // Przejście 1: CRC całych danych.
  uint32_t crc = 0;
  for (uint32_t at = 0; at < meta.dataLen;) {
    const size_t n = meta.dataLen - at < kChunk ? meta.dataLen - at : kChunk;
    if (!source.readAt(static_cast<uint32_t>(kRysHeaderBytes) + at, chunk, n)) return RysStatus::kIo;
    crc = crc32Update(crc, chunk, n);
    at += static_cast<uint32_t>(n);
  }
  if (crc != meta.crc) return RysStatus::kBadCrc;
  if (meta.mode == 0) {
    for (size_t at = 0; at < kRysRawBytes; at += kChunk) {
      if (!source.readAt(static_cast<uint32_t>(kRysHeaderBytes + at), reinterpret_cast<uint8_t*>(out) + at, kChunk)) return RysStatus::kIo;
    }
    return RysStatus::kOk;
  }
  // Tryb 1: paleta na stosie, przebiegi czytane porcjami. Przejście 2 sprawdza kształt, przejście 3 pisze.
  uint8_t palette[256 * 3];
  const size_t paletteBytes = static_cast<size_t>(meta.colors) * 3;
  if (!source.readAt(static_cast<uint32_t>(kRysHeaderBytes), palette, paletteBytes)) return RysStatus::kIo;
  const uint32_t runBytes = meta.dataLen - static_cast<uint32_t>(paletteBytes);
  if (runBytes % 2 != 0) return RysStatus::kBadData;
  for (int pass = 0; pass < 2; ++pass) {
    size_t pixel = 0;
    for (uint32_t at = 0; at < runBytes;) {
      const size_t n = runBytes - at < kChunk ? runBytes - at : kChunk;
      if (!source.readAt(static_cast<uint32_t>(kRysHeaderBytes + paletteBytes) + at, chunk, n)) return RysStatus::kIo;
      for (size_t k = 0; k + 1 < n; k += 2) {
        const size_t idx = chunk[k], run = chunk[k + 1];
        if (idx >= meta.colors || run == 0 || pixel + run > kPixels) return RysStatus::kBadData;
        if (pass == 1) {
          const Rgb c{palette[idx * 3], palette[idx * 3 + 1], palette[idx * 3 + 2]};
          for (size_t r = 0; r < run; ++r) out[pixel + r] = c;
        }
        pixel += run;
      }
      at += static_cast<uint32_t>(n);
    }
    if (pixel != kPixels) return RysStatus::kBadData;
  }
  return RysStatus::kOk;
}

}  // namespace tablica
