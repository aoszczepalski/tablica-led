#pragma once
// Nadzór pętli rysowania (audyt C-03): gdy loop() przestaje się obracać, tablica po 30 s sama się restartuje.
// Zgodność z powrotem do poprzedniej wersji po aktualizacji OTA (docs/11_odpornosc.md, punkt 3):
//  - nadzór niczego nie potwierdza (nie woła esp_ota_mark_app_valid_cancel_rollback), więc restart wersji
//    "do sprawdzenia" kończy się powrotem bootloadera do poprzedniej wersji, tak jak każdy inny restart;
//  - zawieszona pętla nie zwiększa licznika klatek, więc nie spełni też warunku potwierdzenia (potwierdzenie.h).
// Licznik zwiększa początek każdego obiegu loop(), także gdy tablica czeka na czas z sieci i nie rysuje klatek.
// Celowo nie ma twardego TWDT na pętli: pobieranie TLS i zapisy do pamięci nieulotnej trwają długo i dają
// fałszywe restarty; tu liczy się tylko brak jakiegokolwiek obiegu przez pełne 30 s.
#include <cstdint>
#include <string>

namespace tablica {
namespace fw {

constexpr uint32_t kLoopStallMs = 30000;
// Znacznik w pamięci RTC, która przeżywa esp_restart(): "ostatni restart zrobił nadzór pętli".
constexpr uint32_t kLoopStallMagic = 0x4c53544cu;

class LoopWatchdog {
 public:
  // beats: licznik obiegów pętli, nowMs: czas z millis() (zawija się po 49 dniach, odejmowanie to znosi).
  // Zwraca true, gdy licznik stoi od kLoopStallMs albo dłużej. Przed pierwszym obiegiem (beats == 0) nie liczy,
  // bo start (portal ustawień, pierwsze uruchomienie paneli) ma własne długie operacje.
  bool stalled(uint32_t beats, uint32_t nowMs);
  uint32_t stalledMs(uint32_t nowMs) const { return armed_ ? nowMs - changedMs_ : 0; }

 private:
  bool armed_ = false;
  uint32_t lastBeats_ = 0;
  uint32_t changedMs_ = 0;
};

// Wpis do dziennika awarii po restarcie zrobionym przez nadzór. rolledBack: bootloader wrócił do poprzedniej wersji.
std::string loopStallLogText(uint32_t stalledSeconds, bool rolledBack);

}  // namespace fw
}  // namespace tablica
