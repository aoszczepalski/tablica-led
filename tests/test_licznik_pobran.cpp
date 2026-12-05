// Licznik pobrań na dobę (firmware/logika/licznik_pobran): 200, 304, błąd; doba wg czasu Warszawy.
#include <string>

#include "civil_time.h"
#include "licznik_pobran.h"
#include "pilot.h"
#include "testing.h"

using namespace tablica;
using namespace tablica::fw;

TEST(licznik_pobran_zlicza_200_304_i_bledy) {
  FetchCounter c;
  const int64_t t = fromWarsaw(2026, 12, 5, 10, 0);
  c.record(FetchOutcome::kNewData, t);
  c.record(FetchOutcome::kNotModified, t + 1000);
  c.record(FetchOutcome::kNotModified, t + 2000);
  c.record(FetchOutcome::kRetry, t + 3000);
  c.record(FetchOutcome::kAccessDenied, t + 4000);
  const FetchDayTotals d = c.today(t + 5000);
  CHECK(d.ok == 1 && d.notModified == 2 && d.errors == 2 && d.total() == 5);
  CHECK(c.yesterday(t + 5000).total() == 0);
}

TEST(licznik_pobran_zeruje_sie_o_polnocy_warszawskiej) {
  FetchCounter c;
  c.record(FetchOutcome::kNewData, fromWarsaw(2026, 12, 5, 23, 59));
  c.record(FetchOutcome::kNotModified, fromWarsaw(2026, 12, 5, 23, 59) + 30000);
  // Północ w Warszawie to 23:00 UTC zimą: o 22:59 UTC (23:59 w Warszawie) to jeszcze ten sam dzień.
  CHECK(c.today(fromWarsaw(2026, 12, 5, 23, 59) + 40000).total() == 2);
  const int64_t after = fromWarsaw(2026, 12, 6, 0, 1);
  // Odczyt po północy bez nowego pobrania też pokazuje zera dla dziś i sumę dla wczoraj.
  CHECK(c.today(after).total() == 0);
  CHECK(c.yesterday(after).ok == 1 && c.yesterday(after).notModified == 1);
  c.record(FetchOutcome::kRetry, after);
  CHECK(c.today(after).errors == 1 && c.today(after).total() == 1);
  CHECK(c.yesterday(after).total() == 2);
}

TEST(licznik_pobran_doba_w_czasie_letnim_i_przerwa_dluzsza_niz_doba) {
  FetchCounter c;
  c.record(FetchOutcome::kNewData, fromWarsaw(2026, 7, 1, 23, 50));
  // Latem północ w Warszawie to 22:00 UTC: 23:50 lokalnie i 00:10 następnego dnia to różne doby.
  c.record(FetchOutcome::kNewData, fromWarsaw(2026, 7, 2, 0, 10));
  CHECK(c.today(fromWarsaw(2026, 7, 2, 0, 11)).total() == 1 && c.yesterday(fromWarsaw(2026, 7, 2, 0, 11)).total() == 1);
  // Dwie doby bez pobrania: wczoraj jest puste, nie stare dane sprzed dwóch dni.
  const int64_t later = fromWarsaw(2026, 7, 4, 12, 0);
  CHECK(c.today(later).total() == 0 && c.yesterday(later).total() == 0);
}

TEST(licznik_pobran_bez_zegara_liczy_do_biezacej_doby) {
  FetchCounter c;
  c.record(FetchOutcome::kRetry, -1);  // po restarcie bez czasu z sieci
  c.record(FetchOutcome::kRetry, -1);
  const int64_t t = fromWarsaw(2026, 12, 5, 8, 0);
  CHECK(c.today(t).errors == 2);
  c.record(FetchOutcome::kNewData, t);
  CHECK(c.today(t).errors == 2 && c.today(t).ok == 1 && c.yesterday(t).total() == 0);
}

TEST(licznik_pobran_trafia_do_json_pilota) {
  PilotStatus status;
  status.fetchToday.ok = 7;
  status.fetchToday.notModified = 41;
  status.fetchToday.errors = 2;
  status.fetchYesterday.ok = 20;
  status.fetchYesterday.notModified = 28;
  const std::string json = statusJson(status);
  CHECK(json.find("\"pobraniaDzis\":[7,41,2]") != std::string::npos);
  CHECK(json.find("\"pobraniaWczoraj\":[20,28,0]") != std::string::npos);
}
