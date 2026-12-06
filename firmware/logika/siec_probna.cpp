#include "siec_probna.h"

namespace tablica {
namespace fw {

NetworkTrial networkTrialStep(bool pending, bool haveOld, uint32_t uptimeMs, bool online) {
  if (!pending) return NetworkTrial::kNone;
  if (online) return NetworkTrial::kConfirmed;
  if (haveOld && uptimeMs >= kNetworkTrialMs) return NetworkTrial::kRevert;
  return NetworkTrial::kWaiting;
}

bool networkChanged(const DeviceConfig& before, const DeviceConfig& after) {
  return before.wifiName != after.wifiName || before.wifiPassword != after.wifiPassword;
}

std::string changesSummary(const DeviceConfig& before, const DeviceConfig& after, const std::string& notes) {
  std::string out;
  if (before.wifiName != after.wifiName) out += "Sieć: zmieniona na " + after.wifiName + "\n";
  else out += "Sieć: bez zmian (" + after.wifiName + ")\n";
  if (before.wifiPassword == after.wifiPassword) out += "Hasło WiFi: bez zmian\n";
  else if (after.wifiPassword.empty()) out += "Hasło WiFi: usunięte (sieć bez hasła)\n";
  else out += "Hasło WiFi: zmienione\n";
  // Druga sieć: nazwa tak, hasło nigdy.
  if (before.wifi2Name == after.wifi2Name && before.wifi2Password == after.wifi2Password) {
    out += after.hasWifi2() ? "Druga sieć: bez zmian (" + after.wifi2Name + ")\n" : std::string("Druga sieć: nie zapisana\n");
  } else if (!after.hasWifi2()) {
    out += "Druga sieć: usunięta\n";
  } else {
    out += "Druga sieć: zapisana jako " + after.wifi2Name + " (hasło " +
           (after.wifi2Password.empty() ? "brak" : "zapisane") + ")\n";
  }
  if (before.token == after.token) out += "Token: bez zmian\n";
  else if (after.token.empty()) out += "Token: usunięty\n";
  else out += "Token: zmieniony\n";
  if (networkChanged(before, after) && before.hasWifi()) {
    out += "Nowa sieć jest próbna: jeśli tablica nie połączy się z nią w ciągu 2 minut, wróci do poprzedniej.\n";
  }
  if (!notes.empty()) out += notes;
  return out;
}

}  // namespace fw
}  // namespace tablica
