#pragma once
// Wynik ostatniej próby połączenia z każdą ze znanych sieci WiFi, z powodem według ESP-IDF (kod "disconnect reason").
// Bez Arduino: testowane na komputerze (tests/test_wifi_sieci.cpp). Wynik jest tylko w RAM (od uruchomienia tablicy),
// ma stały rozmiar i nie alokuje. Haseł tu nie ma i nie będzie.
#include <cstddef>
#include <cstdint>

namespace tablica {
namespace fw {

// Kody powodu rozłączenia z ESP-IDF (esp_wifi_types_generic.h, wifi_err_reason_t). Tylko te, które coś znaczą dla nas.
constexpr int kReasonAuthExpire = 2;              // WIFI_REASON_AUTH_EXPIRE
constexpr int kReasonAssocLeave = 8;              // WIFI_REASON_ASSOC_LEAVE: rozłączyliśmy się sami (WiFi.disconnect)
constexpr int kReason4wayHandshakeTimeout = 15;   // WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT
constexpr int kReason8021xAuthFailed = 23;        // WIFI_REASON_802_1X_AUTH_FAILED
constexpr int kReasonBeaconTimeout = 200;         // WIFI_REASON_BEACON_TIMEOUT: utrata sygnału (nie błąd hasła)
constexpr int kReasonNoApFound = 201;             // WIFI_REASON_NO_AP_FOUND
constexpr int kReasonAuthFail = 202;              // WIFI_REASON_AUTH_FAIL
constexpr int kReasonHandshakeTimeout = 204;      // WIFI_REASON_HANDSHAKE_TIMEOUT
constexpr int kReasonNoApFoundCompatibleSecurity = 210;
constexpr int kReasonNoApFoundAuthmodeThreshold = 211;
constexpr int kReasonNoApFoundRssiThreshold = 212;

enum class WifiResult : uint8_t {
  kNotTried = 0,      // jeszcze nie próbowano (po restarcie)
  kConnected,         // połączono
  kWrongPassword,     // złe hasło (AUTH_FAIL: uwierzytelnienie odrzucone)
  kPasswordOrSignal,  // AUTH_EXPIRE, 4WAY_HANDSHAKE_TIMEOUT, HANDSHAKE_TIMEOUT: zwykle złe hasło, bywa słaby sygnał
  kNotFound,          // sieci nie widać (NO_AP_FOUND)
  kOther,             // inny błąd (kod w reasonCode, 0: nie było żadnego kodu, tylko upłynął czas)
};

struct WifiAttempt {
  WifiResult result = WifiResult::kNotTried;
  int reasonCode = 0;  // kod ESP-IDF ostatniego rozłączenia w tej próbie (0: brak); dla kConnected zawsze 0
};

constexpr int kWifiAttemptSlots = 2;  // zgodne z kWifiNetworks (wifi_sieci.h)

struct WifiAttempts {
  WifiAttempt net[kWifiAttemptSlots];
};

// Przyczyna nieudanej próby (kod ESP-IDF, 0: brak) na wynik. Tylko dla prób, które się nie udały.
WifiResult wifiResultFromReason(int reason);
// Wynik próby: connected = udało się połączyć w czasie.
WifiAttempt wifiAttemptFromReason(bool connected, int reason);

// Krótki tekst po polsku do portalu i Diagnostyki ("połączono", "złe hasło", "sieci nie widać", "inny błąd (kod 7)", ...)
// wpisany do bufora (zawsze zakończony zerem, przycięty do `capacity`); zwraca długość. Bez alokacji.
std::size_t wifiAttemptText(const WifiAttempt& attempt, char* out, std::size_t capacity);

}  // namespace fw
}  // namespace tablica
