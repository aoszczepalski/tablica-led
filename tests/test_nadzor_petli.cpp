// Nadzór pętli rysowania (firmware/logika/nadzor_petli): kiedy restartować i zgodność z powrotem OTA.
#include <string>

#include "nadzor_petli.h"
#include "potwierdzenie.h"
#include "testing.h"

using namespace tablica;
using namespace tablica::fw;

TEST(nadzor_petli_nie_liczy_przed_pierwszym_obiegiem) {
  LoopWatchdog w;
  CHECK(!w.stalled(0, 0) && !w.stalled(0, 120000) && !w.stalled(0, 4000000));
}

TEST(nadzor_petli_zyjaca_petla_nigdy_nie_wywoluje_restartu) {
  LoopWatchdog w;
  uint32_t beats = 1;
  for (uint32_t t = 0; t < 3600000; t += 1000) {
    if (t % 4000 == 0) ++beats;  // obieg co 4 s (wolne ekrany, delay(250), pokazy z delay(6000))
    CHECK(!w.stalled(beats, t));
  }
}

TEST(nadzor_petli_restart_po_30_s_bez_postepu) {
  LoopWatchdog w;
  CHECK(!w.stalled(5, 1000));
  CHECK(!w.stalled(5, 30999));  // 29,999 s
  CHECK(w.stalled(5, 31000));   // dokładnie 30 s
  CHECK(w.stalled(5, 90000));
  CHECK(w.stalledMs(91000) == 90000);
  CHECK(!w.stalled(6, 91000));  // jeden obieg zeruje odliczanie
  CHECK(!w.stalled(6, 120999) && w.stalled(6, 121000));
}

TEST(nadzor_petli_dlugie_celowe_czekania_sa_krotsze_niz_prog) {
  // Pętla ma celowe delay(6000) (adres pilota) i delay(8000) (komunikat o sieci): razem nadal poniżej progu.
  LoopWatchdog w;
  CHECK(!w.stalled(1, 0));
  CHECK(!w.stalled(1, 6000 + 8000 + 250));
  CHECK(kLoopStallMs > 8000u + 6000u);
}

TEST(nadzor_petli_zawijanie_millis) {
  LoopWatchdog w;
  CHECK(!w.stalled(7, 0xFFFFFFFFu - 5000u));
  CHECK(!w.stalled(7, 20000u));  // po zawinięciu minęło ok. 25 s
  CHECK(w.stalled(7, 25000u));   // 30 s
}

TEST(nadzor_petli_zgodny_z_powrotem_po_aktualizacji_ota) {
  // Zawieszona pętla nie rysuje klatek, więc nie spełni warunku potwierdzenia nowej wersji: restart nadzoru
  // wersji "do sprawdzenia" kończy się powrotem do poprzedniej, a nadzór niczego nie potwierdza.
  ConfirmInputs in;
  in.uptimeMs = 10LL * 60 * 1000;
  in.panelsStarted = true;
  in.wifiAnswered = true;
  in.frames = kConfirmMinFrames - 1;  // pętla stanęła przed 1000 klatek
  CHECK(!readyToConfirm(in));
  CHECK(loopStallLogText(31, true).find("poprzedniej") != std::string::npos);
  CHECK(loopStallLogText(31, false).find("poprzedniej") == std::string::npos);
  CHECK(loopStallLogText(31, false).find("31 s") != std::string::npos);
}
