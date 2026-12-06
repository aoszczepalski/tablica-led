#include "plan_zapis.h"

#include <cstdio>

#include "civil_time.h"
#include "user_plan.h"

namespace tablica {
namespace fw {
namespace {

void putNumber(std::string& out, long long value) {
  char buffer[24];
  std::snprintf(buffer, sizeof buffer, "%lld", value);
  out += buffer;
}

void putEntries(std::string& out, const UserPlan& plan, int kind) {
  out += '[';
  if (!plan.enabled) {  // plan domyślny w edytorze to jeden przedział NOTOWANIA na całą dobę
    out += "[0,0,0]";
  } else {
    for (int i = 0; i < plan.count[kind]; ++i) {
      if (i > 0) out += ',';
      const PlanEntry& e = plan.entries[kind][i];
      out += '[';
      putNumber(out, e.start);
      out += ',';
      putNumber(out, e.code);
      out += ',';
      putNumber(out, e.flags);
      out += ']';
    }
  }
  out += ']';
}

void putMoment(std::string& out, const PlanMoment& moment) {
  out += "{\"ekran\":";
  putNumber(out, static_cast<int>(moment.screen));
  out += ",\"wiersz\":";
  putNumber(out, moment.row);
  out += ",\"od\":";
  putNumber(out, moment.startMs);
  out += ",\"do\":";
  putNumber(out, moment.endMs);
  out += '}';
}

int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

}  // namespace

uint16_t crc16(const uint8_t* data, size_t size) {
  uint32_t crc = 0xFFFF;
  for (size_t i = 0; i < size; ++i) {
    crc ^= static_cast<uint32_t>(data[i]) << 8;
    for (int bit = 0; bit < 8; ++bit) crc = (crc & 0x8000u) != 0 ? ((crc << 1) ^ 0x1021u) & 0xFFFFu : (crc << 1) & 0xFFFFu;
  }
  return static_cast<uint16_t>(crc);
}

size_t encodePlanPayload(const UserPlan& plan, uint8_t* out, size_t cap) {
  if (!plan.enabled || !planValid(plan) || cap < kPlanPayloadMax) return 0;
  size_t at = 0;
  out[at++] = kPlanFormatVersion;
  out[at++] = plan.holidayF5 ? 1 : 0;
  out[at++] = plan.count[0];
  out[at++] = plan.count[1];
  for (int kind = 0; kind < 2; ++kind) {
    for (int i = 0; i < plan.count[kind]; ++i) {
      out[at++] = plan.entries[kind][i].start;
      out[at++] = plan.entries[kind][i].code;
      out[at++] = plan.entries[kind][i].flags;
    }
  }
  return at;
}

size_t encodePlanBlob(const UserPlan& plan, uint8_t* out, size_t cap) {
  if (cap < kPlanBlobMax) return 0;
  const size_t payload = encodePlanPayload(plan, out, cap);
  if (payload == 0) return 0;
  const uint16_t crc = crc16(out, payload);
  out[payload] = static_cast<uint8_t>(crc >> 8);
  out[payload + 1] = static_cast<uint8_t>(crc & 0xFF);
  return payload + 2;
}

PlanDecode decodePlanPayload(const uint8_t* data, size_t size, UserPlan& out) {
  if (size < kPlanHeaderBytes) return PlanDecode::kBadLength;
  if (data[0] != kPlanFormatVersion) return PlanDecode::kBadVersion;
  const int workdays = data[2], weekend = data[3];
  if (workdays > kPlanMaxEntries || weekend > kPlanMaxEntries) return PlanDecode::kInvalid;
  if (size != kPlanHeaderBytes + 3u * static_cast<size_t>(workdays + weekend)) return PlanDecode::kBadLength;
  UserPlan plan;
  plan.enabled = true;
  plan.holidayF5 = (data[1] & 1) != 0;
  plan.count[0] = data[2];
  plan.count[1] = data[3];
  size_t at = kPlanHeaderBytes;
  for (int kind = 0; kind < 2; ++kind) {
    for (int i = 0; i < plan.count[kind]; ++i) {
      plan.entries[kind][i].start = data[at];
      plan.entries[kind][i].code = data[at + 1];
      plan.entries[kind][i].flags = data[at + 2];
      at += 3;
    }
  }
  if (!planValid(plan)) return PlanDecode::kInvalid;
  out = plan;
  return PlanDecode::kOk;
}

PlanDecode decodePlanBlob(const uint8_t* data, size_t size, UserPlan& out) {
  if (size < kPlanHeaderBytes + 2) return PlanDecode::kBadLength;
  const uint16_t stored = static_cast<uint16_t>((data[size - 2] << 8) | data[size - 1]);
  if (crc16(data, size - 2) != stored) return PlanDecode::kBadCrc;
  return decodePlanPayload(data, size - 2, out);
}

PlanDecode decodePlanHex(std::string_view hex, UserPlan& out) {
  while (!hex.empty() && (hex.back() == '\n' || hex.back() == '\r' || hex.back() == ' ' || hex.back() == '\t')) hex.remove_suffix(1);
  if (hex.size() > kPlanHexMax || hex.size() % 2 != 0 || hex.empty()) return PlanDecode::kBadHex;
  uint8_t bytes[kPlanPayloadMax];
  for (size_t i = 0; i < hex.size(); i += 2) {
    const int high = hexValue(hex[i]), low = hexValue(hex[i + 1]);
    if (high < 0 || low < 0) return PlanDecode::kBadHex;
    bytes[i / 2] = static_cast<uint8_t>(high * 16 + low);
  }
  return decodePlanPayload(bytes, hex.size() / 2, out);
}

const char* planDecodeText(PlanDecode result) {
  switch (result) {
    case PlanDecode::kOk: return "ok";
    case PlanDecode::kBadLength: return "zla dlugosc planu";
    case PlanDecode::kBadVersion: return "nieznana wersja planu";
    case PlanDecode::kBadCrc: return "uszkodzony zapis planu";
    case PlanDecode::kInvalid: return "plan niepoprawny (ekran niedozwolony, granice albo liczba przedzialow)";
    case PlanDecode::kBadHex: return "zla tresc polecenia";
  }
  return "blad";
}

void planJsonInto(std::string& out, const Settings& settings, bool preview, uint32_t version, int64_t nowMs,
                  const ChoiceAvailability& avail) {
  out.clear();
  if (out.capacity() < kPlanJsonCapacity) out.reserve(kPlanJsonCapacity);
  const UserPlan& plan = settings.schedule.plan;
  out += "{\"wlasny\":";
  out += plan.enabled ? "true" : "false";
  out += ",\"podglad\":";
  out += preview ? "true" : "false";
  out += ",\"wersja\":";
  putNumber(out, version);
  out += ",\"swieta\":";
  out += plan.holidayF5 ? "true" : "false";
  out += ",\"rob\":";
  putEntries(out, plan, 0);
  out += ",\"wek\":";
  putEntries(out, plan, 1);
  out += ",\"teraz\":";
  putMoment(out, planMomentAt(settings, nowMs, avail));
  out += ",\"zaGodzine\":";
  putMoment(out, planMomentAt(settings, nowMs + 60 * kMinuteMs, avail));
  out += ",\"nastepna\":";
  PlanMoment next;
  if (planNextChange(settings, nowMs, avail, next)) putMoment(out, next);
  else out += "null";
  out += '}';
}

}  // namespace fw
}  // namespace tablica
