#include "alarmy_zapis.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "civil_time.h"
#include "napis_zapis.h"  // queryValue, queryNumber
#include "plan_zapis.h"   // crc16

namespace tablica {
namespace fw {
namespace {

constexpr uint8_t kVersion = 1;
constexpr size_t kEntrySize = 10;

void putFloat(uint8_t* out, float value) {
  uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof bits);
  for (int b = 0; b < 4; ++b) out[b] = static_cast<uint8_t>((bits >> (8 * b)) & 0xFF);
}

float getFloat(const uint8_t* data) {
  uint32_t bits = 0;
  for (int b = 0; b < 4; ++b) bits |= static_cast<uint32_t>(data[b]) << (8 * b);
  float value = 0;
  std::memcpy(&value, &bits, sizeof value);
  return value;
}

int minuteOfDay(int64_t ms) {
  const LocalTime t = toWarsaw(ms);
  return t.hour * 60 + t.minute;
}

void putTime(std::string& out, int minute) {
  char text[16] = {};
  const unsigned m = static_cast<unsigned>(minute < 0 ? 0 : minute) % 1440u;
  std::snprintf(text, sizeof text, "%02u:%02u", m / 60u, m % 60u);
  out += text;
}

void putInt(std::string& out, int value) {
  char text[16] = {};
  std::snprintf(text, sizeof text, "%d", value);
  out += text;
}

// Liczba do JSON z 7 cyframi znaczącymi (tyle ma float), null dla braku.
void putNumber(std::string& out, double value, bool present) {
  if (!present || !std::isfinite(value)) {
    out += "null";
    return;
  }
  char text[32] = {};
  std::snprintf(text, sizeof text, "%.7g", value);
  out += text;
}

}  // namespace

size_t encodeAlarmBlob(const AlarmConfig& config, uint8_t* out, size_t cap) {
  if (cap < kAlarmBlobMax) return 0;
  size_t at = 4;
  uint8_t count = 0;
  for (int id = 0; id < kAlarmItems; ++id) {
    const AlarmThreshold& t = config.item[id];
    if (!alarmConfigured(t) || !alarmThresholdValid(t)) continue;
    out[at] = static_cast<uint8_t>(id);
    out[at + 1] = static_cast<uint8_t>((t.value[kAlarmUpper] > 0 ? 1 : 0) | (t.value[kAlarmLower] > 0 ? 2 : 0));
    putFloat(out + at + 2, t.value[kAlarmUpper]);
    putFloat(out + at + 6, t.value[kAlarmLower]);
    at += kEntrySize;
    ++count;
  }
  if (count == 0) return 0;
  out[0] = kVersion;
  out[1] = count;
  out[2] = out[3] = 0;
  const uint16_t crc = crc16(out, at);
  out[at] = static_cast<uint8_t>(crc >> 8);
  out[at + 1] = static_cast<uint8_t>(crc & 0xFF);
  return at + 2;
}

bool decodeAlarmBlob(const uint8_t* data, size_t size, AlarmConfig& out) {
  if (size < 6 || size > kAlarmBlobMax) return false;
  const uint16_t stored = static_cast<uint16_t>((data[size - 2] << 8) | data[size - 1]);
  if (crc16(data, size - 2) != stored || data[0] != kVersion) return false;
  const size_t count = data[1];
  if (count > static_cast<size_t>(kAlarmItems) || size != 4 + count * kEntrySize + 2) return false;
  AlarmConfig config;
  for (size_t i = 0; i < count; ++i) {
    const uint8_t* entry = data + 4 + i * kEntrySize;
    const int id = entry[0];
    if (id >= kAlarmItems) return false;
    AlarmThreshold t;
    if ((entry[1] & 1) != 0) t.value[kAlarmUpper] = getFloat(entry + 2);
    if ((entry[1] & 2) != 0) t.value[kAlarmLower] = getFloat(entry + 6);
    if (!alarmThresholdValid(t)) return false;
    config.item[id] = t;
  }
  out = config;
  return true;
}

bool parseThreshold(std::string_view text, float& out) {
  out = 0;
  if (text.empty()) return true;
  if (text.size() > 15) return false;
  double value = 0, scale = 1;
  bool dot = false, digit = false;
  for (const char c : text) {
    if (c == '.' && !dot) {
      dot = true;
    } else if (c >= '0' && c <= '9') {
      digit = true;
      value = value * 10 + (c - '0');
      if (dot) scale *= 10;
    } else {
      return false;
    }
  }
  const double exact = value / scale;  // zakres w double: float zaokrągla 1000000001 do 1e9
  if (!digit || !(exact > 0) || exact > 1e9) return false;
  out = static_cast<float>(exact);
  return true;
}

AlarmCommand applyAlarmCommand(std::string_view query, AlarmConfig& config, AlarmState& state, const char*& error) {
  error = "";
  char name[16] = {};
  if (queryValue(query, "c", name, sizeof name) < 0) return AlarmCommand::kNotMine;
  const std::string_view command(name);
  if (command != "alarm" && command != "alarmkasuj" && command != "alarmusun") return AlarmCommand::kNotMine;
  const auto fail = [&error](const char* reason) {
    error = reason;
    return AlarmCommand::kError;
  };
  long long id = -1;
  if (!queryNumber(query, "n", -1, id) || id < 0 || id >= kAlarmItems) return fail("zly numer pozycji");
  const int item = static_cast<int>(id);
  if (command == "alarmkasuj") {
    return silenceAlarm(state, item) ? AlarmCommand::kDone : fail("ten alarm nie jest wywolany");
  }
  if (command == "alarmusun") {
    setAlarmThreshold(config, state, item, AlarmThreshold());
    return AlarmCommand::kSave;
  }
  AlarmThreshold t;
  static const char* const keys[2] = {"g", "d"};
  for (int s = 0; s < 2; ++s) {
    char text[20] = {};
    const int n = queryValue(query, keys[s], text, sizeof text);
    // Brak parametru to brak progu; parametr za długi albo źle zakodowany to błąd.
    long long unused = 0;
    if (n < 0 && !queryNumber(query, keys[s], 0, unused)) return fail("zly prog");
    if (n > 0 && !parseThreshold(std::string_view(text, static_cast<size_t>(n)), t.value[s])) return fail("zly prog");
  }
  long long save = 0;
  if (!queryNumber(query, "zap", 0, save)) return fail("zla wartosc zap");
  if (!setAlarmThreshold(config, state, item, t)) return fail("prog dolny musi byc ponizej gornego");
  return save == 1 ? AlarmCommand::kSave : AlarmCommand::kDone;
}

void alarmsJsonInto(std::string& out, const AlarmConfig& config, const AlarmState& state) {
  out.clear();
  out += "{\"p\":[";
  bool first = true;
  for (int id = 0; id < kAlarmItems; ++id) {
    const AlarmThreshold& t = config.item[id];
    if (!alarmConfigured(t)) continue;
    if (!first) out += ',';
    first = false;
    out += "{\"n\":";
    putInt(out, id);
    out += ",\"g\":";
    putNumber(out, static_cast<double>(t.value[kAlarmUpper]), t.value[kAlarmUpper] > 0);
    out += ",\"d\":";
    putNumber(out, static_cast<double>(t.value[kAlarmLower]), t.value[kAlarmLower] > 0);
    out += ",\"sg\":";
    putInt(out, static_cast<int>(state.side[id][kAlarmUpper].phase));
    out += ",\"sd\":";
    putInt(out, static_cast<int>(state.side[id][kAlarmLower].phase));
    static const char* const keys[2] = {",\"og\":\"", "\",\"od\":\""};
    for (int s = 0; s < 2; ++s) {
      out += keys[s];
      if (state.side[id][s].phase == AlarmPhase::kTriggered) putTime(out, minuteOfDay(state.side[id][s].sinceMs));
    }
    out += "\"}";
  }
  out += "],\"ceny\":[";
  for (int id = 0; id < kAlarmItems; ++id) {
    const AlarmQuote& q = state.quote[id];
    if (id > 0) out += ',';
    out += '[';
    putNumber(out, q.value, q.known);
    out += ',';
    putInt(out, q.decimals);
    out += ',';
    putInt(out, q.stale ? 1 : 0);
    out += ",\"";
    if (q.month > 0) {
      char date[12] = {};
      std::snprintf(date, sizeof date, "%02u.%02u", static_cast<unsigned>(q.day) % 100u, static_cast<unsigned>(q.month) % 100u);
      out += date;
    }
    out += "\"]";
  }
  out += "]}";
}

void fillAlarmStatus(const AlarmConfig& config, const AlarmState& state, AlarmStatus& out) {
  out.configured = static_cast<uint8_t>(alarmConfiguredCount(config));
  out.paused = static_cast<uint8_t>(alarmPausedCount(config, state));
  out.count = 0;
  for (int id = 0; id < kAlarmItems; ++id) {
    int newest = -1;
    for (int s = 0; s < 2; ++s) {
      if (state.side[id][s].phase != AlarmPhase::kTriggered || !(config.item[id].value[s] > 0)) continue;
      if (newest < 0 || state.side[id][s].sinceMs > state.side[id][newest].sinceMs) newest = s;
    }
    if (newest < 0) continue;
    AlarmStatus::Entry& e = out.item[out.count++];
    e.id = static_cast<uint8_t>(id);
    e.upper = newest == kAlarmUpper;
    e.stale = state.quote[id].stale;
    e.minute = static_cast<uint16_t>(minuteOfDay(state.side[id][newest].sinceMs));
  }
}

void appendAlarmStatus(std::string& out, const AlarmStatus& status) {
  out += ",\"alarmN\":";
  putInt(out, status.configured);
  out += ",\"alarmW\":";
  putInt(out, status.paused);
  out += ",\"alarmy\":[";
  for (int i = 0; i < status.count && i < kAlarmItems; ++i) {
    const AlarmStatus::Entry& e = status.item[i];
    if (i > 0) out += ',';
    out += "{\"n\":";
    putInt(out, e.id);
    out += ",\"k\":";
    putInt(out, e.upper ? 1 : 0);
    out += ",\"od\":\"";
    putTime(out, e.minute);
    out += "\",\"st\":";
    putInt(out, e.stale ? 1 : 0);
    out += '}';
  }
  out += ']';
}

}  // namespace fw
}  // namespace tablica
