#include "dziennik_awarii.h"

#include <cstdio>
#include <cstdlib>

namespace tablica {
namespace fw {

std::vector<std::string> crashLogLines(const std::string& stored) {
  std::vector<std::string> lines;
  size_t start = 0;
  while (start <= stored.size()) {
    size_t end = stored.find('\n', start);
    if (end == std::string::npos) end = stored.size();
    if (end > start) lines.push_back(stored.substr(start, end - start));
    start = end + 1;
  }
  return lines;
}

std::string crashLogKind(const std::string& entry) {
  const size_t a = entry.find(" | ");
  if (a == std::string::npos) return "";
  const size_t from = a + 3;
  size_t to = entry.find(" | ", from);
  if (to == std::string::npos) to = entry.size();
  const size_t comma = entry.find(',', from);
  if (comma != std::string::npos && comma < to) to = comma;
  return entry.substr(from, to - from);
}

std::string appendCrashLog(const std::string& stored, const std::string& entry, bool merge) {
  std::string clean;
  for (char c : entry) {
    if (clean.size() >= kCrashLogEntryMax) break;
    clean += (c == '\n' || c == '\r') ? ' ' : c;
  }
  std::vector<std::string> lines = crashLogLines(stored);
  if (!clean.empty()) {
    if (merge && !lines.empty() && !crashLogKind(clean).empty() && crashLogKind(lines.back()) == crashLogKind(clean)) {
      lines.back() = clean;
    } else {
      lines.push_back(clean);
    }
  }
  while (lines.size() > static_cast<size_t>(kCrashLogEntries)) lines.erase(lines.begin());
  std::string out;
  for (const std::string& line : lines) {
    if (!out.empty()) out += '\n';
    out += line;
  }
  return out;
}

std::string untimedMarker(unsigned tag) {
  char buffer[24];
  std::snprintf(buffer, sizeof buffer, "bez czasu #%04x", tag & 0xffffu);
  return buffer;
}

std::string fillUntimedEntries(const std::string& stored, unsigned tag, int64_t bootEpochS) {
  const std::string marker = untimedMarker(tag);
  std::vector<std::string> lines = crashLogLines(stored);
  for (std::string& line : lines) {
    if (line.compare(0, marker.size(), marker) != 0) continue;
    const size_t at = line.find(" | praca ");
    if (at == std::string::npos) continue;
    const long long uptime = std::atoll(line.c_str() + at + 9);
    // Dzień cywilny z liczby dni od 1970 (algorytm Howarda Hinnanta).
    const long long t = bootEpochS + uptime;
    long long days = t / 86400;
    const long long rest = t % 86400;
    days += 719468;
    const long long era = days / 146097;
    const long long doe = days - era * 146097;
    const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long long mp = (5 * doy + 2) / 153;
    const long long day = doy - (153 * mp + 2) / 5 + 1;
    const long long month = mp < 10 ? mp + 3 : mp - 9;
    const long long year = yoe + era * 400 + (month <= 2 ? 1 : 0);
    char when[96];
    std::snprintf(when, sizeof when, "%04lld-%02lld-%02lld %02lld:%02lld UTC", year, month, day, rest / 3600, rest % 3600 / 60);
    line = std::string(when) + line.substr(marker.size());
  }
  std::string out;
  for (const std::string& line : lines) {
    if (!out.empty()) out += static_cast<char>(10);
    out += line;
  }
  return out;
}

}  // namespace fw
}  // namespace tablica
