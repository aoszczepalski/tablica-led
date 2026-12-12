#include "pilot_odpowiedz.h"

#include <cstdio>

namespace tablica {
namespace fw {

RequestVerdict judgeRequest(const PilotAuth& auth, std::string_view host, std::string_view origin, bool hasPilotHeader,
                            std::string_view cookie, bool post, bool needsAuth) {
  if (!hostAllowed(host)) return RequestVerdict::kWrongHost;
  if (post && (!hasPilotHeader || !originAllowed(origin, host))) return RequestVerdict::kRejected;
  if (needsAuth && !auth.authorized(cookie)) return RequestVerdict::kNotPaired;
  return RequestVerdict::kOk;
}

StatusBuffer::StatusBuffer() {
  status_.reserveDiagnostics();
  json_.reserve(kStatusJsonCapacity);
  stats_.capacity = static_cast<uint32_t>(json_.capacity());
}

void StatusBuffer::apply(const LiveFields& live) {
  status_.nowMs = live.nowMs;
  status_.freeHeap = live.freeHeap;
  status_.minFreeInternal = live.minFreeInternal;
  status_.wifiRssi = live.wifiRssi;
  status_.ip.assign(live.ip.data(), live.ip.size());
  status_.wifiDisconnects = live.wifiDisconnects;
  status_.wifiLastReason = live.wifiLastReason;
  status_.wifiLastDisconnectAgoS = live.wifiLastDisconnectAgoS;
  status_.wifiDownS = live.wifiDownS;
  status_.wifiLongestDownS = live.wifiLongestDownS;
  status_.wifiReconnectTries = live.wifiReconnectTries;
  status_.wifiNetNumber = live.wifiNetNumber;
  status_.wifiNetCount = live.wifiNetCount;
  status_.wifiNetName.assign(live.wifiNetName.data(), live.wifiNetName.size());
  status_.wifiNet1.assign(live.wifiNet1.data(), live.wifiNet1.size());
  status_.wifiNet2.assign(live.wifiNet2.data(), live.wifiNet2.size());
  status_.wifiSwitchMs = live.wifiSwitchMs;
  status_.wifiSwitches = live.wifiSwitches;
  for (int i = 0; i < 2; ++i) {
    status_.wifiNetResult[i] = live.wifiNetResult[i];
    status_.wifiNetCode[i] = live.wifiNetCode[i];
  }
  status_.serverRestarts = live.serverRestarts;
  status_.serverProbeFails = live.serverProbeFails;
  status_.serverRequests = live.serverRequests;
  status_.mdnsRunning = live.mdnsRunning;
  status_.mdnsRestarts = live.mdnsRestarts;
  status_.uptimeS = live.uptimeS;
  status_.resetReason.assign(live.resetReason.data(), live.resetReason.size());
  status_.planesMs = live.planesMs;
  status_.planesStatus = live.planesStatus;
  status_.planesErrorMs = live.planesErrorMs;
  status_.planesErrorStatus = live.planesErrorStatus;
  if (live.crashLog != nullptr) status_.crashLog = *live.crashLog;
  else status_.crashLog.clear();
  if (live.pilotMemory != nullptr) status_.pilotMemory = *live.pilotMemory;
  else status_.pilotMemory.clear();

  stats_.linesReserved = static_cast<uint32_t>(
      status_.crashLog.reservedBytes() + status_.memStages.reservedBytes() + status_.memHistory.reservedBytes() +
      status_.taskStacks.reservedBytes() + status_.pilotMemory.reservedBytes() + status_.stalls.reservedBytes() +
      status_.fetchHistory.reservedBytes() + status_.spolkiDiag.reservedBytes() + status_.calendarUndated.reservedBytes());
  char line[200];
  std::snprintf(line, sizeof line,
                "bufor odpowiedzi stanu: ostatnia %u B, szczyt %u B, pojemnosc %u B (zmian pojemnosci %u), zbudowano %u; "
                "wiersze w rezerwie %u B",
                static_cast<unsigned>(stats_.lastBytes), static_cast<unsigned>(stats_.peakBytes),
                static_cast<unsigned>(stats_.capacity), static_cast<unsigned>(stats_.capacityChanges),
                static_cast<unsigned>(stats_.builds), static_cast<unsigned>(stats_.linesReserved));
  status_.pilotMemory.push_back(line);
}

const std::string& StatusBuffer::buildDiagnostics(const LiveFields& live) {
  apply(live);
  diagnosticsJsonInto(status_, json_);
  trackCapacity();
  return json_;
}

void StatusBuffer::trackCapacity() {
  const uint32_t capacity = static_cast<uint32_t>(json_.capacity());
  if (capacity != stats_.capacity) {
    stats_.capacity = capacity;
    ++stats_.capacityChanges;
  }
}

const std::string& StatusBuffer::build(const LiveFields& live) {
  apply(live);
  statusJsonInto(status_, json_);
  ++stats_.builds;
  stats_.lastBytes = static_cast<uint32_t>(json_.size());
  if (stats_.lastBytes > stats_.peakBytes) stats_.peakBytes = stats_.lastBytes;
  trackCapacity();
  return json_;
}

}  // namespace fw
}  // namespace tablica
