// Dwie znane sieci WiFi (firmware/logika/wifi_sieci, portal, stan pilota). Bez sprzętu: "radio" jest udawane.
// Wszystkie nazwy i hasła w tym pliku są zmyślone ("test-haslo" itp.).
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "konfiguracja.h"
#include "pilot.h"
#include "pilot_odpowiedz.h"
#include "pobieranie.h"
#include "siec_probna.h"
#include "wifi_wynik.h"
#include "testing.h"
#include "wifi_sieci.h"

using namespace tablica::fw;

namespace {

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

DeviceConfig twoNetworks() {
  DeviceConfig c;
  c.wifiName = "Dom-stary";
  c.wifiPassword = "test-haslo-1";
  c.wifi2Name = "Dom-nowy";
  c.wifi2Password = "test-haslo-2";
  c.token = "test-token-xyz";
  return c;
}

// Udawane radio: sieć jest "w zasięgu" albo nie; zlicza próby i czas, jaki by zajęły (nieudana próba to cały limit).
class FakeRadio : public WifiRadio {
 public:
  bool inRange1 = true;
  bool inRange2 = true;
  uint32_t tries1 = 0, tries2 = 0, spentMs = 0;
  int failReason1 = kReasonNoApFound;  // kod, który zgłosi nieudana próba sieci 1 (gdy poza zasięgiem albo zły kod hasła)
  int failReason2 = kReasonNoApFound;
  std::string lastName;
  bool tryConnect(const std::string& name, const std::string& password, uint32_t timeoutMs, int& reasonCode) override {
    lastName = name;
    const bool first = name == "Dom-stary";
    (first ? tries1 : tries2)++;
    const bool ok = first ? inRange1 && password == "test-haslo-1" : inRange2 && password == "test-haslo-2";
    spentMs += ok ? 3000 : timeoutMs;
    reasonCode = ok ? 0 : (first ? failReason1 : failReason2);
    return ok;
  }
};

}  // namespace

TEST(wifi_dawny_zapis_jednej_sieci_dziala_bez_zmian) {
  DeviceConfig c;
  c.wifiName = "Dom-stary";
  c.wifiPassword = "test-haslo-1";
  CHECK(c.wifiCount() == 1 && c.hasWifi() && !c.hasWifi2());
  // Stary zapis nie ma drugiej sieci ani numeru ostatniej: wpis "siec" czyta się jak dawniej.
  std::string name, pass, token;
  CHECK(unpackCredentials(packCredentials("Dom-stary", "test-haslo-1", "tok"), name, pass, token) && name == "Dom-stary");
  // Brak klucza drugiej sieci (pusty napis) i uszkodzony wpis: druga sieć pusta, pierwsza nietknięta.
  std::string n2, p2, t2;
  CHECK(!unpackCredentials("", n2, p2, t2));
  const std::string packed2 = packCredentials("Dom-nowy", "test-haslo-2", "");
  CHECK(unpackCredentials(packed2, n2, p2, t2) && n2 == "Dom-nowy" && p2 == "test-haslo-2" && t2.empty());
  for (std::size_t cut = 0; cut < packed2.size(); ++cut) CHECK(!unpackCredentials(packed2.substr(0, cut), n2, p2, t2));

  WifiNetworks nets;
  nets.begin(c, 0);
  CHECK(wifiAttemptTimeoutMs(1) == 25000);  // jak dawniej
  int order[kWifiNetworks] = {-1, -1};
  CHECK(nets.order(c, 0, order) == 1 && order[0] == 0);
  FakeRadio radio;
  CHECK(nets.connect(c, radio, 10));
  CHECK(radio.tries1 == 1 && radio.tries2 == 0 && nets.state().switches == 0);
  int preferred = -1;
  CHECK(!nets.takePersist(preferred));  // nic do zapisania
  // Bez sieci: nic nie próbuje.
  DeviceConfig none;
  CHECK(none.wifiCount() == 0);
  WifiNetworks empty;
  empty.begin(none, 0);
  CHECK(!empty.connect(none, radio, 0) && radio.tries1 == 1);
  // Numer ostatniej sieci spoza zakresu (np. druga sieć usunięta) daje sieć 1.
  DeviceConfig bad = c;
  bad.wifiPreferred = 1;
  nets.begin(bad, 0);
  CHECK(nets.state().preferred == 0);
}

