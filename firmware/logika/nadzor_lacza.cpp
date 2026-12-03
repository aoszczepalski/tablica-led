#include "nadzor_lacza.h"

namespace tablica {
namespace fw {

uint32_t LinkSupervisor::step(int64_t nowMs, bool wifiUp, uint32_t ip, bool mdnsRunning) {
  uint32_t actions = kActionNone;
  if (!wifiUp) {
    if (wasUp_ || (!everUp_ && stats_.downSinceMs < 0)) {
      if (wasUp_) ++stats_.linkDrops;
      stats_.downSinceMs = nowMs;
      wasUp_ = false;
    }
    if (lastReconnectMs_ < 0 || nowMs - lastReconnectMs_ >= kReconnectEveryMs) {
      lastReconnectMs_ = nowMs;
      actions |= kActionReconnect;
      if (stats_.reconnectTries % kFullReconnectEvery == kFullReconnectEvery - 1) actions |= kActionFullReconnect;
      ++stats_.reconnectTries;
    }
    return actions;
  }

  // WiFi działa.
  if (!wasUp_) {
    if (everUp_ && stats_.downSinceMs >= 0) {
      const int64_t down = nowMs - stats_.downSinceMs;
      if (down > stats_.longestDownMs) stats_.longestDownMs = down;
      mdnsPending_ = true;  // po powrocie sieci ogłaszamy się od nowa
    }
    stats_.downSinceMs = -1;
    wasUp_ = true;
    everUp_ = true;
    lastProbeMs_ = nowMs;  // pierwsze sprawdzenie serwera dopiero po pełnym okresie
  }
  if (lastIp_ != 0 && ip != 0 && ip != lastIp_) mdnsPending_ = true;
  if (ip != 0) lastIp_ = ip;

  const bool mdnsDue = mdnsPending_ || lastMdnsMs_ < 0 || nowMs - lastMdnsMs_ >= kMdnsRefreshMs ||
                       (!mdnsRunning && nowMs - lastMdnsMs_ >= kMdnsRetryMs);
  if (mdnsDue) {
    actions |= kActionRestartMdns;
    // Pierwsze uruchomienie (lastMdnsMs_ < 0) nie jest ponownym uruchomieniem.
    if (lastMdnsMs_ >= 0) ++stats_.mdnsRestarts;
    lastMdnsMs_ = nowMs;
    mdnsPending_ = false;
  }
  if (nowMs - lastProbeMs_ >= kProbeEveryMs) {
    lastProbeMs_ = nowMs;
    actions |= kActionProbeServer;
  }
  return actions;
}

bool LinkSupervisor::serverProbeResult(bool answered) {
  if (answered) {
    probeFailsInRow_ = 0;
    return false;
  }
  ++stats_.serverProbeFails;
  if (++probeFailsInRow_ < kProbeFailsToRestart) return false;
  probeFailsInRow_ = 0;
  ++stats_.serverRestarts;
  return true;
}

}  // namespace fw
}  // namespace tablica
