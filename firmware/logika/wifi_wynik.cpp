#include "wifi_wynik.h"

#include <cstdio>

namespace tablica {
namespace fw {

WifiResult wifiResultFromReason(int reason) {
  switch (reason) {
    case kReasonAuthFail:
    case kReason8021xAuthFailed:
      return WifiResult::kWrongPassword;
    case kReasonAuthExpire:
    case kReason4wayHandshakeTimeout:
    case kReasonHandshakeTimeout:
      return WifiResult::kPasswordOrSignal;
    case kReasonNoApFound:
    case kReasonNoApFoundCompatibleSecurity:
    case kReasonNoApFoundAuthmodeThreshold:
    case kReasonNoApFoundRssiThreshold:
      return WifiResult::kNotFound;
    default:
      return WifiResult::kOther;  // m.in. 8 (rozłączyliśmy się sami), 200 (utrata sygnału), 0 (brak kodu)
  }
}

WifiAttempt wifiAttemptFromReason(bool connected, int reason) {
  WifiAttempt a;
  if (connected) {
    a.result = WifiResult::kConnected;
    return a;
  }
  a.result = wifiResultFromReason(reason);
  a.reasonCode = reason < 0 ? 0 : reason;
  return a;
}

std::size_t wifiAttemptText(const WifiAttempt& attempt, char* out, std::size_t capacity) {
  if (out == nullptr || capacity == 0) return 0;
  int n = 0;
  switch (attempt.result) {
    case WifiResult::kNotTried: n = std::snprintf(out, capacity, "jeszcze nie próbowano"); break;
    case WifiResult::kConnected: n = std::snprintf(out, capacity, "połączono"); break;
    case WifiResult::kWrongPassword: n = std::snprintf(out, capacity, "złe hasło"); break;
    case WifiResult::kPasswordOrSignal: n = std::snprintf(out, capacity, "złe hasło albo słaby sygnał"); break;
    case WifiResult::kNotFound: n = std::snprintf(out, capacity, "sieci nie widać"); break;
    default:
      n = attempt.reasonCode > 0 ? std::snprintf(out, capacity, "inny błąd (kod %d)", attempt.reasonCode)
                                 : std::snprintf(out, capacity, "inny błąd (brak kodu, upłynął czas)");
      break;
  }
  if (n < 0) {
    out[0] = 0;
    return 0;
  }
  return static_cast<std::size_t>(n) < capacity ? static_cast<std::size_t>(n) : capacity - 1;
}

}  // namespace fw
}  // namespace tablica