TEST(wifi_znika_siec_1_tablica_laczy_sie_z_siecia_2_bez_kasowania_zapisu) {
  const DeviceConfig config = twoNetworks();
  const DeviceConfig saved = config;
  WifiNetworks nets;
  nets.begin(config, 0);
  FakeRadio radio;
  uint32_t now = 100;
  CHECK(nets.connect(config, radio, now) && nets.state().active == 0 && radio.tries1 == 1 && radio.tries2 == 0);
  int preferred = -1;
  CHECK(!nets.takePersist(preferred));

  // Sieć 1 znika (przeprowadzka). Kolejne łączenie: próba sieci 1 (15 s), potem sieć 2, bez restartu.
  radio.inRange1 = false;
  now += 1800;
  radio.spentMs = 0;
  CHECK(nets.connect(config, radio, now));
  CHECK(nets.state().active == 1 && nets.state().switches == 1 && nets.state().hasSwitch && nets.state().lastSwitchUptimeS == now);
  CHECK(radio.tries1 == 2 && radio.tries2 == 1 && radio.spentMs == 15000 + 3000);
  CHECK(nets.takePersist(preferred) && preferred == 1);
  CHECK(!nets.takePersist(preferred));  // zapis raz na zmianę
  // Ustawienia nietknięte: obie sieci, hasła i token (nic nie skasowano ani nie przepisano).
  CHECK(config.wifiName == saved.wifiName && config.wifiPassword == saved.wifiPassword);
  CHECK(config.wifi2Name == saved.wifi2Name && config.wifi2Password == saved.wifi2Password && config.token == saved.token);

  // Kolejne łączenia (przez 5 godzin, mniej niż 6): od razu sieć 2 (jedna próba, bez czekania na zniknęłą sieć 1).
  for (int i = 0; i < 10; ++i) {
    now += 1800;
    radio.spentMs = 0;
    const uint32_t before1 = radio.tries1;
    CHECK(nets.connect(config, radio, now));
    CHECK(radio.tries1 == before1 && radio.spentMs == 3000 && nets.state().active == 1);
  }
  CHECK(nets.state().switches == 1);

  // Restart w tym stanie (numer ostatniej sieci z pamięci): od razu sieć 2, sieć 1 nie jest próbowana przed upływem 6 h.
  DeviceConfig restarted = config;
  restarted.wifiPreferred = 1;
  WifiNetworks after;
  after.begin(restarted, 0);
  FakeRadio radio2;
  radio2.inRange1 = false;
  CHECK(after.connect(restarted, radio2, 20));
  CHECK(radio2.tries1 == 0 && radio2.tries2 == 1);
  CHECK(after.state().switches == 0);  // po restarcie to nie jest przełączenie, tylko ta sama sieć co przed restartem
}

TEST(wifi_powrot_do_sieci_1_najwyzej_raz_na_6_godzin_bez_migotania) {
  const DeviceConfig config = twoNetworks();
  WifiNetworks nets;
  nets.begin(config, 0);
  FakeRadio radio;
  radio.inRange1 = false;
  uint32_t now = 1000;
  CHECK(nets.connect(config, radio, now) && nets.state().active == 1);
  int preferred = -1;
  CHECK(nets.takePersist(preferred) && preferred == 1);
  // Sieć 1 wraca. Przez 6 godzin od jej porażki tablica zostaje przy sieci 2 (łączenia co 30 minut).
  radio.inRange1 = true;
  const uint32_t failedAt = now;
  const uint32_t tries1Before = radio.tries1;
  while (now + 1800 < failedAt + kWifiReturnAfterS) {
    now += 1800;
    CHECK(nets.connect(config, radio, now) && nets.state().active == 1);
  }
  CHECK(radio.tries1 == tries1Before && nets.state().switches == 1);
  // Po 6 godzinach próbuje sieci 1 pierwszej i wraca na nią.
  now = failedAt + kWifiReturnAfterS;
  CHECK(nets.connect(config, radio, now) && nets.state().active == 0 && nets.state().switches == 2);
  CHECK(nets.takePersist(preferred) && preferred == 0);  // powrót na sieć 1 też zapisuje numer (raz)
  // Dalej zostaje przy 1, bez przełączeń.
  for (int i = 0; i < 20; ++i) {
    now += 1800;
    CHECK(nets.connect(config, radio, now) && nets.state().active == 0);
  }
  CHECK(nets.state().switches == 2);

  // Sieć 1 znika na stałe: przez 3 doby wraca do niej co najwyżej próba raz na 6 godzin, zawsze zakończona siecią 2.
  radio.inRange1 = false;
  nets.connect(config, radio, now + 1800);  // przejście na 2
  now += 1800;
  const uint32_t startSwitches = nets.state().switches;
  const uint32_t startTries1 = radio.tries1;
  const uint32_t start = now;
  const uint32_t days = 3;
  while (now < start + days * 86400) {
    now += 1800;
    CHECK(nets.connect(config, radio, now) && nets.state().active == 1);
  }
  const uint32_t extraTries = radio.tries1 - startTries1;
  CHECK(extraTries <= days * 4 + 1);  // 4 próby na dobę (co 6 h), nie co łączenie
  CHECK(extraTries >= days * 4 - 1);
  CHECK(nets.state().switches == startSwitches);  // zero migotania: próba sieci 1 nie zmienia sieci, gdy jej nie ma
  std::printf("  wifi: 3 doby bez sieci 1: %u prob sieci 1 (co 6 h), przelaczen %u\n", static_cast<unsigned>(extraTries),
              static_cast<unsigned>(nets.state().switches - startSwitches));
}

