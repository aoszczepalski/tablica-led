#pragma once
// Dwie znane sieci WiFi (druga z wyprzedzeniem, np. na przeprowadzkę). Bez Arduino: testowane na komputerze
// (tests/test_wifi_sieci.cpp), a firmware/src/tablica/siec.cpp podaje tylko "radio" (jedna próba połączenia).
//
// Zasady (docs/11_odpornosc.md, punkt 7):
//  - Dwie sieci, nie więcej: przeprowadzka to jedna zmiana, a każda następna sieć to kolejne pole w portalu,
//    kolejne 15 sekund czekania w najgorszym przypadku i kolejny zapis do sprawdzenia.
//  - Pierwsza próba idzie do sieci, z którą tablica połączyła się ostatnio (zapisanej w pamięci, więc po restarcie
//    też); jeśli się nie uda, próbowana jest druga. Niczego się przy tym nie kasuje i nie zapisuje poza numerem
//    ostatniej działającej sieci.
//  - Powrót do sieci 1: samoczynnie tylko wtedy, gdy tablica łączy się od nowa (WiFi włączane na czas pobierania
//    albo po zerwaniu) i od ostatniej nieudanej próby sieci 1 minęło co najmniej 6 godzin. Nieudana próba sieci 1
//    kosztuje jedną rundę (15 s), po niej od razu próbowana jest sieć 2. Więc przełączenie 1 -> 2 zdarza się tylko
//    po nieudanej próbie sieci 1, a 2 -> 1 najwyżej raz na 6 godzin: brak migotania.
//  - Obie niedostępne: runda kończy się porażką, a ponawianie (2, 5, 10 minut, potem zwykły odstęp) robi wołający,
//    tak jak dla jednej sieci. Stan tej klasy ma stały rozmiar: nic nie rośnie z liczbą prób.
#include <cstdint>
#include <string>

#include "konfiguracja.h"
#include "wifi_wynik.h"

namespace tablica {
namespace fw {

constexpr int kWifiNetworks = 2;
constexpr uint32_t kWifiSingleTimeoutMs = 25000;  // jedna sieć: jak dawniej
constexpr uint32_t kWifiMultiTimeoutMs = 15000;   // przy dwóch sieciach: tyle na każdą, runda do 30 s
constexpr uint32_t kWifiReturnAfterS = 6 * 3600;  // tyle sekund od porażki sieci 1, zanim znów próbujemy jej pierwszej

// Jedna próba połączenia z podaną siecią; true, gdy się połączono w podanym czasie. reasonCode: kod ESP-IDF ostatniego
// rozłączenia w tej próbie (wifi_err_reason_t), 0, gdy nie było żadnego; przy sukcesie ignorowany.
class WifiRadio {
 public:
  virtual ~WifiRadio() = default;
  virtual bool tryConnect(const std::string& name, const std::string& password, uint32_t timeoutMs, int& reasonCode) = 0;
};

uint32_t wifiAttemptTimeoutMs(int networkCount);

struct WifiNetState {
  int active = -1;            // sieć, z którą połączono ostatnią rundą (0 albo 1), -1: runda się nie udała albo jej nie było
  int preferred = 0;          // ta, którą próbujemy pierwszą
  uint32_t switches = 0;      // ile razy połączono się z inną siecią niż poprzednio
  bool hasSwitch = false;
  uint32_t lastSwitchUptimeS = 0;
  uint32_t rounds = 0;        // rundy łączenia
  uint32_t failedRounds = 0;  // rundy bez połączenia
  uint32_t attempts = 0;      // próby (jedna runda to 1 albo 2 próby)
  WifiAttempts last;          // wynik ostatniej próby każdej sieci od startu (tylko RAM)
};

class WifiNetworks {
 public:
  // Wołać przy starcie: bierze zapisany numer ostatniej działającej sieci (config.wifiPreferred).
  void begin(const DeviceConfig& config, uint32_t uptimeS);
  // Jedna runda łączenia. false: żadna sieć nie odpowiedziała (albo nie ma zapisanej sieci).
  bool connect(const DeviceConfig& config, WifiRadio& radio, uint32_t uptimeS);
  // Numer "ostatniej działającej" do zapisania w pamięci (raz na zmianę): zwraca true i wpisuje numer.
  bool takePersist(int& preferred);
  // Kolejność prób w tej chwili: wpisuje numery sieci, zwraca ich liczbę (0, 1 albo 2).
  int order(const DeviceConfig& config, uint32_t uptimeS, int (&out)[kWifiNetworks]) const;
  const WifiNetState& state() const { return state_; }

 private:
  WifiNetState state_;
  int lastUsed_ = 0;  // ostatnia sieć, z którą połączono (także sprzed restartu)
  bool failedBefore_[kWifiNetworks] = {false, false};
  uint32_t failedAtS_[kWifiNetworks] = {0, 0};
  bool persistPending_ = false;
};

// Nazwa sieci po numerze (0 albo 1), pusty napis dla złego numeru. Tylko nazwa, nigdy hasło.
const std::string& wifiNetworkName(const DeviceConfig& config, int number);

}  // namespace fw
}  // namespace tablica
