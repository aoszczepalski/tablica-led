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
  return actions;
}

uint32_t LinkSupervisor::checkServer(int64_t nowMs, uint32_t heartbeat, uint32_t requests, bool handleValid) {
  stats_.serverRequests = requests;
  if (lastServerCheckMs_ < 0) {  // pierwsze sprawdzenie dopiero po pełnym okresie
    lastServerCheckMs_ = nowMs;
    lastHeartbeat_ = heartbeat;
    return kActionNone;
  }
  if (nowMs - lastServerCheckMs_ < kServerCheckEveryMs) return kActionNone;
  lastServerCheckMs_ = nowMs;
  const bool alive = handleValid && heartbeat != lastHeartbeat_;
  lastHeartbeat_ = heartbeat;
  if (alive) {
    serverFailsInRow_ = 0;
    return kActionNone;
  }
  ++stats_.serverProbeFails;
  if (++serverFailsInRow_ < kServerFailsToRestart) return kActionNone;
  if (lastServerRestartMs_ >= 0 && nowMs - lastServerRestartMs_ < kServerRestartMinGapMs) return kActionNone;
  serverFailsInRow_ = 0;
  lastServerRestartMs_ = nowMs;
  ++stats_.serverRestarts;
  return kActionRestartServer;
}

}  // namespace fw
}  // namespace tablica