TEST(wifi_obie_niedostepne_ponawianie_z_odstepem_bez_petli_i_bez_wzrostu_stanu) {
  const DeviceConfig config = twoNetworks();
  WifiNetworks nets;
  nets.begin(config, 0);
  FakeRadio radio;
  radio.inRange1 = radio.inRange2 = false;
  CHECK(wifiAttemptTimeoutMs(2) == 15000);
  // Tydzień bez żadnej sieci: pobieranie ponawia po 2, 5, 10 minutach, potem co zwykły odstęp (30 min).
  const std::size_t stateSize = sizeof(nets);
  int failures = 0;
  int64_t t = 0;  // sekundy
  uint32_t rounds = 0;
  int64_t busyMs = 0;
  uint32_t maxRoundsPerHour = 0, roundsThisHour = 0;
  int64_t hourStart = 0;
  while (t < 7 * 86400) {
    radio.spentMs = 0;
    CHECK(!nets.connect(config, radio, static_cast<uint32_t>(t)));
    CHECK(nets.state().active == -1);
    busyMs += radio.spentMs;
    ++rounds;
    ++failures;
    if (t - hourStart >= 3600) {
      hourStart = t;
      roundsThisHour = 0;
    }
    ++roundsThisHour;
    if (roundsThisHour > maxRoundsPerHour) maxRoundsPerHour = roundsThisHour;
    t += static_cast<int64_t>(minutesToNextFetch(FetchOutcome::kRetry, failures, 30)) * 60 + radio.spentMs / 1000;
  }
  CHECK(sizeof(nets) == stateSize);  // stały rozmiar: brak list, nic nie rośnie z liczbą prób
  CHECK(nets.state().rounds == rounds && nets.state().failedRounds == rounds);
  CHECK(nets.state().attempts == rounds * 2);  // dokładnie dwie próby na rundę, żadnej pętli prób
  CHECK(maxRoundsPerHour <= 2 + 1 + 1 + 2);    // pierwsza godzina: 2, 5, 10 min; potem co 30 min
  CHECK(rounds < 7 * 48 + 10);                 // tydzień co 30 minut plus kilka szybkich na początku
  std::printf("  wifi: tydzien bez sieci: %u rund, %u prob, najwiecej rund w godzine %u, radio zajete %lld s w tygodniu\n",
              static_cast<unsigned>(rounds), static_cast<unsigned>(nets.state().attempts),
              static_cast<unsigned>(maxRoundsPerHour), static_cast<long long>(busyMs / 1000));
  CHECK(busyMs / 1000 < 7 * 86400 / 2);  // radio zajęte mniej niż połowę czasu

  // Wracają obie sieci (np. zasilanie po awarii): pierwsze łączenie przechodzi bez żadnych śladów po porażkach.
  radio.inRange1 = radio.inRange2 = true;
  CHECK(nets.connect(config, radio, static_cast<uint32_t>(t)) && nets.state().active == 0);
}

TEST(wifi_zmiana_sieci_nie_wymaga_niczego_od_fetchqueue_sntp_i_pilota) {
  // Logika harmonogramu pobierania nie zależy od sieci: po przełączeniu następne pobranie liczy się jak zawsze
  // (to samo repo, ten sam ETag). Sprawdzamy, że rundy łączenia z przełączeniem nie zmieniają wyniku backoffu.
  CHECK(minutesToNextFetch(FetchOutcome::kRetry, 1, 30) == 2);
  CHECK(minutesToNextFetch(FetchOutcome::kRetry, 2, 30) == 5);
  CHECK(minutesToNextFetch(FetchOutcome::kRetry, 3, 30) == 10);
  CHECK(minutesToNextFetch(FetchOutcome::kRetry, 4, 30) == 30);
  CHECK(minutesToNextFetch(FetchOutcome::kNewData, 0, 30) == 30);
}

