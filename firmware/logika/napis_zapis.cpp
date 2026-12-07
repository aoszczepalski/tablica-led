#include "napis_zapis.h"

#include <cstdio>
#include <cstring>

#include "plan_zapis.h"  // crc16

namespace tablica {
namespace fw {
namespace {

constexpr uint8_t kVersion = 1;

size_t appendCrc(uint8_t* out, size_t length) {
  const uint16_t crc = crc16(out, length);
  out[length] = static_cast<uint8_t>(crc >> 8);
  out[length + 1] = static_cast<uint8_t>(crc & 0xFF);
  return length + 2;
}

bool crcOk(const uint8_t* data, size_t size) {
  if (size < 4) return false;
  const uint16_t stored = static_cast<uint16_t>((data[size - 2] << 8) | data[size - 1]);
  return crc16(data, size - 2) == stored && data[0] == kVersion;
}

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

void putNumber(std::string& out, long long value) {
  char buffer[24] = {};
  std::snprintf(buffer, sizeof buffer, "%lld", value);
  out += buffer;
}

}  // namespace

size_t encodeTextBlob(const CustomText& text, uint8_t* out, size_t cap) {
  if (cap < kTextBlobMax || text.text[0] == '\0' || !customTextValid(text)) return 0;
  const size_t n = std::strlen(text.text);
  out[0] = kVersion;
  out[1] = text.color;
  out[2] = static_cast<uint8_t>(n);
  std::memcpy(out + 3, text.text, n);
  return appendCrc(out, 3 + n);
}

bool decodeTextBlob(const uint8_t* data, size_t size, CustomText& out) {
  if (size > kTextBlobMax || !crcOk(data, size) || size < 5) return false;
  const size_t n = data[2];
  if (n > static_cast<size_t>(kCustomTextMax) || size != 3 + n + 2) return false;
  CustomText text;
  text.color = data[1];
  std::memcpy(text.text, data + 3, n);
  if (!customTextValid(text) || std::strlen(text.text) != n) return false;
  out = text;
  return true;
}

size_t encodeCountdownBlob(const CustomContent& content, uint8_t* out, size_t cap) {
  if (cap < kCountdownBlobMax) return 0;
  size_t at = 2;
  uint8_t count = 0;
  for (int i = 0; i < kCountdownSlots; ++i) {
    const Countdown& c = content.countdowns[i];
    if (c.name[0] == '\0' || !countdownValid(c)) continue;
    const size_t n = std::strlen(c.name);
    out[at++] = static_cast<uint8_t>(i);
    out[at++] = c.color;
    out[at++] = c.strip ? 1 : 0;
    const uint32_t day = static_cast<uint32_t>(c.day);
    for (int b = 0; b < 4; ++b) out[at++] = static_cast<uint8_t>((day >> (8 * b)) & 0xFF);
    out[at++] = static_cast<uint8_t>(n);
    std::memcpy(out + at, c.name, n);
    at += n;
    ++count;
  }
  if (count == 0) return 0;
  out[0] = kVersion;
  out[1] = count;
  return appendCrc(out, at);
}

bool decodeCountdownBlob(const uint8_t* data, size_t size, CustomContent& out) {
  if (size > kCountdownBlobMax || !crcOk(data, size)) return false;
  const size_t end = size - 2;
  const int count = data[1];
  if (count > kCountdownSlots) return false;
  Countdown slots[kCountdownSlots];
  size_t at = 2;
  for (int i = 0; i < count; ++i) {
    if (at + 8 > end) return false;
    const int slot = data[at];
    const size_t n = data[at + 7];
    if (slot >= kCountdownSlots || n == 0 || n > static_cast<size_t>(kCountdownNameMax) || at + 8 + n > end) return false;
    Countdown c;
    c.color = data[at + 1];
    c.strip = (data[at + 2] & 1) != 0;
    uint32_t day = 0;
    for (int b = 0; b < 4; ++b) day |= static_cast<uint32_t>(data[at + 3 + static_cast<size_t>(b)]) << (8 * b);
    c.day = static_cast<int32_t>(day);
    std::memcpy(c.name, data + at + 8, n);
    if (!countdownValid(c) || std::strlen(c.name) != n) return false;
    slots[slot] = c;
    at += 8 + n;
  }
  if (at != end) return false;
  for (int i = 0; i < kCountdownSlots; ++i) out.countdowns[i] = slots[i];
  return true;
}

int queryValue(std::string_view query, std::string_view key, char* out, size_t cap) {
  if (cap == 0) return -1;
  out[0] = '\0';
  size_t at = 0;
  while (at <= query.size()) {
    size_t end = query.find('&', at);
    if (end == std::string_view::npos) end = query.size();
    const std::string_view pair = query.substr(at, end - at);
    const size_t eq = pair.find('=');
    if (eq != std::string_view::npos && pair.substr(0, eq) == key) {
      const std::string_view raw = pair.substr(eq + 1);
      size_t n = 0;
      for (size_t i = 0; i < raw.size(); ++i) {
        char c = raw[i];
        if (c == '%') {
          if (i + 2 >= raw.size()) return -1;
          const int high = hexDigit(raw[i + 1]), low = hexDigit(raw[i + 2]);
          if (high < 0 || low < 0 || (high == 0 && low == 0)) return -1;
          c = static_cast<char>(high * 16 + low);
          i += 2;
        }
        if (n + 1 >= cap) return -1;
        out[n++] = c;
      }
      out[n] = '\0';
      return static_cast<int>(n);
    }
    at = end + 1;
  }
  return -1;
}

bool queryNumber(std::string_view query, std::string_view key, long long fallback, long long& out) {
  char text[24] = {};
  out = fallback;
  const int n = queryValue(query, key, text, sizeof text);
  if (n < 0) {
    // Brak parametru to wartość domyślna; parametr obecny, ale za długi, to błąd.
    size_t at = 0;
    while (at <= query.size()) {
      size_t end = query.find('&', at);
      if (end == std::string_view::npos) end = query.size();
      const std::string_view pair = query.substr(at, end - at);
      if (pair.size() > key.size() && pair.substr(0, key.size()) == key && pair[key.size()] == '=') return false;
      at = end + 1;
    }
    return true;
  }
  if (n == 0) return true;
  if (n > 12) return false;
  long long value = 0;
  int i = text[0] == '-' ? 1 : 0;
  if (i == n) return false;
  for (; i < n; ++i) {
    if (text[i] < '0' || text[i] > '9') return false;
    value = value * 10 + (text[i] - '0');
  }
  out = text[0] == '-' ? -value : value;
  return true;
}

ContentChange applyContentCommand(std::string_view query, int64_t nowMs, CustomContent& content, const char*& error) {
  error = "";
  char name[16] = {};
  if (queryValue(query, "c", name, sizeof name) < 0) return ContentChange::kNotMine;
  const std::string_view command(name);
  const auto fail = [&error](const char* reason) {
    error = reason;
    return ContentChange::kError;
  };
  if (command == "napiskasuj") {
    content.text = CustomText();
    return ContentChange::kText;
  }
  if (command == "napis") {
    char text[kCustomTextMax + 2] = {};
    const int n = queryValue(query, "t", text, sizeof text);
    if (n <= 0) return fail("brak napisu albo dluzszy niz 40 znakow");
    if (!isNormalizedText(std::string_view(text, static_cast<size_t>(n)), kCustomTextMax)) return fail("znak spoza czcionki tablicy");
    long long color = 0;
    if (!queryNumber(query, "kol", 0, color) || color < 0 || color >= kCustomColors) return fail("zly kolor");
    CustomText next;
    std::memcpy(next.text, text, static_cast<size_t>(n));
    next.color = static_cast<uint8_t>(color);
    content.text = next;
    return ContentChange::kText;
  }
  if (command != "odlicz" && command != "odliczkasuj") return ContentChange::kNotMine;
  long long slot = -1;
  if (!queryNumber(query, "n", -1, slot) || slot < 0 || slot >= kCountdownSlots) return fail("zly numer odliczania");
  if (command == "odliczkasuj") {
    content.countdowns[slot] = Countdown();
    return ContentChange::kCountdowns;
  }
  char label[kCountdownNameMax + 2] = {};
  const int n = queryValue(query, "t", label, sizeof label);
  if (n <= 0) return fail("brak nazwy albo dluzsza niz 16 znakow");
  if (!isNormalizedText(std::string_view(label, static_cast<size_t>(n)), kCountdownNameMax)) return fail("znak spoza czcionki tablicy");
  long long ymd = 0, color = 0, strip = 1;
  int32_t day = 0;
  if (!queryNumber(query, "d", 0, ymd) || !dayFromYmd(ymd, day)) return fail("zla data");
  const int64_t left = static_cast<int64_t>(day) - warsawDay(nowMs);
  if (left < 0) return fail("data w przeszlosci");
  if (left > kCountdownMaxDays) return fail("data dalej niz 9999 dni");
  if (!queryNumber(query, "kol", 0, color) || color < 0 || color >= kCustomColors) return fail("zly kolor");
  if (!queryNumber(query, "pasek", 1, strip) || strip < 0 || strip > 1) return fail("zla wartosc pasek");
  Countdown next;
  std::memcpy(next.name, label, static_cast<size_t>(n));
  next.day = day;
  next.color = static_cast<uint8_t>(color);
  next.strip = strip == 1;
  content.countdowns[slot] = next;
  return ContentChange::kCountdowns;
}

void appendContentStatus(std::string& out, const CustomContent& content, int64_t stripUntilMs, int64_t nowMs) {
  // Napisy są znormalizowane (bez cudzysłowu i ukośnika wstecznego), więc idą do JSON bez zamiany znaków.
  out += ",\"napis\":\"";
  if (customTextValid(content.text)) out += content.text.text;
  out += "\",\"napisKol\":";
  putNumber(out, content.text.color);
  out += ",\"napisPasek\":";
  putNumber(out, content.text.text[0] != '\0' && stripUntilMs > nowMs ? stripUntilMs : 0);
  out += ",\"odl\":[";
  bool first = true;
  for (int i = 0; i < kCountdownSlots; ++i) {
    const Countdown& c = content.countdowns[i];
    int days = 0;
    if (!countdownValid(c) || !countdownActive(c, nowMs, days)) continue;
    if (!first) out += ',';
    first = false;
    out += "{\"n\":";
    putNumber(out, i);
    out += ",\"t\":\"";
    out += c.name;
    out += "\",\"d\":";
    putNumber(out, ymdFromDay(c.day));
    out += ",\"k\":";
    putNumber(out, c.color);
    out += ",\"p\":";
    putNumber(out, c.strip ? 1 : 0);
    out += ",\"dni\":";
    putNumber(out, days);
    out += '}';
  }
  out += ']';
}

}  // namespace fw
}  // namespace tablica
