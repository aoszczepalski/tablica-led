#include "text_input.h"

#include <cstddef>
#include <cstdint>

namespace tablica {
namespace {

constexpr uint32_t kBadCodepoint = 0xFFFFFFFFu;

// Odwzorowanie punktu kodowego na ASCII. nullptr: znaku nie ma w tabeli (decyduje zbiór dozwolonych znaków ASCII).
const char* mapped(uint32_t cp) {
  switch (cp) {
    case 0x104: case 0x105: case 0xC0: case 0xC1: case 0xC2: case 0xC3: case 0xC4: case 0xC5:
    case 0xE0: case 0xE1: case 0xE2: case 0xE3: case 0xE4: case 0xE5: return "A";
    case 0x106: case 0x107: case 0xC7: case 0xE7: case 0x10C: case 0x10D: return "C";
    case 0x110: case 0x111: case 0xD0: case 0xF0: return "D";
    case 0x118: case 0x119: case 0xC8: case 0xC9: case 0xCA: case 0xCB: case 0xE8: case 0xE9: case 0xEA: case 0xEB:
    case 0x11A: case 0x11B: return "E";
    case 0x141: case 0x142: return "L";
    case 0x143: case 0x144: case 0xD1: case 0xF1: case 0x147: case 0x148: return "N";
    case 0xD2: case 0xD3: case 0xD4: case 0xD5: case 0xD6: case 0xD8: case 0xF2: case 0xF3: case 0xF4: case 0xF5:
    case 0xF6: case 0xF8: return "O";
    case 0x158: case 0x159: return "R";
    case 0x15A: case 0x15B: case 0x160: case 0x161: return "S";
    case 0x179: case 0x17A: case 0x17B: case 0x17C: case 0x17D: case 0x17E: return "Z";
    case 0xCC: case 0xCD: case 0xCE: case 0xCF: case 0xEC: case 0xED: case 0xEE: case 0xEF: return "I";
    case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xF9: case 0xFA: case 0xFB: case 0xFC: case 0x16E:
    case 0x16F: return "U";
    case 0xDD: case 0xFD: case 0xFF: return "Y";
    case 0xDF: return "SS";
    case 0xC6: case 0xE6: return "AE";
    case 0x2018: case 0x2019: case 0x201C: case 0x201D: case 0x201E: return "'";
    case 0x2013: case 0x2014: case 0x2212: return "-";
    case 0x2026: return "...";
    case 0xA0: case 0x9: case 0xA: case 0xD: return " ";
    default: return nullptr;
  }
}

bool allowedAscii(uint32_t cp) {
  return (cp >= 'A' && cp <= 'Z') || (cp >= '0' && cp <= '9') || cp == ' ' || cp == '!' || cp == '$' || cp == '%' ||
         cp == '&' || cp == '\'' || cp == '(' || cp == ')' || cp == '+' || cp == ',' || cp == '-' || cp == '.' ||
         cp == '/' || cp == ':';
}

// Jeden punkt kodowy UTF-8 od pozycji i. Błędny albo ucięty ciąg daje kBadCodepoint i przesuwa o jeden bajt.
uint32_t decode(std::string_view s, size_t& i) {
  const auto at = [&s](size_t k) { return static_cast<uint32_t>(static_cast<unsigned char>(s[k])); };
  const uint32_t c = at(i);
  if (c < 0x80) {
    ++i;
    return c;
  }
  size_t len = 0;
  uint32_t cp = 0;
  if (c >= 0xF0 && c < 0xF8) {
    len = 4;
    cp = c & 7u;
  } else if (c >= 0xE0 && c < 0xF0) {
    len = 3;
    cp = c & 15u;
  } else if (c >= 0xC2 && c < 0xE0) {
    len = 2;
    cp = c & 31u;
  }
  if (len == 0 || i + len > s.size()) {
    ++i;
    return kBadCodepoint;
  }
  for (size_t k = 1; k < len; ++k) {
    if ((at(i + k) & 0xC0u) != 0x80u) {
      ++i;
      return kBadCodepoint;
    }
    cp = (cp << 6) | (at(i + k) & 0x3Fu);
  }
  i += len;
  return cp;
}

}  // namespace

NormalizeResult normalizeText(std::string_view in, char* out, int limit) {
  NormalizeResult result;
  int n = 0;
  bool full = false;
  const auto put = [&](char c) {
    if (full) return;
    if (c == ' ') {
      if (n == 0 || out[n - 1] == ' ') return;  // brzeg i ciąg spacji
      if (n >= limit) return;                   // spacja na końcu pełnego bufora nie zmienia wyniku
    } else if (n >= limit) {
      full = true;
      result.truncated = true;
      return;
    }
    out[n++] = c;
  };
  size_t i = 0;
  while (i < in.size() && !full) {
    uint32_t cp = decode(in, i);
    const char* text = cp == kBadCodepoint ? nullptr : mapped(cp);
    if (text != nullptr) {
      for (const char* p = text; *p != '\0'; ++p) put(*p);
      continue;
    }
    if (cp >= 'a' && cp <= 'z') cp -= 32;
    if (cp != kBadCodepoint && allowedAscii(cp)) put(static_cast<char>(cp));
    else result.dropped = true;
  }
  while (n > 0 && out[n - 1] == ' ') --n;
  out[n] = '\0';
  result.length = n;
  return result;
}

bool isNormalizedText(std::string_view text, int limit) {
  if (limit < 0 || limit > 255 || text.size() > static_cast<size_t>(limit)) return false;
  char buffer[256] = {};
  const NormalizeResult r = normalizeText(text, buffer, limit);
  return !r.truncated && std::string_view(buffer, static_cast<size_t>(r.length)) == text;
}

}  // namespace tablica
