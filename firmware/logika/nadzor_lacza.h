#pragma once
// Nadzór nad stałym WiFi, serwerem pilota i mDNS (tablica.local). Bez Arduino: decyzje podejmuje ta klasa
// (testy w tests/test_nadzor_lacza.cpp), a firmware/src/tablica/pilot_serwer.cpp wykonuje polecone czynności.
// Cel: gdy serwer albo mDNS padnie (np. przy braku pamięci wewnętrznej), podnieść je bez restartu płytki.
#include <cstdint>

namespace tablica {
namespace fw {

constexpr int64_t kReconnectEveryMs = 10 * 1000;    // przerwa między próbami przywrócenia WiFi
constexpr int kFullReconnectEvery = 3;              // co trzecia próba to pełne ponowne połączenie (reszta: reconnect)
constexpr int64_t kProbeEveryMs = 15 * 1000;        // jak często sprawdzamy, czy serwer odpowiada
constexpr int kProbeFailsToRestart = 2;             // tyle nieudanych sprawdzeń z rzędu uruchamia serwer od nowa
constexpr int64_t kMdnsRefreshMs = 10 * 60 * 1000;  // mDNS co 10 minut uruchamiany od nowa na zapas
constexpr int64_t kMdnsRetryMs = 30 * 1000;         // gdy mDNS się nie uruchomił, próbujemy co 30 s

enum LinkAction : uint32_t {
  kActionNone = 0,
  kActionReconnect = 1,    // WiFi zerwane: spróbuj przywrócić
  kActionFullReconnect = 2,  // razem z kActionReconnect: zrób to pełnym ponownym połączeniem
  kActionRestartMdns = 4,
  kActionProbeServer = 8,  // sprawdź, czy serwer odpowiada, i podaj wynik w serverProbeResult()
};

struct LinkStats {
  uint32_t linkDrops = 0;       // ile razy zauważono utratę WiFi (sprawdzanie co obieg pętli)
  uint32_t reconnectTries = 0;  // próby przywrócenia WiFi
  uint32_t serverRestarts = 0;
  uint32_t serverProbeFails = 0;  // wszystkie nieudane sprawdzenia serwera
  uint32_t mdnsRestarts = 0;
  int64_t downSinceMs = -1;     // od kiedy WiFi nie działa (-1: działa)
  int64_t longestDownMs = 0;
};

class LinkSupervisor {
 public:
  // wifiUp: stan połączenia, ip: adres (0, gdy brak), mdnsRunning: czy mDNS się uruchomił.
  // Zwraca sumę bitów LinkAction.
  uint32_t step(int64_t nowMs, bool wifiUp, uint32_t ip, bool mdnsRunning);
  // Wynik sprawdzenia serwera (po kActionProbeServer). true: trzeba uruchomić serwer od nowa.
  bool serverProbeResult(bool answered);
  const LinkStats& stats() const { return stats_; }

 private:
  LinkStats stats_;
  bool everUp_ = false;
  bool wasUp_ = false;
  uint32_t lastIp_ = 0;
  bool mdnsPending_ = false;
  int64_t lastReconnectMs_ = -1;
  int64_t lastProbeMs_ = -1;
  int64_t lastMdnsMs_ = -1;
  int probeFailsInRow_ = 0;
};

}  // namespace fw
}  // namespace tablica
