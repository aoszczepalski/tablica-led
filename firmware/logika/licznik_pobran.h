#pragma once
// Licznik pobrań danych na dobę (audyt C-07): ile razy GitHub odpowiedział 200 (nowy plik), 304 (bez zmian) albo
// pobranie się nie udało. Doba liczona według czasu Warszawy, zerowanie o północy. Tylko w pamięci RAM:
// bez zapisu do flash przy każdym pobraniu (do 288 razy na dobę), więc po restarcie liczy od zera.
#include <cstdint>

#include "pobieranie.h"

namespace tablica {
namespace fw {

struct FetchDayTotals {
  uint32_t ok = 0;           // 200: nowy plik
  uint32_t notModified = 0;  // 304: plik bez zmian
  uint32_t errors = 0;       // brak dostępu (token) i chwilowe błędy
  uint32_t total() const { return ok + notModified + errors; }
};

class FetchCounter {
 public:
  // nowMs: czas UTC w ms, ujemny gdy zegar nieustawiony (wtedy zapis idzie do bieżącej doby).
  void record(FetchOutcome outcome, int64_t nowMs);
  FetchDayTotals today(int64_t nowMs) const;
  // Poprzednia doba kalendarzowa (zera, gdy tablica nie liczyła jej od północy do północy).
  FetchDayTotals yesterday(int64_t nowMs) const;

 private:
  void roll(int64_t dayKey);
  static int64_t dayKeyOf(int64_t nowMs);  // dni od 1.01.1970 w czasie Warszawy, -1 bez zegara
  int64_t day_ = -1;
  FetchDayTotals today_, yesterday_;
};

}  // namespace fw
}  // namespace tablica
