#include "dziennik_awarii.h"
#include "nadzor_lacza.h"
#include "pilot.h"
#include "testing.h"

using namespace tablica::fw;

namespace {
constexpr uint32_t kIpA = 0xC0A80117;
constexpr uint32_t kIpB = 0xC0A80142;
bool has(uint32_t actions, LinkAction a) { return (actions & a) != 0; }
}  // namespace

TEST(nadzor_start_uruchamia_mdns_raz_bez_sprawdzania_serwera_przez_siec) {
  LinkSupervisor s;
  uint32_t a = s.step(0, true, kIpA, false);
  CHECK(has(a, kActionRestartMdns) && !has(a, kActionRestartServer) && !has(a, kActionReconnect));
  CHECK(s.stats().mdnsRestarts == 0);  // pierwsze uruchomienie to nie restart
  CHECK(s.step(5000, true, kIpA, true) == kActionNone);
  a = s.step(kServerCheckEveryMs, true, kIpA, true);
  CHECK(!has(a, kActionRestartServer) && !has(a, kActionRestartMdns));  // step nigdy nie każe ruszać serwera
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

TEST(nadzor_zmiana_adresu_restartuje_mdns_a_bez_zmian_nie_odswieza_co_10_min) {
  LinkSupervisor s;
  s.step(0, true, kIpA, true);
  CHECK(has(s.step(1000, true, kIpB, true), kActionRestartMdns));
  CHECK(!has(s.step(2000, true, kIpB, true), kActionRestartMdns));
  CHECK(!has(s.step(1000 + 10 * 60 * 1000, true, kIpB, true), kActionRestartMdns));
  CHECK(!has(s.step(1000 + 60 * 60 * 1000, true, kIpB, true), kActionRestartMdns));
}

TEST(nadzor_mdns_ktory_sie_nie_uruchomil_jest_ponawiany_co_30_s) {
  LinkSupervisor s;
  s.step(0, true, kIpA, false);
  CHECK(!has(s.step(10000, true, kIpA, false), kActionRestartMdns));
  CHECK(has(s.step(kMdnsRetryMs, true, kIpA, false), kActionRestartMdns));
  CHECK(s.stats().mdnsRestarts == 1);
}

TEST(nadzor_zdrowy_serwer_nigdy_nie_jest_restartowany) {
  // Licznik obiegów rośnie, uchwyt ważny: ani jednego restartu przez 2 godziny, także bez żadnych zapytań.
  LinkSupervisor s;
  uint32_t heartbeat = 1;
  for (int64_t t = 0; t <= 2 * 60 * 60 * 1000; t += 1000) {
    heartbeat += 200;
    CHECK(s.checkServer(t, heartbeat, 0, true) == kActionNone);
  }
  CHECK(s.stats().serverRestarts == 0 && s.stats().serverProbeFails == 0);
}

TEST(nadzor_serwer_po_trzech_porazkach_z_rzedu_i_nie_czesciej_niz_co_10_minut) {
  LinkSupervisor s;
  CHECK(s.checkServer(0, 5, 0, true) == kActionNone);
  CHECK(s.checkServer(kServerCheckEveryMs, 5, 0, true) == kActionNone);          // stoi 1
  CHECK(s.checkServer(2 * kServerCheckEveryMs, 5, 0, true) == kActionNone);      // stoi 2
  CHECK(s.checkServer(2 * kServerCheckEveryMs + 1000, 5, 0, true) == kActionNone);  // przed okresem
  CHECK(s.checkServer(3 * kServerCheckEveryMs, 5, 0, true) == kActionRestartServer);  // stoi 3
  CHECK(s.stats().serverRestarts == 1 && s.stats().serverProbeFails == 3);
  // Kolejne trzy porażki zaraz potem: jeszcze nie wolno (mniej niż 10 minut).
  for (int i = 4; i <= 6; ++i) CHECK(s.checkServer(i * kServerCheckEveryMs, 5, 0, true) == kActionNone);
  CHECK(s.stats().serverRestarts == 1);
  // Po 10 minutach od restartu wolno znowu.
  CHECK(s.checkServer(3 * kServerCheckEveryMs + kServerRestartMinGapMs, 5, 0, true) == kActionRestartServer);
  CHECK(s.stats().serverRestarts == 2);
}

TEST(nadzor_udane_sprawdzenie_zeruje_porazki_a_niewazny_uchwyt_to_porazka) {
  LinkSupervisor s;
  s.checkServer(0, 1, 0, true);
  CHECK(s.checkServer(kServerCheckEveryMs, 1, 0, true) == kActionNone);      // 1
  CHECK(s.checkServer(2 * kServerCheckEveryMs, 2, 0, true) == kActionNone);  // żyje: zero
  CHECK(s.checkServer(3 * kServerCheckEveryMs, 3, 0, false) == kActionNone);  // uchwyt: 1
  CHECK(s.checkServer(4 * kServerCheckEveryMs, 4, 0, false) == kActionNone);  // 2
  CHECK(s.checkServer(5 * kServerCheckEveryMs, 5, 7, false) == kActionRestartServer);  // 3
  CHECK(s.stats().serverRequests == 7);
}

TEST(nadzor_start_bez_wifi_nie_liczy_sie_jako_utrata) {
  LinkSupervisor s;
  const uint32_t a = s.step(0, false, 0, false);
  CHECK(has(a, kActionReconnect));
  CHECK(s.stats().linkDrops == 0 && s.stats().downSinceMs == 0);
  s.step(20000, true, kIpA, false);
  CHECK(s.stats().downSinceMs == -1 && s.stats().mdnsRestarts == 0);
}

TEST(dziennik_awarii_trzyma_10_ostatnich_wpisow_i_trafia_do_stanu) {
  std::string stored;
  for (int i = 1; i <= 12; ++i) stored = appendCrashLog(stored, "wpis " + std::to_string(i));
  const std::vector<std::string> lines = crashLogLines(stored);
  CHECK(lines.size() == 10 && lines.front() == "wpis 3" && lines.back() == "wpis 12");
  CHECK(appendCrashLog("a", "b\nc") == "a\nb c");  // wpis nie może zawierać nowej linii
  PilotStatus status;
  status.crashLog = lines;
  status.serverRequests = 42;
  const std::string json = statusJson(status);
  const std::string diag = diagnosticsJson(status);
  CHECK(diag.find("\"dziennik\":[\"wpis 3\"") != std::string::npos && diag.find("\"wpis 12\"]") != std::string::npos);
  CHECK(json.find("\"dziennik\"") == std::string::npos);  // rzadko czytane wiersze nie jadą z /api/stan
  CHECK(json.find("\"serwerZapytania\":42") != std::string::npos);
}

TEST(nadzor_kazde_dzialanie_ma_powod_do_dziennika) {
  LinkSupervisor s;
  s.step(0, true, kIpA, false);
  CHECK(s.reason() == "nadzor: mDNS od nowa, pierwsze uruchomienie");
  s.step(2000, false, 0, true);
  s.step(2000 + kReconnectEveryMs, false, 0, true);
  CHECK(s.reason().find("nadzor: WiFi zerwane, od ") == 0 && s.reason().find("proba 2 (reconnect)") != std::string::npos);
  s.step(2000 + 2 * kReconnectEveryMs, false, 0, true);
  CHECK(s.reason().find("proba 3 (pelne laczenie)") != std::string::npos);
  s.step(40000, true, kIpA, true);
  CHECK(s.reason().find("mDNS od nowa, powrot WiFi po ") != std::string::npos);
  s.step(41000, true, kIpB, true);
  CHECK(s.reason() == "nadzor: mDNS od nowa, zmiana adresu IP");
  LinkSupervisor t;
  t.step(0, true, kIpA, false);
  t.step(kMdnsRetryMs, true, kIpA, false);
  CHECK(t.reason().find("sie nie uruchomil") != std::string::npos);
  LinkSupervisor u;
  u.checkServer(0, 5, 0, true);
  u.checkServer(kServerCheckEveryMs, 5, 0, true);
  u.checkServer(2 * kServerCheckEveryMs, 5, 0, true);
  CHECK(u.checkServer(3 * kServerCheckEveryMs, 5, 0, true) == kActionRestartServer);
  CHECK(u.reason().find("restart serwera pilota, 3 kontrole z rzedu") != std::string::npos);
  CHECK(u.reason().find("licznik obiegow stoi") != std::string::npos && u.reason().find("restart nr 1") != std::string::npos);
}

TEST(dziennik_awarii_scala_powtarzane_proby_w_jeden_wpis) {
  std::string stored = appendCrashLog("", "2026-12-04 10:00 UTC | start | praca 0s");
  stored = appendCrashLog(stored, "2026-12-04 10:01 UTC | nadzor: WiFi zerwane, od 5 s, proba 1 (reconnect) | praca 61s", true);
  stored = appendCrashLog(stored, "2026-12-04 10:02 UTC | nadzor: WiFi zerwane, od 65 s, proba 7 (reconnect) | praca 121s", true);
  stored = appendCrashLog(stored, "2026-12-04 10:03 UTC | nadzor: WiFi zerwane, od 125 s, proba 13 (pelne laczenie) | praca 181s", true);
  std::vector<std::string> lines = crashLogLines(stored);
  CHECK(lines.size() == 2 && lines[1].find("proba 13") != std::string::npos);
  CHECK(crashLogKind(lines[1]) == "nadzor: WiFi zerwane");
  // Inny rodzaj wpisu nie jest scalany, a bez merge nic nie jest scalane.
  stored = appendCrashLog(stored, "2026-12-04 10:04 UTC | nadzor: mDNS od nowa, powrot WiFi po 200 s | praca 241s", true);
  CHECK(crashLogLines(stored).size() == 3);
  stored = appendCrashLog(stored, "2026-12-04 10:05 UTC | nadzor: mDNS od nowa, zmiana adresu IP | praca 300s");
  CHECK(crashLogLines(stored).size() == 4);
}

TEST(dziennik_wpisy_bez_czasu_dostaja_godzine_po_synchronizacji) {
  using namespace tablica::fw;
  // Start o 2026-12-04 10:00:00 UTC = 1796378400 s od 1970.
  const int64_t boot = 1796378400;
  const std::string untimed = untimedMarker(0xa3f1);
  CHECK(untimed == "bez czasu #a3f1");
  std::string log;
  log = appendCrashLog(log, "bez czasu #11aa | stary wpis | praca 50s | restart: x");
  log = appendCrashLog(log, untimed + " | wifi zerwane | praca 11s | restart: x");
  log = appendCrashLog(log, untimed + " | mDNS | praca 3725s | restart: x");
  log = appendCrashLog(log, "2026-12-03 08:00 UTC | juz z godzina | praca 5s | restart: x");
  const std::string out = fillUntimedEntries(log, 0xa3f1, boot);
  const std::vector<std::string> lines = crashLogLines(out);
  CHECK(lines.size() == 4);
  CHECK(lines[0] == "bez czasu #11aa | stary wpis | praca 50s | restart: x");  // inne uruchomienie: bez zmian
  CHECK(lines[1] == "2026-12-04 10:00 UTC | wifi zerwane | praca 11s | restart: x");
  CHECK(lines[2] == "2026-12-04 11:02 UTC | mDNS | praca 3725s | restart: x");  // 10:00 + 1 h 2 min 5 s
  CHECK(lines[3] == "2026-12-03 08:00 UTC | juz z godzina | praca 5s | restart: x");
  CHECK(fillUntimedEntries(out, 0xa3f1, boot) == out);  // drugi raz nic nie zmienia
}

TEST(nadzor_krotkie_zerwanie_wifi_nie_restartuje_mdns) {
  LinkSupervisor s;
  s.step(0, true, kIpA, true);
  s.step(1000, false, 0, true);
  const uint32_t a = s.step(3000, true, kIpA, true);  // zerwanie 2 s, ten sam adres
  CHECK(!has(a, kActionRestartMdns) && s.stats().mdnsRestarts == 0 && s.stats().linkDrops == 1);
}

TEST(nadzor_50_zerwan_wifi_nie_gromadzi_stanu_a_restarty_mdns_tylko_po_dlugich) {
  LinkSupervisor s;
  int64_t t = 0;
  s.step(t, true, kIpA, true);
  int restarts = 0;
  for (int i = 0; i < 50; ++i) {  // 50 krótkich zerwań po 2 s: zero restartów mDNS
    t += 60000;
    s.step(t, false, 0, true);
    t += 2000;
    if (has(s.step(t, true, kIpA, true), kActionRestartMdns)) ++restarts;
  }
  CHECK(restarts == 0 && s.stats().linkDrops == 50 && s.stats().mdnsRestarts == 0);
  for (int i = 0; i < 50; ++i) {  // 50 długich: dokładnie po jednym restarcie, bez dodatkowych
    t += 60000;
    s.step(t, false, 0, true);
    t += 20000;
    if (has(s.step(t, true, kIpA, true), kActionRestartMdns)) ++restarts;
    CHECK(!has(s.step(t + 1000, true, kIpA, true), kActionRestartMdns));
  }
  CHECK(restarts == 50 && s.stats().mdnsRestarts == 50 && s.stats().downSinceMs == -1);
  CHECK(s.reason().size() < 200);  // powód nie rośnie z liczbą zerwań
}