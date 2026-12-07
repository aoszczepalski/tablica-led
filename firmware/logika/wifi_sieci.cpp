#include "wifi_sieci.h"

namespace tablica {
namespace fw {

uint32_t wifiAttemptTimeoutMs(int networkCount) { return networkCount > 1 ? kWifiMultiTimeoutMs : kWifiSingleTimeoutMs; }

const std::string& wifiNetworkName(const DeviceConfig& config, int number) {
  static const std::string none;
  return number == 0 ? config.wifiName : number == 1 ? config.wifi2Name : none;
}

void WifiNetworks::begin(const DeviceConfig& config, uint32_t uptimeS) {
  state_ = WifiNetState();
  const int count = config.wifiCount();
  const int saved = config.wifiPreferred;
  state_.preferred = saved >= 0 && saved < count ? saved : 0;
  lastUsed_ = state_.preferred;
  failedBefore_[0] = failedBefore_[1] = false;
  failedAtS_[0] = failedAtS_[1] = 0;
  persistPending_ = false;
  // Start na sieci 2: sieć 1 uznajemy za niedawno nieodpowiadającą, więc po restarcie nie tracimy 15 s na nią
  // i nie wracamy do niej przed upływem 6 godzin pracy.
  if (state_.preferred != 0) {
    failedBefore_[0] = true;
    failedAtS_[0] = uptimeS;
  }
}

int WifiNetworks::order(const DeviceConfig& config, uint32_t uptimeS, int (&out)[kWifiNetworks]) const {
  const int count = config.wifiCount();
  if (count == 0) return 0;
  if (count == 1) {
    out[0] = 0;
    return 1;
  }
  int first = state_.preferred >= 0 && state_.preferred < count ? state_.preferred : 0;
  if (first != 0 && failedBefore_[0] && uptimeS - failedAtS_[0] >= kWifiReturnAfterS) first = 0;
  out[0] = first;
  out[1] = 1 - first;
  return 2;
}

bool WifiNetworks::connect(const DeviceConfig& config, WifiRadio& radio, uint32_t uptimeS) {
  int sequence[kWifiNetworks] = {0, 0};
  const int count = order(config, uptimeS, sequence);
  if (count == 0) return false;
  ++state_.rounds;
  const uint32_t timeout = wifiAttemptTimeoutMs(config.wifiCount());
  for (int i = 0; i < count; ++i) {
    const int net = sequence[i];
    ++state_.attempts;
    int reason = 0;
    const bool ok = net == 0 ? radio.tryConnect(config.wifiName, config.wifiPassword, timeout, reason)
                             : radio.tryConnect(config.wifi2Name, config.wifi2Password, timeout, reason);
    state_.last.net[net] = wifiAttemptFromReason(ok, reason);
    if (ok) {
      if (net != lastUsed_) {
        ++state_.switches;
        state_.hasSwitch = true;
        state_.lastSwitchUptimeS = uptimeS;
      }
      if (net != state_.preferred) persistPending_ = true;
      lastUsed_ = net;
      state_.preferred = net;
      state_.active = net;
      return true;
    }
    failedBefore_[net] = true;
    failedAtS_[net] = uptimeS;
  }
  ++state_.failedRounds;
  state_.active = -1;
  return false;
}

bool WifiNetworks::takePersist(int& preferred) {
  if (!persistPending_) return false;
  persistPending_ = false;
  preferred = state_.preferred;
  return true;
}

}  // namespace fw
}  // namespace tablica