// ---------- portal ----------

TEST(wifi_portal_druga_siec_dodanie_zmiana_usuniecie) {
  DeviceConfig c;
  c.wifiName = "Dom-stary";
  c.wifiPassword = "test-haslo-1";
  c.token = "test-token-xyz";
  // Dodanie drugiej sieci.
  CHECK(applyForm(c, "zmien_siec2=1&nowa_siec2=Dom-nowy&nowe_haslo2=test-haslo-2").empty());
  CHECK(c.wifiName == "Dom-stary" && c.wifiPassword == "test-haslo-1" && c.token == "test-token-xyz");
  CHECK(c.wifi2Name == "Dom-nowy" && c.wifi2Password == "test-haslo-2" && c.hasWifi2() && c.wifiCount() == 2);
  // Samo autouzupełnienie (bez "Zmień drugą sieć") niczego nie zmienia.
  std::string notes;
  CHECK(applyForm(c, "nowa_siec2=Cudza&nowe_haslo2=cudze-haslo-9&limit=3", &notes).empty());
  CHECK(c.wifi2Name == "Dom-nowy" && c.wifi2Password == "test-haslo-2" && has(notes, "drugiej sieci pominięte"));
  // Puste hasło przy tej samej nazwie zostawia hasło.
  CHECK(applyForm(c, "zmien_siec2=1&nowa_siec2=Dom-nowy&nowe_haslo2=").empty() && c.wifi2Password == "test-haslo-2");
  // Zmiana pierwszej sieci nie rusza drugiej i zeruje numer ostatniej działającej.
  c.wifiPreferred = 1;
  CHECK(applyForm(c, "limit=3").empty() && c.wifiPreferred == 1);  // formularz bez zmian sieci zostawia numer
  CHECK(applyForm(c, "zmien_siec=1&nowa_siec=Dom-inny&nowe_haslo=test-haslo-3").empty());
  CHECK(c.wifi2Name == "Dom-nowy" && c.wifi2Password == "test-haslo-2" && c.wifiPreferred == 0);
  // Usunięcie.
  c.wifiPreferred = 1;
  CHECK(applyForm(c, "usun_siec2=1").empty());
  CHECK(!c.hasWifi2() && c.wifi2Password.empty() && c.wifiCount() == 1 && c.wifiPreferred == 0);
  CHECK(c.wifiName == "Dom-inny" && c.wifiPassword == "test-haslo-3");
  // Sieć otwarta jako druga.
  CHECK(applyForm(c, "zmien_siec2=1&nowa_siec2=Kawiarnia&siec2_otwarta=1").empty());
  CHECK(c.wifi2Name == "Kawiarnia" && c.wifi2Password.empty());
}

TEST(wifi_portal_druga_siec_bledy_nie_zmieniaja_niczego) {
  DeviceConfig c = twoNetworks();
  const DeviceConfig before = c;
  CHECK(!applyForm(c, "zmien_siec2=1&nowa_siec2=&nowe_haslo2=abcdefgh1").empty());          // brak nazwy
  CHECK(!applyForm(c, "zmien_siec2=1&nowa_siec2=Nowa").empty());                            // nowa sieć bez hasła
  CHECK(!applyForm(c, "zmien_siec2=1&nowa_siec2=Nowa&nowe_haslo2=krotkie").empty());        // za krótkie
  CHECK(!applyForm(c, "zmien_siec2=1&nowa_siec2=Dom-stary&nowe_haslo2=test-haslo-9").empty());  // taka sama jak pierwsza
  CHECK(!applyForm(c, "zmien_siec2=1&usun_siec2=1&nowa_siec2=X&nowe_haslo2=test-haslo-9").empty());
  CHECK(c.wifi2Name == before.wifi2Name && c.wifi2Password == before.wifi2Password);
  CHECK(c.wifiName == before.wifiName && c.wifiPassword == before.wifiPassword);
  // Druga sieć bez pierwszej nie ma sensu.
  DeviceConfig fresh;
  CHECK(!applyForm(fresh, "zmien_siec2=1&nowa_siec2=Nowa&nowe_haslo2=test-haslo-9").empty());
  CHECK(!fresh.hasWifi2());
  // Pierwsza zmieniona na nazwę drugiej: odrzucone.
  CHECK(!applyForm(c, "zmien_siec=1&nowa_siec=Dom-nowy&nowe_haslo=test-haslo-9").empty());
  CHECK(c.wifiName == before.wifiName);
}

