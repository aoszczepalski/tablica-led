#pragma once
// Plik rysunku .rys (C11 Rysowanie, docs/18_rysowanie.md): nagłówek 48 B z CRC32 danych, potem paleta + przebiegi RLE
// albo surowy RGB. Kodek jest strumieniowy: pisze przez ByteSink i czyta przez ByteSource (plik w LittleFS na tablicy,
// pamięć w testach), nie tworzy żadnych bloków poza podanym buforem roboczym i małymi tablicami na stosie.
//
// Układ nagłówka (little endian): 0-3 "RYS1", 4 wersja (1), 5 tryb (0 surowy RGB, 1 paleta + RLE), 6-7 szerokość (128),
// 8-9 wysokość (64), 10-11 liczba kolorów palety (tryb 1), 12-15 długość danych, 16-19 CRC32 danych, 20-23 czas zapisu
// (sekundy Unix, 0: nieznany), 24-47 nazwa UTF-8 dopełniona zerami (do 24 B i do 16 znaków).
// Dane trybu 1: paleta (3 B na kolor, najwyżej 256), potem pary (indeks palety, długość przebiegu 1-255) po kolei po
// wierszach. Dane trybu 0: 24 576 B (RGB wiersz po wierszu).
#include <cstddef>
#include <cstdint>

#include "framebuffer.h"

namespace tablica {

constexpr size_t kRysHeaderBytes = 48;
constexpr size_t kRysNameBytes = 24;
constexpr int kRysNameChars = 16;
constexpr size_t kRysRawBytes = static_cast<size_t>(kWidth) * kHeight * 3;       // 24 576
constexpr size_t kRysMaxFileBytes = kRysHeaderBytes + kRysRawBytes;             // 24 624
constexpr size_t kRysScratchBytes = 4096;  // bufor roboczy kodowania (tablica haszująca i paleta), w PSRAM
constexpr uint8_t kRysVersion = 1;

uint32_t crc32Update(uint32_t state, const uint8_t* data, size_t size);  // zacznij od 0, wynik to CRC32 (zlib)

struct RysMeta {
  uint8_t mode = 0;      // 0 surowy, 1 paleta + RLE
  uint16_t colors = 0;   // kolory palety (tylko tryb 1)
  uint32_t dataLen = 0;  // bajty po nagłówku
  uint32_t crc = 0;      // CRC32 danych z nagłówka
  uint32_t savedAt = 0;  // sekundy Unix, 0: nieznany
  char name[kRysNameBytes + 1] = {};
};

class ByteSink {
 public:
  virtual bool put(const uint8_t* data, size_t size) = 0;

 protected:
  ~ByteSink() = default;
};

class ByteSource {
 public:
  // Czyta dokładnie `size` bajtów od `offset`; false przy braku danych.
  virtual bool readAt(uint32_t offset, uint8_t* dst, size_t size) = 0;

 protected:
  ~ByteSource() = default;
};

enum class RysStatus : uint8_t { kOk, kTooShort, kBadMagic, kBadVersion, kBadHeader, kBadCrc, kBadData, kIo };

// Koduje płótno 128x64 do sinka (nagłówek i dane). `scratch` (>= kRysScratchBytes) służy do liczenia kolorów. Dwa przejścia
// po płótnie: pierwsze liczy długość i CRC, drugie pisze. false: błąd zapisu albo zły argument.
bool rysEncode(const Rgb* pixels, const char* name, uint32_t savedAt, uint8_t* scratch, size_t scratchSize, ByteSink& sink);

// Tylko nagłówek (np. do listy rysunków). fileSize: rozmiar całego pliku.
RysStatus rysReadHeader(ByteSource& source, uint32_t fileSize, RysMeta& meta);

// Sprawdza cały plik (nagłówek, CRC, kształt danych) i dopiero wtedy wpisuje obraz do `out` (kRysRawBytes bajtów, 8192 diody).
// Przy błędzie `out` zostaje bez zmian.
RysStatus rysDecode(ByteSource& source, uint32_t fileSize, Rgb* out);

// Czy nazwa jest dozwolona: 1-16 znaków UTF-8 (poprawny zapis), do 24 B, bez sterujących, cudzysłowu i ukośnika odwrotnego
// (nazwa idzie do JSON bez zamiany znaków).
bool rysNameValid(const char* name);
// Obcina nazwę do dozwolonej długości (znaki i bajty) i zamienia niedozwolone znaki na spację. Zwraca długość w bajtach.
size_t rysNameClean(const char* in, size_t inSize, char* out, size_t outSize);

}  // namespace tablica
