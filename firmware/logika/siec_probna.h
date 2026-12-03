#pragma once
// Zmiana sieci WiFi z portalu jest próbna: jeśli tablica nie połączy się z nową siecią w ciągu 2 minut od
// uruchomienia, wraca do poprzednich danych WiFi (zapisanych przed zmianą) i pokazuje to na ekranie.
// Bez Arduino: testowane na komputerze (tests/test_portal_siec.cpp).
#include <cstdint>
#include <string>

#include "konfiguracja.h"

namespace tablica {
namespace fw {

constexpr uint32_t kNetworkTrialMs = 120 * 1000;

enum class NetworkTrial {
  kNone,       // nie ma próby
  kWaiting,    // próba trwa, jeszcze nie minęły 2 minuty
  kConfirmed,  // połączyła się z nową siecią: poprzednie dane można zapomnieć
  kRevert,     // minęły 2 minuty bez połączenia: wrócić do poprzedniej sieci
};

// pending: zapisana jest próba. haveOld: jest dokąd wrócić. uptimeMs: czas od uruchomienia. online: tablica
// połączyła się z siecią (od uruchomienia). Bez poprzedniej sieci próba nigdy nie każe wracać.
NetworkTrial networkTrialStep(bool pending, bool haveOld, uint32_t uptimeMs, bool online);

// Nazwa albo hasło sieci się różnią.
bool networkChanged(const DeviceConfig& before, const DeviceConfig& after);

// Co zmieniło zapisanie formularza, po ludzku, po jednym wierszu (bez haseł i tokenów). notes: uwagi z applyForm.
std::string changesSummary(const DeviceConfig& before, const DeviceConfig& after, const std::string& notes);

}  // namespace fw
}  // namespace tablica
