#pragma once
// Nadzór nad stałym WiFi, serwerem pilota i mDNS (tablica.local). Bez Arduino: decyzje podejmuje ta klasa
// (testy w tests/test_nadzor_lacza.cpp), a firmware/src/tablica/pilot_serwer.cpp wykonuje polecone czynności.
// Cel: gdy serwer albo mDNS padnie (np. przy braku pamięci wewnętrznej), podnieść je bez restartu płytki.
// Serwer pilota sprawdzamy BEZ zapytań HTTP do samego siebie (to one same restartowały zdrowy serwer 3.12.2026):
// zadanie serwera zwiększa licznik obiegów pętli, a nadzór co 60 s patrzy, czy licznik rośnie i czy uchwyt serwera jest
// ważny. Restart serwera dopiero po 3 porażkach z rzędu i nie częściej niż raz na 10 minut; WiFi nigdy z tego powodu.
#include <cstdint>
#include <string>

namespace tablica {
namespace fw {

constexpr int64_t kReconnectEveryMs = 10 * 1000;    // przerwa między próbami przywrócenia WiFi
constexpr int kFullReconnectEvery = 3;              // co trzecia próba to pełne ponowne połączenie (reszta: reconnect)
constexpr int64_t kServerCheckEveryMs = 60 * 1000;      // jak często sprawdzamy, czy zadanie serwera żyje
constexpr int kServerFailsToRestart = 3;                // tyle porażek z rzędu uruchamia serwer od nowa
constexpr int64_t kServerRestartMinGapMs = 10 * 60 * 1000;  // restart serwera nie częściej niż co 10 minut
constexpr int64_t kMdnsRetryMs = 30 * 1000;         // gdy mDNS się nie uruchomił, próbujemy co 30 s
// Krótkie zerwanie WiFi (poniżej tego czasu, ten sam adres) nie restartuje mDNS: ESP-IDF sam ogłasza się po powrocie interfejsu,
// a każde MDNS.end()+begin() zostawiało bloki (10.12.2026: jedno zerwanie 2 s, bloki 507 -> 541, wolne 46 -> 44 KB na stałe).
constexpr int64_t kMdnsRestartMinDownMs = 10 * 1000;

enum LinkAction : uint32_t {
  kActionNone = 0,
  kActionReconnect = 1,    // WiFi zerwane: spróbuj przywrócić
  kActionFullReconnect = 2,  // razem z kActionReconnect: zrób to pełnym ponownym połączeniem
  kActionRestartMdns = 4,
  kActionRestartServer = 8,  // z checkServer(): uruchom serwer pilota od nowa (zadanie serwera robi to samo)
};

struct LinkStats {
  uint32_t linkDrops = 0;       // ile razy zauważono utratę WiFi (sprawdzanie co obieg pętli)
  uint32_t reconnectTries = 0;  // próby przywrócenia WiFi
  uint32_t serverRestarts = 0;
  uint32_t serverProbeFails = 0;  // wszystkie nieudane sprawdzenia serwera (zadanie stoi albo uchwyt nieważny)
  uint32_t serverRequests = 0;    // zapytania obsłużone przez serwer (ostatni odczyt licznika)
  uint32_t mdnsRestarts = 0;
  int64_t downSinceMs = -1;     // od kiedy WiFi nie działa (-1: działa)
  int64_t longestDownMs = 0;
};

class LinkSupervisor {
 public:
  // wifiUp: stan połączenia, ip: adres (0, gdy brak), mdnsRunning: czy mDNS się uruchomił.
  // Zwraca sumę bitów LinkAction.
  uint32_t step(int64_t nowMs, bool wifiUp, uint32_t ip, bool mdnsRunning);
  // Sprawdzenie serwera bez ruchu sieciowego; wołać często (np. co sekundę), samo pilnuje okresu 60 s.
  // heartbeat: licznik obiegów pętli serwera, requests: licznik obsłużonych zapytań, handleValid: uchwyt serwera istnieje.
  // Zwraca kActionRestartServer albo kActionNone.
  uint32_t checkServer(int64_t nowMs, uint32_t heartbeat, uint32_t requests, bool handleValid);
  const LinkStats& stats() const { return stats_; }
  // Powód ostatniej zwróconej akcji (po polsku, bez znaków diakrytycznych): do dziennika awarii.
  const std::string& reason() const { return reason_; }

 private:
  LinkStats stats_;
  std::string reason_;
  std::string mdnsWhy_;
  bool everUp_ = false;
  bool wasUp_ = false;
  uint32_t lastIp_ = 0;
  bool mdnsPending_ = false;
  int64_t lastReconnectMs_ = -1;
  int64_t lastServerCheckMs_ = -1;
  int64_t lastServerRestartMs_ = -1;
  uint32_t lastHeartbeat_ = 0;
  int64_t lastMdnsMs_ = -1;
  int serverFailsInRow_ = 0;
};

}  // namespace fw
}  // namespace tablica
