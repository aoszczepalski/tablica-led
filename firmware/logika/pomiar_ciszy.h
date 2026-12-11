#pragma once
// Pomiar pamięci po ciszy pilota (Diagnostyka): wolna pamięć po kSettleMs bez zapytań względem sprzed serii zapytań.
// Liczy się TYLKO, gdy wszystkie gniazda pilota są zamknięte i od ostatniego zamknięcia minęło kSettleMs (TIME_WAIT):
// otwarte gniazdo trzyma pamięć, więc wynik przy otwartych dawał fałszywe liczby (odczyt 8.12.2026: -4620 B przy 4 otwartych,
// 10.12.2026: +688 B). Gdy cisza już minęła, a gniazda stoją otwarte, wynikiem jest "pomiar niemożliwy: N gniazd otwartych"
// (blockedSockets), a pomiar czeka na ich zamknięcie. Nowe zapytanie przerywa czekanie. Bez Arduino, testy na komputerze.
#include <cstdint>

namespace tablica {
namespace fw {

class SilenceMeter {
 public:
  int32_t net = 0;               // ostatni pomiar przy wszystkich zamkniętych gniazdach
  uint32_t count = 0;            // ile było takich pomiarów
  uint32_t blockedSockets = 0;   // >0: cisza minęła, ale tyle gniazd stoi otwartych, więc pomiar jest niemożliwy

  // Seria zapytań się skończyła: `baseFree` sprzed serii, `lastRequestMs` ostatnie zapytanie.
  void arm(uint32_t baseFree, uint32_t lastRequestMs) {
    base_ = baseFree;
    last_ = lastRequestMs;
    waiting_ = true;
    blockedSockets = 0;
  }
  void cancel() {  // nowe zapytanie
    waiting_ = false;
    blockedSockets = 0;
  }
  // Co obieg zadania pilota. `lastCloseMs` to ostatnie zamknięcie połączenia pilota.
  void tick(uint32_t nowMs, uint32_t freeNow, uint32_t openSockets, uint32_t lastCloseMs, uint32_t settleMs) {
    if (!waiting_ || nowMs - last_ < settleMs) return;
    if (openSockets > 0) {
      blockedSockets = openSockets;
      return;
    }
    blockedSockets = 0;
    if (nowMs - lastCloseMs < settleMs) return;  // zamknięte, ale TIME_WAIT jeszcze trwa
    waiting_ = false;
    net = static_cast<int32_t>(freeNow) - static_cast<int32_t>(base_);
    ++count;
  }

 private:
  uint32_t base_ = 0, last_ = 0;
  bool waiting_ = false;
};

}  // namespace fw
}  // namespace tablica