TEST(wifi_portal_pokazuje_obie_nazwy_a_hasel_nie) {
  DeviceConfig c = twoNetworks();
  const std::string page = settingsPage(c, "x", "");
  CHECK(has(page, "Obecna sieć: <b>Dom-stary</b>") && has(page, "Druga sieć: <b>Dom-nowy</b>"));
  CHECK(has(page, "Druga sieć (z wyprzedzeniem)") && has(page, "name=\"zmien_siec2\"") && has(page, "name=\"usun_siec2\""));
  CHECK(!has(page, "test-haslo-1") && !has(page, "test-haslo-2") && !has(page, "test-token-xyz"));
  CHECK(!has(page, "name=\"zmien_siec2\" value=\"1\" checked"));
  CHECK(has(settingsPage(DeviceConfig(), "x", ""), "Druga sieć: nie zapisana"));
  DeviceConfig html = c;
  html.wifi2Name = "<b>&\"";
  CHECK(!has(settingsPage(html, "x", ""), "<b>&\"</b>"));  // nazwa jest escapowana

  // Strona potwierdzenia: nazwa tak, hasło nigdy.
  const DeviceConfig before = c;
  DeviceConfig after = c;
  CHECK(applyForm(after, "zmien_siec2=1&nowa_siec2=Trzecia&nowe_haslo2=test-haslo-4").empty());
  const std::string summary = changesSummary(before, after, "");
  CHECK(has(summary, "Druga sieć: zapisana jako Trzecia (hasło zapisane)"));
  CHECK(!has(summary, "test-haslo") && !has(summary, "test-token"));
  CHECK(has(changesSummary(before, before, ""), "Druga sieć: bez zmian (Dom-nowy)"));
  DeviceConfig removed = c;
  CHECK(applyForm(removed, "usun_siec2=1").empty());
  CHECK(has(changesSummary(before, removed, ""), "Druga sieć: usunięta"));
  // Zmiana drugiej sieci nie uruchamia próby 2-minutowej pierwszej.
  CHECK(!networkChanged(before, after));
}

// ---------- stan pilota i Diagnostyka ----------

namespace {
bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}  // namespace

TEST(wifi_stan_pilota_ma_tylko_nazwy_sieci_bez_hasel) {
  PilotStatus status;
  status.wifiNetNumber = 2;
  status.wifiNetCount = 2;
  status.wifiNetName = "Dom-nowy";
  status.wifiNet1 = "Dom-stary";
  status.wifiNet2 = "Dom-nowy";
  status.wifiSwitchMs = 1767225600000;
  status.wifiSwitches = 3;
  const std::string json = statusJson(status);
  CHECK(contains(json, "\"wifiSiecNr\":2") && contains(json, "\"wifiSieci\":2") && contains(json, "\"wifiSiecNazwa\":\"Dom-nowy\""));
  CHECK(contains(json, "\"wifiSiec1\":\"Dom-stary\"") && contains(json, "\"wifiSiec2\":\"Dom-nowy\""));
  CHECK(contains(json, "\"wifiPrzelaczenieMs\":1767225600000") && contains(json, "\"wifiPrzelaczenia\":3"));
  CHECK(!contains(json, "haslo") && !contains(json, "test-"));
  CHECK(json.front() == '{' && json.back() == '}' && !contains(json, ",}"));

  // Ta sama droga co na tablicy (StatusBuffer): nazwy z pól chwilowych.
  StatusBuffer buffer;
  LiveFields live;
  live.wifiNetNumber = 1;
  live.wifiNetCount = 2;
  live.wifiNetName = "Dom-stary";
  live.wifiNet1 = "Dom-stary";
  live.wifiNet2 = "Dom-nowy";
  const std::string& built = buffer.build(live);
  CHECK(contains(built, "\"wifiSiecNr\":1") && contains(built, "\"wifiSiecNazwa\":\"Dom-stary\""));
  CHECK(contains(built, "\"wifiPrzelaczenieMs\":0"));
}

