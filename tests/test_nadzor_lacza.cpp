#include "nadzor_lacza.h"
#include "testing.h"

using namespace tablica::fw;

namespace {
constexpr uint32_t kIpA = 0xC0A80117;
constexpr uint32_t kIpB = 0xC0A80142;
bool has(uint32_t actions, LinkAction a) { return (actions & a) != 0; }
}  // namespace

TEST(nadzor_start_uruchamia_mdns_raz_i_sprawdza_serwer_po_okresie) {
  LinkSupervisor s;
  uint32_t a = s.step(0, true, kIpA, false);
  CHECK(has(a, kActionRestartMdns) && !has(a, kActionProbeServer) && !has(a, kActionReconnect));
  CHECK(s.stats().mdnsRestarts == 0);  // pierwsze uruchomienie to nie restart
  CHECK(s.step(5000, true, kIpA, true) == kActionNone);
  a = s.step(kProbeEveryMs, true, kIpA, true);
  CHECK(has(a, kActionProbeServer) && !has(a, kActionRestartMdns));
}

TEST(nadzor_zerwane_wifi_proby_co_10_s_co_trzecia_pelna) {
  LinkSupervisor s;
  s.step(0, true, kIpA, true);
  uint32_t a = s.step(1000, false, 0, true);
  CHECK(has(a, kActionReconnect) && !has(a, kActionFullReconnect));
  CHECK(s.stats().linkDrops == 1 && s.stats().downSinceMs == 1000);
  CHECK(s.step(5000, false, 0, true) == kActionNone);  // za wcześnie
  a = s.step(1000 + kReconnectEveryMs, false, 0, true);
  CHECK(has(a, kActionReconnect) && !has(a, kActionFullReconnect));
  a = s.step(1000 + 2 * kReconnectEveryMs, false, 0, true);
  CHECK(has(a, kActionReconnect) && has(a, kActionFullReconnect));
  CHECK(s.stats().reconnectTries == 3 && s.stats().linkDrops == 1);
}

TEST(nadzor_powrot_wifi_uruchamia_mdns_od_nowa_i_liczy_przerwe) {
  LinkSupervisor s;
  s.step(0, true, kIpA, true);
  s.step(2000, false, 0, true);
  const uint32_t a = s.step(32000, true, kIpA, true);
  CHECK(has(a, kActionRestartMdns) && !has(a, kActionReconnect));
  CHECK(s.stats().mdnsRestarts == 1 && s.stats().downSinceMs == -1 && s.stats().longestDownMs == 30000);
  CHECK(s.step(33000, true, kIpA, true) == kActionNone);
}

TEST(nadzor_zmiana_adresu_i_zapasowy_restart_mdns) {
  LinkSupervisor s;
  s.step(0, true, kIpA, true);
  CHECK(has(s.step(1000, true, kIpB, true), kActionRestartMdns));
  CHECK(!has(s.step(2000, true, kIpB, true), kActionRestartMdns));
  CHECK(has(s.step(1000 + kMdnsRefreshMs, true, kIpB, true), kActionRestartMdns));
}

TEST(nadzor_mdns_ktory_sie_nie_uruchomil_jest_ponawiany_co_30_s) {
  LinkSupervisor s;
  s.step(0, true, kIpA, false);
  CHECK(!has(s.step(10000, true, kIpA, false), kActionRestartMdns));
  CHECK(has(s.step(kMdnsRetryMs, true, kIpA, false), kActionRestartMdns));
  CHECK(s.stats().mdnsRestarts == 1);
}

TEST(nadzor_serwer_uruchamiany_od_nowa_po_dwoch_nieudanych_sprawdzeniach) {
  LinkSupervisor s;
  CHECK(!s.serverProbeResult(false));  // jedna porażka to jeszcze nie powód
  CHECK(!s.serverProbeResult(true));   // udane sprawdzenie zeruje licznik
  CHECK(!s.serverProbeResult(false));
  CHECK(s.serverProbeResult(false));
  CHECK(s.stats().serverRestarts == 1 && s.stats().serverProbeFails == 3);
  CHECK(!s.serverProbeResult(false));  // po restarcie liczymy od nowa
}

TEST(nadzor_start_bez_wifi_nie_liczy_sie_jako_utrata) {
  LinkSupervisor s;
  const uint32_t a = s.step(0, false, 0, false);
  CHECK(has(a, kActionReconnect));
  CHECK(s.stats().linkDrops == 0 && s.stats().downSinceMs == 0);
  s.step(20000, true, kIpA, false);
  CHECK(s.stats().downSinceMs == -1 && s.stats().mdnsRestarts == 0);
}
