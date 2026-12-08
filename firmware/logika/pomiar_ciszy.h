#pragma once
// Pomiar pamięci po ciszy pilota (Diagnostyka). Dwa wyniki, oba względem wolnej pamięci sprzed serii zapytań:
//  - net: po kSettleMs bez zapytań, razem z liczbą gniazd otwartych w chwili pomiaru (otwarte gniazdo trzyma pamięć,
//    więc ujemny wynik przy otwartych gniazdach to nie wyciek; odczyt 8.12.2026: -4620 B przy 4 otwartych);
//  - closedNet: dopiero gdy wszystkie gniazda są zamknięte i od ostatniego zamknięcia minęło kSettleMs (TIME_WAIT).
// Nowe zapytanie przerywa czekanie. Bez Arduino, testy na komputerze.
#include <cstdint>

namespace tablica {
namespace fw {

class SilenceMeter {
 public:
  int32_t net = 0;
  uint32_t sockets = 0;  // otwarte w chwili pomiaru `net`
  uint32_t count = 0;
  int32_t closedNet = 0;
  uint32_t closedCount = 0;

  // Seria zapytań się skończyła: `baseFree` sprzed serii, `lastRequestMs` ostatnie zapytanie.
  void arm(uint32_t baseFree, uint32_t lastRequestMs) {
    base_ = baseFree;
    last_ = lastRequestMs;
    waiting_ = true;
    waitingClosed_ = true;
  }
  void cancel() { waiting_ = waitingClosed_ = false; }  // nowe zapytanie
  // Co obieg zadania pilota. `lastCloseMs` liczy się tylko, gdy było po ostatnim zapytaniu.
  void tick(uint32_t nowMs, uint32_t freeNow, uint32_t openSockets, uint32_t lastCloseMs, uint32_t settleMs) {
    if (waiting_ && nowMs - last_ >= settleMs) {
      waiting_ = false;
      net = difference(freeNow);
      sockets = openSockets;
      ++count;
    }
    if (waitingClosed_ && openSockets == 0 && nowMs - last_ >= settleMs && nowMs - lastCloseMs >= settleMs) {
      waitingClosed_ = false;
      closedNet = difference(freeNow);
      ++closedCount;
    }
  }

 private:
  int32_t difference(uint32_t freeNow) const { return static_cast<int32_t>(freeNow) - static_cast<int32_t>(base_); }
  uint32_t base_ = 0, last_ = 0;
  bool waiting_ = false, waitingClosed_ = false;
};

}  // namespace fw
}  // namespace tablica