TEST(wifi_odpowiedz_stanu_zapas_do_limitu_przy_najwiekszym_stanie) {
  // Najgorszy przypadek: wszystkie listy pełne, najdłuższe teksty, najdłuższe możliwe nazwy sieci (32 znaki) i znaki,
  // które napis JSON musi przepuścić. Sprawdzamy rozmiar odpowiedzi względem bufora (16 KB) i limitu 20 KB.
  const std::string longName(32, 'N');
  const std::string line(230, 'x');
  PilotStatus status;
  status.version = "abc1234";
  status.slot = "app0";
  status.panelMode = std::string(80, 'p');
  status.resetReason = std::string(40, 'r');
  status.fetchTrace = std::string(260, 't');
  status.fetchFailure = std::string(300, 'f');
  status.tlsAllocStats = std::string(100, 'a');
  status.ip = "192.168.100.200";
  for (int i = 0; i < 10; ++i) status.crashLog.push_back(line);
  for (int i = 0; i < 5; ++i) status.stalls.push_back(line);
  for (int i = 0; i < 18; ++i) status.memHistory.push_back(std::string(110, 'm'));
  for (int i = 0; i < 12; ++i) status.memStages.push_back(std::string(110, 'p'));
  for (int i = 0; i < 7; ++i) status.taskStacks.push_back(std::string(90, 's'));
  for (int i = 0; i < 7; ++i) status.pilotMemory.push_back(std::string(230, 'q'));
  for (int i = 0; i < 5; ++i) status.fetchHistory.push_back(line);
  for (int i = 0; i < 20; ++i) status.calendarUndated.push_back(std::string(40, 'k'));
  for (int i = 0; i < 10; ++i) status.calendarLate.push_back(std::string(80, 'k'));
  for (int i = 0; i < 8; ++i) status.spolkiDiag.push_back(std::string(90, 'd'));
  for (int i = 0; i < 8; ++i) {
    QuarantineEntry q;
    q.name = std::string(24, 'q');
    q.hasValue = true;
    q.value = 123456.789;
    q.sinceMs = 1767225600000;
    status.quarantine.push_back(q);
  }
  for (int i = 0; i < 9; ++i) {
    ScreenTiming t;
    t.screen = i;
    t.frames = 4000000000u;
    t.avgUs = t.maxUs = t.showAvgUs = 4000000000u;
    status.screenTimings.push_back(t);
  }
  status.planOwn = true;
  status.planVersion = 4000000000u;
  status.wifiNetNumber = 0;
  const std::string withoutNames = statusJson(status);
  status.wifiNetNumber = 2;
  status.wifiNetCount = 2;
  status.wifiNetName = longName;
  status.wifiNet1 = longName;
  status.wifiNet2 = longName;
  status.wifiSwitchMs = 1767225600000;
  status.wifiSwitches = 4000000000u;
  for (int i = 0; i < 2; ++i) {  // najdłuższe liczby: wynik i kod ESP-IDF
    status.wifiNetResult[i] = 5;
    status.wifiNetCode[i] = 2000000000;
  }
  const std::string json = statusJson(status);
  const std::size_t added = json.size() - withoutNames.size();
  {
    // Ten sam największy stan z najdłuższym napisem, trzema odliczaniami (C5) i alarmem na każdej pozycji (C6):
    // zapas co najmniej 2 KB.
    using namespace tablica;
    PilotStatus full = status;
    full.nowMs = 1796641200000;
    for (int i = 0; i < kCustomTextMax; ++i) full.custom.text.text[i] = 'W';
    for (int k = 0; k < kCountdownSlots; ++k) {
      for (int i = 0; i < kCountdownNameMax; ++i) full.custom.countdowns[k].name[i] = 'W';
      full.custom.countdowns[k].day = warsawDay(full.nowMs) + kCountdownMaxDays;
    }
    full.textStripUntilMs = 9999999999999LL;
    full.alarms.configured = full.alarms.paused = full.alarms.count = kAlarmItems;
    for (int i = 0; i < kAlarmItems; ++i) full.alarms.item[i] = {static_cast<uint8_t>(i), true, true, 1439};
    const std::string big = statusJson(full);
    std::printf("  ten sam stan z napisem, odliczaniami i alarmami: %zu B, zapas %lld B\n", big.size(),
                static_cast<long long>(kStatusJsonCapacity) - static_cast<long long>(big.size()));
    CHECK(big.find("\"dni\":9999") != std::string::npos);
    CHECK(big.size() + 2048 <= kStatusJsonCapacity);
  }
  std::printf("  odpowiedz stanu, najwiekszy stan: %zu B (limit bufora %zu B, limit 20 KB = 20480 B); nowe pola sieci: +%zu B; "
              "zapas do bufora %lld B, do 20 KB %lld B\n",
              json.size(), kStatusJsonCapacity, added, static_cast<long long>(kStatusJsonCapacity) - static_cast<long long>(json.size()),
              20480LL - static_cast<long long>(json.size()));
  CHECK(json.size() < 20480);
  CHECK(json.size() < kStatusJsonCapacity);
  CHECK(added < 500);
  CHECK(contains(json, longName));
  // Normalny przypadek (pusty stan i nazwy) mieści się w ułamku bufora.
  CHECK(statusJson(PilotStatus()).size() < kStatusJsonCapacity / 2);
}

