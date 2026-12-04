#include "dziennik_awarii.h"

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

}  // namespace fw
}  // namespace tablica
