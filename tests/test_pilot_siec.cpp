// Pilot z telefonu: parowanie PIN-em, ciasteczka, adresy, ograniczenie odświeżania, opis stanu.
#include <string>

#include "calendar_data.h"
#include "civil_time.h"
#include "konfiguracja.h"
#include "pilot.h"
#include "pliki_dodatkowe.h"
#include "spolki_data.h"
#include "testing.h"

using namespace tablica;
using namespace tablica::fw;

namespace {
const uint32_t kRandomA[4] = {0x01234567u, 0x89abcdefu, 0xfedcba98u, 0x76543210u};
const uint32_t kRandomB[4] = {0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u};
bool contains(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
}  // namespace

TEST(pilot_pin_ma_szesc_cyfr_i_jest_ten_sam_do_wygasniecia) {
  PilotAuth auth;
  const std::string pin = auth.beginPairing(1000, 123456789u);
  CHECK(pin.size() == kPinDigits);
  for (const char c : pin) CHECK(c >= '0' && c <= '9');
  CHECK(auth.beginPairing(2000, 5u) == pin);       // kolejne wołanie nie zmienia PIN-u
  CHECK(auth.pinToShow(1000 + kPinValidMs - 1) == pin);
  CHECK(auth.pinToShow(1000 + kPinValidMs).empty());  // po 2 minutach PIN przepada
  CHECK(auth.beginPairing(1000 + kPinValidMs, 987654321u) != pin);  // i powstaje nowy
}

TEST(pilot_parowanie_daje_ciasteczko_i_zuzywa_pin) {
  PilotAuth auth;
  std::string token;
  CHECK(auth.tryPin("123456", 10, kRandomA, token) == PairResult::kNoPin);  // PIN nie był pokazany
  const std::string pin = auth.beginPairing(10, 424242u);
  CHECK(auth.tryPin(pin, 20, kRandomA, token) == PairResult::kOk);
  CHECK(token == "0123456789abcdeffedcba9876543210");
  CHECK(auth.authorized("pilot=" + token));
  CHECK(auth.authorized("a=1; pilot=" + token + "; b=2"));
  CHECK(!auth.authorized("") && !auth.authorized("pilot=") && !auth.authorized("xpilot=" + token));
  CHECK(!auth.authorized("pilot=" + token.substr(0, 31) + "1"));
  CHECK(auth.tryPin(pin, 30, kRandomB, token) == PairResult::kNoPin);  // PIN działa raz
  CHECK(auth.pinToShow(30).empty());
}

TEST(pilot_zle_pin_i_przerwa_po_pieciu_probach) {
  PilotAuth auth;
  std::string token;
  const std::string pin = auth.beginPairing(0, 111111u);
  const std::string wrong = pin == "000000" ? "000001" : "000000";
  for (int i = 0; i < kMaxPinTries - 1; ++i) CHECK(auth.tryPin(wrong, 100 + i, kRandomA, token) == PairResult::kWrongPin);
  CHECK(auth.tryPin("12ab56", 200, kRandomA, token) == PairResult::kLocked);  // piąta próba
  CHECK(auth.tryPin(pin, 300, kRandomA, token) == PairResult::kLocked);       // nawet dobry PIN już nie działa
  CHECK(auth.beginPairing(300, 5u).empty());                                  // i nowego nie ma przez minutę
  CHECK(auth.pairedCount() == 0);
  CHECK(auth.beginPairing(200 + kPinCooldownMs, 222222u).size() == kPinDigits);
}

TEST(pilot_najstarszy_telefon_wypada_i_ciasteczka_przezywaja_restart) {
  PilotAuth auth;
  std::string tokens[kMaxPaired + 1];
  for (int i = 0; i < kMaxPaired + 1; ++i) {
    const uint32_t random[4] = {static_cast<uint32_t>(i + 1), 2u, 3u, 4u};
    const std::string pin = auth.beginPairing(1000 * i, 100000u + static_cast<uint32_t>(i));
    CHECK(auth.tryPin(pin, 1000 * i, random, tokens[i]) == PairResult::kOk);
  }
  CHECK(auth.pairedCount() == kMaxPaired);
  CHECK(!auth.authorized("pilot=" + tokens[0]));  // pierwszy wypadł
  for (int i = 1; i < kMaxPaired + 1; ++i) CHECK(auth.authorized("pilot=" + tokens[i]));

  PilotAuth after;
  after.load(auth.serialize());
  for (int i = 1; i < kMaxPaired + 1; ++i) CHECK(after.authorized("pilot=" + tokens[i]));
  CHECK(!after.authorized("pilot=" + tokens[0]));
  after.load("to nie sa ciasteczka,0123");  // śmieci w pamięci nie dają dostępu
  CHECK(after.pairedCount() == 0);
  auth.revokeAll();
  CHECK(!auth.authorized("pilot=" + tokens[2]) && auth.serialize().empty());
}

TEST(pilot_ciasteczko_tylko_dla_tej_strony) {
  const std::string value = cookieHeaderValue("abc");
  CHECK(contains(value, "pilot=abc") && contains(value, "HttpOnly") && contains(value, "SameSite=Strict") &&
        contains(value, "Path=/"));
}

TEST(pilot_tylko_adresy_tablicy) {
  CHECK(hostAllowed("tablica.local") && hostAllowed("tablica.local:80") && hostAllowed("tablica"));
  CHECK(hostAllowed("192.168.1.45") && hostAllowed("192.168.1.45:80"));
  CHECK(!hostAllowed("") && !hostAllowed("evil.example.com") && !hostAllowed("tablica.local.evil.com"));
  CHECK(!hostAllowed("192.168.1") && !hostAllowed("192.168.1.2.3") && !hostAllowed("192.168.1.") &&
        !hostAllowed("tablica.local:abc") && !hostAllowed("1.2.3.4x"));
  CHECK(originAllowed("", "tablica.local") && originAllowed("http://tablica.local", "tablica.local"));
  CHECK(!originAllowed("http://evil.example.com", "tablica.local") && !originAllowed("https://tablica.local", "tablica.local") &&
        !originAllowed("null", "tablica.local"));
}

TEST(pilot_odswiezanie_danych_nie_czesciej_niz_co_30_s) {
  RefreshLimiter limiter;
  CHECK(limiter.allow(1000));
  CHECK(!limiter.allow(1000 + kRefreshCooldownMs - 1));
  CHECK(limiter.allow(1000 + kRefreshCooldownMs));
}

TEST(pilot_polecenie_z_adresu) {
  Command c;
  CHECK(commandFromArgs("ekran", "3", "60", c) && c.kind == CommandKind::kShowScreen && c.value == 3 && c.minutes == 60);
  CHECK(commandFromArgs("jasniej", "", "", c) && c.kind == CommandKind::kBrighter);
  CHECK(commandFromArgs("ekran", "2", "0", c) && c.minutes == 0);
  CHECK(!commandFromArgs("ekran", "x", "", c) && !commandFromArgs("ekran", "1", "99999999", c));
  CHECK(!commandFromArgs("reset", "", "", c) && !commandFromArgs("ekran", "-", "", c));
}

TEST(pilot_kwarantanna_w_diagnostyce) {
  BoardData data;
  CHECK(parseBoardData("{\"wersja\":2,\"stopy\":[],\"kwarantanna\":[{\"poz\":\"STOPA TR\",\"wartosc\":47.5,"
                       "\"od_utc\":\"2026-12-05T10:30:00Z\"},{\"poz\":\"SPX\",\"wartosc\":\"x\"}]}", data) == ParseStatus::kOk);
  PilotStatus status;
  CHECK(contains(statusJson(status), "\"kwarantanna\":[]"));
  status.quarantine = quarantineEntries(data);
  CHECK(status.quarantine.size() == 2 && status.quarantine[1].sinceMs == 0 && !status.quarantine[1].hasValue);
  const std::string json = statusJson(status);
  CHECK(contains(json, "\"kwarantanna\":[{\"poz\":\"STOPA TR\",\"wartosc\":47.5000,\"od\":1796466600000},"
                       "{\"poz\":\"SPX\",\"wartosc\":null,\"od\":0}]"));
  // Obcy znak w nazwie nie psuje JSON-a.
  status.quarantine[0].name = "A\"B";
  CHECK(contains(statusJson(status), "\"poz\":\"AB\""));
}

TEST(pilot_kontrola_serii_w_diagnostyce) {
  BoardData data;
  CHECK(parseBoardData("{\"wersja\":2,\"stopy\":[],\"kontrola_serii\":[{\"poz\":\"SPX\",\"powod\":\"ZAMROZONA\","
                       "\"data\":\"2026-12-01\"}]}", data) == ParseStatus::kOk);
  PilotStatus status;
  CHECK(contains(statusJson(status), "\"kontrolaSerii\":[]"));
  status.seriesNotes = data.seriesNotes;
  CHECK(contains(statusJson(status), "\"kontrolaSerii\":[{\"poz\":\"SPX\",\"powod\":\"ZAMROZONA\",\"data\":\"2026-12-01\"}]"));
}

TEST(pilot_kalendarz_przypomina_o_pozycjach_bez_daty) {
  BoardData data;
  PilotStatus status;
  fillCalendarStatus(data, status, -1);  // bez pliku kalendarz.json
  CHECK(!status.calendarLoaded);
  CHECK(contains(statusJson(status), "\"kalendarzWczytany\":false,\"kalendarzBezDaty\":[]"));
  CalendarData cal;
  CHECK(parseCalendar("{\"wersja\":1,\"zdarzenia\":[],\"bez_daty\":[[\"PL\",\"PKB\"],[\"EZ\",\"BEZROBOCIE\"]]}", cal) == ParseStatus::kOk);
  data.calendar = &cal;
  fillCalendarStatus(data, status, -1);
  CHECK(status.calendarLoaded && status.calendarUndated.size() == 2);
  CHECK(contains(statusJson(status), "\"kalendarzWczytany\":true,\"kalendarzBezDaty\":[\"PL PKB\",\"EZ BEZROBOCIE\"],\"kalendarzBezWyn\":[]"));
}

TEST(pilot_kalendarz_ostrzega_o_decyzji_banku_bez_wyn) {
  CalendarData cal;
  CHECK(parseCalendar("{\"wersja\":1,\"zdarzenia\":[{\"id\":\"f\",\"kraj\":\"US\",\"etykieta\":\"FOMC\",\"waznosc\":3,\"rodzaj\":\"bank\","
                      "\"dzien\":\"2026-12-09\",\"utc\":\"2026-12-09T19:00:00Z\",\"godzina_status\":\"zwyczajowa\"}]}", cal) == ParseStatus::kOk);
  BoardData data;
  data.calendar = &cal;
  PilotStatus status;
  fillCalendarStatus(data, status, tablica::utcMsFromCivil(2026, 12, 9, 19, 29));
  CHECK(status.calendarLate.empty());
  fillCalendarStatus(data, status, tablica::utcMsFromCivil(2026, 12, 9, 19, 47));
  CHECK(status.calendarLate.size() == 1);
  CHECK(contains(statusJson(status), "\"kalendarzBezWyn\":[\"US FOMC: decyzja 20:00 (09.12), brak WYN 47 min po terminie\"]"));
  fillCalendarStatus(data, status, tablica::utcMsFromCivil(2026, 12, 24, 19, 0));  // po 14 dniach
  CHECK(status.calendarLate.empty());
}

TEST(pilot_stan_jako_json_czytelny_dla_rdzenia) {
  PilotStatus status;
  status.version = "abc1234\"x";  // cudzysłów jest usuwany
  status.screen = 3;
  status.manual = true;
  status.manualUntilMs = 1764676800000;
  status.brightness = 62.55;
  status.brightnessDelta = -10;
  status.dataGeneratedMs = 1764670000000;
  status.lastFetchMs = 1764671000000;
  status.lastFetchState = 2;
  status.amps = 1.234;
  status.freeHeap = 123456;
  status.minFreeInternal = 40000;
  status.wifiRssi = -61;
  const std::string json = statusJson(status);
  CHECK(contains(json, "\"wersja\":\"abc1234x\"") && contains(json, "\"ekran\":3") && contains(json, "\"reczny\":true"));
  CHECK(contains(json, "\"recznyDo\":1764676800000") && contains(json, "\"jasnoscReczna\":-10"));
  CHECK(contains(json, "\"daneZ\":1764670000000") && contains(json, "\"pobranieStan\":2") && contains(json, "\"prad\":1.23"));
  CHECK(contains(json, "\"rssi\":-61") && contains(json, "\"wygaszona\":false"));
  CHECK(contains(json, "\"klatkaMs\":0") && contains(json, "\"restart\":\"\"") && contains(json, "\"samolotyKod\":0"));
  CHECK(contains(json, "\"pradSredni\":0.000") && contains(json, "\"pradSekund\":0") && contains(json, "\"pradTeraz\":0.000"));
  // Ten sam bufor używany po raz drugi daje ten sam tekst i nie zmniejsza pojemności (stały bufor w PSRAM).
  std::string reused = "stara zawartosc";
  statusJsonInto(status, reused);
  CHECK(reused == json);
  CHECK(reused.capacity() >= 8192);
  const size_t capacity = reused.capacity();
  status.pilotMemory = {"pilot: po WiFi: 1 B", "zapytania 3"};
  diagnosticsJsonInto(status, reused);
  CHECK(reused.capacity() == capacity);
  CHECK(contains(reused, "\"pilotPamiec\":[\"pilot: po WiFi: 1 B\",\"zapytania 3\"]"));
  CHECK(!contains(json, "\"pilotPamiec\""));
  status.pilotMemory.clear();
  status.frameMs = 87;
  status.uptimeS = 90061;
  status.resetReason = "watchdog";
  status.fetchErrorMs = 1764670000000;
  status.planesMs = 1764670100000;
  status.planesStatus = 200;
  status.planesErrorMs = 1764670050000;
  status.planesErrorStatus = -1;
  const std::string diag = statusJson(status);
  CHECK(contains(diag, "\"klatkaMs\":87") && contains(diag, "\"odStartuS\":90061") && contains(diag, "\"restart\":\"watchdog\""));
  CHECK(contains(diag, "\"pobranieBlad\":1764670000000") && contains(diag, "\"samolotyKod\":200"));
  CHECK(contains(diag, "\"samolotyBladCzas\":1764670050000") && contains(diag, "\"samolotyBladKod\":-1"));
  CHECK(contains(diag, "\"aktualizacjaCzeka\":false") && contains(diag, "\"powrot\":false") && contains(diag, "\"slot\":\"\""));
  CHECK(contains(diag, "\"pobranieBladOpis\":\"\"") && contains(diag, "\"tlsPsram\":false") && contains(diag, "\"pamiecWewBlok\":0"));
  status.fetchFailure = "HTTP 400 (odpowiedź: x); pamięć wewnętrzna wolna 31 KB, największy blok 12 KB";
  status.largestInternal = 12288;
  status.tlsExternal = true;
  status.fetchStackFree = 4096;
  const std::string cause = statusJson(status);
  CHECK(contains(cause, "\"pobranieBladOpis\":\"HTTP 400") && contains(cause, "\"pamiecWewBlok\":12288"));
  CHECK(contains(cause, "\"tlsPsram\":true") && contains(cause, "\"stosPobierania\":4096"));
  status.fetchFailure.clear();
  CHECK(contains(diag, "\"siecPowrot\":false"));
  status.networkReverted = true;
  CHECK(contains(statusJson(status), "\"siecPowrot\":true"));
  status.networkReverted = false;
  status.slot = "app1";
  status.updatePending = true;
  status.confirmSeconds = 123;
  status.rolledBack = true;
  const std::string ota = statusJson(status);
  CHECK(contains(ota, "\"slot\":\"app1\"") && contains(ota, "\"aktualizacjaCzeka\":true"));
  CHECK(contains(ota, "\"doPotwierdzeniaS\":123") && contains(ota, "\"powrot\":true"));
  CHECK(contains(diag, "\"ip\":\"\"") && contains(diag, "\"wifiRozlaczenia\":0") && contains(diag, "\"wifiRozlaczenieTemuS\":-1"));
  CHECK(contains(diag, "\"serwerRestarty\":0") && contains(diag, "\"mdnsDziala\":false") && contains(diag, "\"mdnsRestarty\":0"));
  status.ip = "192.168.1.23";
  status.wifiDisconnects = 4;
  status.wifiLastReason = 201;
  status.wifiLastDisconnectAgoS = 75;
  status.wifiDownS = 12;
  status.wifiLongestDownS = 300;
  status.wifiReconnectTries = 9;
  status.serverRestarts = 2;
  status.serverProbeFails = 5;
  status.mdnsRunning = true;
  status.mdnsRestarts = 7;
  const std::string link = statusJson(status);
  CHECK(contains(link, "\"ip\":\"192.168.1.23\"") && contains(link, "\"wifiRozlaczenia\":4"));
  CHECK(contains(link, "\"wifiRozlaczenieKod\":201") && contains(link, "\"wifiRozlaczenieTemuS\":75"));
  CHECK(contains(link, "\"wifiBrakS\":12") && contains(link, "\"wifiNajdluzszaPrzerwaS\":300") && contains(link, "\"wifiProby\":9"));
  CHECK(contains(link, "\"serwerRestarty\":2") && contains(link, "\"serwerBledySprawdzenia\":5"));
  CHECK(contains(link, "\"mdnsDziala\":true") && contains(link, "\"mdnsRestarty\":7"));
  CHECK(contains(diag, "\"lux\":-1.0") && contains(diag, "\"autoProcent\":-1.0"));
  status.lux = 123.45;
  status.autoPercent = 42.0;
  const std::string light = statusJson(status);
  CHECK(contains(light, "\"lux\":123.5") || contains(light, "\"lux\":123.4"));
  CHECK(contains(light, "\"autoProcent\":42.0"));
  CHECK(json.front() == '{' && json.back() == '}');
  CHECK(!contains(json, ",}") && !contains(json, "{,"));
}

TEST(siec_i_token_w_jednym_wpisie_odporne_na_przerwany_zapis) {
  const std::string packed = packCredentials("Dom:5G", "ha:slo\n#1", "ghp_abc");
  std::string name, pass, token;
  CHECK(unpackCredentials(packed, name, pass, token));
  CHECK(name == "Dom:5G" && pass == "ha:slo\n#1" && token == "ghp_abc");
  CHECK(unpackCredentials(packCredentials("", "", ""), name, pass, token) && name.empty() && token.empty());
  // Kazdy ucięty wpis i kazda zmiana jednego znaku musi byc odrzucona (zachowujemy poprzednie dane).
  for (std::size_t cut = 0; cut < packed.size(); ++cut) CHECK(!unpackCredentials(packed.substr(0, cut), name, pass, token));
  for (std::size_t i = 0; i < packed.size(); ++i) {
    std::string bad = packed;
    bad[i] = static_cast<char>(bad[i] ^ 0x01);
    CHECK(!unpackCredentials(bad, name, pass, token));
  }
  CHECK(!unpackCredentials("", name, pass, token) && !unpackCredentials("S1:", name, pass, token));
}

TEST(pilot_ustawienie_w_formularzu_portalu) {
  DeviceConfig config;
  CHECK(!config.settings.remoteEnabled);
  CHECK(applyForm(config, "dom_szer=&dom_dlug=&pilot=1").empty() && config.settings.remoteEnabled);
  CHECK(contains(settingsPage(config, "x", ""), "name=\"pilot\""));
  CHECK(applyForm(config, "limit=3").empty() && config.settings.remoteEnabled);  // formularz bez tego pola nie zmienia
  CHECK(applyForm(config, "dom_szer=&dom_dlug=").empty() && !config.settings.remoteEnabled);  // odznaczony haczyk
  CHECK(!config.settings.autoBrightness);  // czujnik światła domyślnie wyłączony
  CHECK(applyForm(config, "dom_szer=&dom_dlug=&autojasnosc=1").empty() && config.settings.autoBrightness);
  CHECK(applyForm(config, "limit=3").empty() && config.settings.autoBrightness);
  CHECK(applyForm(config, "dom_szer=&dom_dlug=").empty() && !config.settings.autoBrightness);
  CHECK(applyForm(config, "dom_szer=&dom_dlug=&jasnosc_slonce=1&slonce_dzien=8&slonce_noc=-4").empty());
  CHECK(config.settings.sunBrightness && config.settings.sunDayAltitude == 8 && config.settings.sunNightAltitude == -4);
  CHECK(applyForm(config, "limit=3").empty() && config.settings.sunBrightness);  // formularz bez tego pola nie zmienia
  CHECK(applyForm(config, "dom_szer=&dom_dlug=").empty() && !config.settings.sunBrightness);
}

TEST(diagnostyka_etykiety_stosow_zgodne_z_prawdziwymi_rozmiarami) {
  // Rozmiary z kodu tworzącego zadania (audyt C-09): loopTask 16 KB (nie 8 KB), pilot 5120 (nie 10240), httpd 7168.
  CHECK(kStackLoop == 16384 && kStackFetch == 10240 && kStackSupervisor == 6144);
  CHECK(kStackPilot == 5120 && kStackHttpd == 7168 && kStackCompute == 4096 && kStackPlanes == 8192);
  CHECK(taskStackLine("loopTask", kStackLoop, 5000) == "loopTask: stos 16384 B, wolne co najmniej 5000 B");
  CHECK(taskStackLine("pilot", kStackPilot, 900) == "pilot: stos 5120 B, wolne co najmniej 900 B");
  CHECK(taskStackLine("httpd", kStackHttpd, 2048) == "httpd: stos 7168 B, wolne co najmniej 2048 B");
}

TEST(pilot_diagnostyka_pobran_spolek_i_kalendarza) {
  PilotStatus status;
  ExtraFilePlanner planner;
  const int64_t now = 1796466600000;
  planner.deferred(ExtraFile::kSpolki, now, 30 * 1024, 14 * 1024);
  planner.answered(ExtraFile::kCalendar, FileResult::kNew, 200, 5918, now, now - 60000, nullptr);
  status.spolkiFetch = fileFetchStatus(planner.info(ExtraFile::kSpolki));
  status.calendarFetch = fileFetchStatus(planner.info(ExtraFile::kCalendar));
  const std::string json = statusJson(status);
  CHECK(contains(json, "\"spolkiPobranie\":{\"wynik\":4,\"kod\":0,\"czas\":1796466600000,"));
  CHECK(contains(json, "\"odlozenia\":1,\"odlozWolne\":30720,\"odlozBlok\":14336,\"licz\":[0,0,0],\"wczytany\":false}"));
  CHECK(contains(json, "\"kalendarzPobranie\":{\"wynik\":1,\"kod\":200,\"czas\":1796466600000,\"nowyCzas\":1796466600000,"
                       "\"wygenerowano\":1796466540000,"));
  CHECK(contains(json, "\"rozmiar\":5918,"));
  CHECK(contains(json, "\"spolkiWczytane\":false,\"spolkiDiag\":[]"));
  // Wpisy spolkiDiagnostics idą do stanu.
  BoardData data;
  SpolkiData spolki;
  CHECK(parseSpolki("{\"wersja\":1,\"wig20\":{\"spolki\":[{\"t\":\"PKN\",\"waga\":9,\"zam\":true,\"kurs\":10,\"zm\":{\"D\":1}},"
                    "{\"t\":\"ALE\",\"waga\":8}]}}", spolki) == ParseStatus::kOk);
  data.spolki = &spolki;
  fillSpolkiStatus(data, status);
  CHECK(status.spolkiLoaded && status.spolkiDiag.size() == 2);
  CHECK(contains(statusJson(status), "\"spolkiWczytane\":true,\"spolkiDiag\":[\"WIG20 PKN: seria zamrozona (wolumen 0), B/D\","
                                      "\"WIG20 ALE: brak danych, B/D\"]"));
}