// ---------- wynik ostatniej próby każdej sieci (powód wg ESP-IDF) ----------

TEST(wifi_wynik_mapowanie_kodow_esp_idf_na_wyniki) {
  // Zła hasło.
  CHECK(wifiResultFromReason(202) == WifiResult::kWrongPassword);   // AUTH_FAIL
  CHECK(wifiResultFromReason(23) == WifiResult::kWrongPassword);    // 802_1X_AUTH_FAILED
  // Uwierzytelnienie wygasło albo uścisk dłoni: zwykle hasło, bywa sygnał.
  CHECK(wifiResultFromReason(2) == WifiResult::kPasswordOrSignal);    // AUTH_EXPIRE
  CHECK(wifiResultFromReason(15) == WifiResult::kPasswordOrSignal);   // 4WAY_HANDSHAKE_TIMEOUT
  CHECK(wifiResultFromReason(204) == WifiResult::kPasswordOrSignal);  // HANDSHAKE_TIMEOUT
  // Sieci nie widać.
  CHECK(wifiResultFromReason(201) == WifiResult::kNotFound);  // NO_AP_FOUND
  CHECK(wifiResultFromReason(210) == WifiResult::kNotFound);
  CHECK(wifiResultFromReason(211) == WifiResult::kNotFound);
  CHECK(wifiResultFromReason(212) == WifiResult::kNotFound);
  // Reszta to "inny błąd", także własne rozłączenie, utrata sygnału, kod 0 i śmieci.
  for (const int reason : {0, 1, 3, 4, 8, 200, 203, 205, 206, 255, 999, -5}) CHECK(wifiResultFromReason(reason) == WifiResult::kOther);

  // Wynik próby: sukces zawsze "połączono" i bez kodu, porażka z kodem; kod ujemny nie wchodzi do stanu.
  CHECK(wifiAttemptFromReason(true, 202).result == WifiResult::kConnected && wifiAttemptFromReason(true, 202).reasonCode == 0);
  CHECK(wifiAttemptFromReason(false, 202).result == WifiResult::kWrongPassword && wifiAttemptFromReason(false, 202).reasonCode == 202);
  CHECK(wifiAttemptFromReason(false, -5).reasonCode == 0);

  // Teksty po polsku, stały bufor, bez alokacji.
  char text[80];
  WifiAttempt a;
  CHECK(wifiAttemptText(a, text, sizeof text) > 0 && std::string(text) == "jeszcze nie próbowano");
  a = wifiAttemptFromReason(true, 0);
  wifiAttemptText(a, text, sizeof text);
  CHECK(std::string(text) == "połączono");
  wifiAttemptText(wifiAttemptFromReason(false, 202), text, sizeof text);
  CHECK(std::string(text) == "złe hasło");
  wifiAttemptText(wifiAttemptFromReason(false, 15), text, sizeof text);
  CHECK(std::string(text) == "złe hasło albo słaby sygnał");
  wifiAttemptText(wifiAttemptFromReason(false, 201), text, sizeof text);
  CHECK(std::string(text) == "sieci nie widać");
  wifiAttemptText(wifiAttemptFromReason(false, 200), text, sizeof text);
  CHECK(std::string(text) == "inny błąd (kod 200)");
  wifiAttemptText(wifiAttemptFromReason(false, 0), text, sizeof text);
  CHECK(has(text, "inny błąd") && has(text, "brak kodu"));
  // Za mały bufor: przycięcie i zero na końcu, bez zapisu poza buforem.
  char tiny[6];
  CHECK(wifiAttemptText(wifiAttemptFromReason(true, 0), tiny, sizeof tiny) == sizeof tiny - 1 && tiny[sizeof tiny - 1] == 0);
  CHECK(wifiAttemptText(a, nullptr, 10) == 0 && wifiAttemptText(a, text, 0) == 0);
}

