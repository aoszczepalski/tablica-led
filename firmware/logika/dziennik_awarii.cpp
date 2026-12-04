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

std::string appendCrashLog(const std::string& stored, const std::string& entry) {
  std::string clean;
  for (char c : entry) {
    if (clean.size() >= kCrashLogEntryMax) break;
    clean += (c == '\n' || c == '\r') ? ' ' : c;
  }
  std::vector<std::string> lines = crashLogLines(stored);
  if (!clean.empty()) lines.push_back(clean);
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