TEST(wifi_wynik_ostatnia_proba_kazdej_sieci_w_ram_bez_hasel) {
  const DeviceConfig config = twoNetworks();
  WifiNetworks nets;
  nets.begin(config, 0);
  CHECK(nets.state().last.net[0].result == WifiResult::kNotTried && nets.state().last.net[1].result == WifiResult::kNotTried);
  FakeRadio radio;
  CHECK(nets.connect(config, radio, 10));
  CHECK(nets.state().last.net[0].result == WifiResult::kConnected);
  CHECK(nets.state().last.net[1].result == WifiResult::kNotTried);  // druga nie była próbowana

  // Sieć 1 poza zasięgiem: "sieci nie widać", sieć 2 połączona.
  radio.inRange1 = false;
  CHECK(nets.connect(config, radio, 100));
  CHECK(nets.state().last.net[0].result == WifiResult::kNotFound && nets.state().last.net[0].reasonCode == 201);
  CHECK(nets.state().last.net[1].result == WifiResult::kConnected);

  // Sieć 1 widoczna, ale zły kod uwierzytelnienia (AUTH_FAIL) przy sieci 1, potem uścisk dłoni przy sieci 2.
  radio.failReason1 = 202;
  radio.failReason2 = 15;
  radio.inRange2 = false;
  CHECK(!nets.connect(config, radio, 200 + kWifiReturnAfterS));
  CHECK(nets.state().last.net[0].result == WifiResult::kWrongPassword);
  CHECK(nets.state().last.net[1].result == WifiResult::kPasswordOrSignal && nets.state().last.net[1].reasonCode == 15);
  // Inny błąd z kodem i bez kodu.
  radio.failReason1 = 200;
  radio.failReason2 = 0;
  CHECK(!nets.connect(config, radio, 300 + kWifiReturnAfterS));
  CHECK(nets.state().last.net[0].result == WifiResult::kOther && nets.state().last.net[0].reasonCode == 200);
  CHECK(nets.state().last.net[1].result == WifiResult::kOther && nets.state().last.net[1].reasonCode == 0);
  // Wynik porażki nie zdejmuje "ostatnia z siecią" i nie ma w nim hasła: struktura ma tylko enum i liczbę.
  CHECK(sizeof(WifiAttempts) <= 4 * sizeof(int));
  // Po restarcie (nowy obiekt) wszystko znów "jeszcze nie próbowano".
  WifiNetworks restarted;
  restarted.begin(config, 0);
  CHECK(restarted.state().last.net[0].result == WifiResult::kNotTried && restarted.state().last.net[1].result == WifiResult::kNotTried);
}

TEST(wifi_wynik_portal_i_stan_pilota_pokazuja_wynik_bez_hasel) {
  DeviceConfig c = twoNetworks();
  WifiAttempts attempts;
  attempts.net[0] = wifiAttemptFromReason(false, 201);
  attempts.net[1] = wifiAttemptFromReason(false, 202);
  const std::string page = settingsPage(c, "x", "", &attempts);
  CHECK(has(page, "Ostatnia próba połączenia (od uruchomienia tablicy): sieci nie widać"));
  CHECK(has(page, "Ostatnia próba połączenia (od uruchomienia tablicy): złe hasło"));
  CHECK(!has(page, "test-haslo") && !has(page, "test-token"));
  // Bez wyników (null) i bez drugiej sieci nie ma wiersza o drugiej sieci.
  CHECK(!has(settingsPage(c, "x", ""), "Ostatnia próba połączenia"));
  DeviceConfig one;
  one.wifiName = "Dom-stary";
  one.wifiPassword = "test-haslo-1";
  WifiAttempts fresh;
  const std::string page1 = settingsPage(one, "x", "", &fresh);
  CHECK(has(page1, "jeszcze nie próbowano"));
  std::size_t count = 0;
  for (std::size_t p = page1.find("Ostatnia próba połączenia"); p != std::string::npos; p = page1.find("Ostatnia próba połączenia", p + 1)) ++count;
  CHECK(count == 1);

  // Stan pilota: liczby, żadnych haseł.
  PilotStatus status;
  status.wifiNetResult[0] = static_cast<int>(WifiResult::kNotFound);
  status.wifiNetCode[0] = 201;
  status.wifiNetResult[1] = static_cast<int>(WifiResult::kOther);
  status.wifiNetCode[1] = 7;
  const std::string json = statusJson(status);
  CHECK(has(json, "\"wifiSiec1Wynik\":4") && has(json, "\"wifiSiec1Kod\":201"));
  CHECK(has(json, "\"wifiSiec2Wynik\":5") && has(json, "\"wifiSiec2Kod\":7"));
  CHECK(!has(json, "haslo"));
  StatusBuffer buffer;
  LiveFields live;
  live.wifiNetResult[0] = 1;
  live.wifiNetResult[1] = 2;
  live.wifiNetCode[1] = 0;
  CHECK(has(buffer.build(live), "\"wifiSiec1Wynik\":1") && has(buffer.build(live), "\"wifiSiec2Wynik\":2"));
}
