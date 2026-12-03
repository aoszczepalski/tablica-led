// Portal ustawień: zmiana sieci i tokenu tylko po zaznaczeniu "Zmień ...", odporność na autouzupełnianie,
// strona potwierdzenia i próbna zmiana sieci z powrotem do poprzedniej po 2 minutach
// (firmware/logika/konfiguracja, firmware/logika/siec_probna).
#include <string>

#include "konfiguracja.h"
#include "pobieranie.h"
#include "siec_probna.h"
#include "testing.h"

using namespace tablica::fw;

namespace {
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

DeviceConfig configured() {
  DeviceConfig c;
  c.wifiName = "DomowaSiec";
  c.wifiPassword = "domowe-haslo-1";
  c.token = "token-stary-123";
  return c;
}
}  // namespace

TEST(portal_autouzupelnione_pola_nie_zmieniaja_sieci_ani_tokenu) {
  DeviceConfig c = configured();
  const DeviceConfig before = c;
  std::string notes;
  // Menedżer haseł wypełnił pola, nikt nie zaznaczył "Zmień ...".
  CHECK(applyForm(c, "nowa_siec=InnaSiec&nowe_haslo=cudze-haslo-9&nowy_token=podstawiony&limit=3", &notes).empty());
  CHECK(c.wifiName == before.wifiName && c.wifiPassword == before.wifiPassword && c.token == before.token);
  CHECK(has(notes, "WiFi pominięte") && has(notes, "tokenu pominięte"));
  CHECK(c.settings.powerLimitAmps == 3.0);  // reszta formularza działa
  // Stare nazwy pól już niczego nie robią.
  CHECK(applyForm(c, "wifi=Cos&haslo=jakies-haslo-1&token=abc").empty());
  CHECK(c.wifiName == before.wifiName && c.wifiPassword == before.wifiPassword && c.token == before.token);
}

TEST(portal_zmiana_sieci_i_tokenu_po_zaznaczeniu) {
  DeviceConfig c = configured();
  CHECK(applyForm(c, "zmien_siec=1&nowa_siec=Nowa&nowe_haslo=nowe-haslo-12").empty());
  CHECK(c.wifiName == "Nowa" && c.wifiPassword == "nowe-haslo-12" && c.token == "token-stary-123");
  // Sama zmiana tokenu zostawia sieć.
  CHECK(applyForm(c, "zmien_token=1&nowy_token=+nowy-token-9+").empty());
  CHECK(c.wifiName == "Nowa" && c.wifiPassword == "nowe-haslo-12" && c.token == "nowy-token-9");
  // Ta sama sieć, puste hasło: hasło zostaje.
  CHECK(applyForm(c, "zmien_siec=1&nowa_siec=Nowa&nowe_haslo=").empty());
  CHECK(c.wifiPassword == "nowe-haslo-12");
  // Sieć otwarta kasuje hasło.
  CHECK(applyForm(c, "zmien_siec=1&nowa_siec=Kawiarnia&siec_otwarta=1").empty());
  CHECK(c.wifiName == "Kawiarnia" && c.wifiPassword.empty());
}

TEST(portal_bledy_nie_zmieniaja_niczego) {
  DeviceConfig c = configured();
  const DeviceConfig before = c;
  CHECK(!applyForm(c, "zmien_siec=1&nowa_siec=&nowe_haslo=abcdefgh1").empty());       // brak nazwy
  CHECK(!applyForm(c, "zmien_siec=1&nowa_siec=Nowa").empty());                        // nowa sieć bez hasła
  CHECK(!applyForm(c, "zmien_siec=1&nowa_siec=Nowa&nowe_haslo=krotkie").empty());     // za krótkie
  CHECK(!applyForm(c, "zmien_token=1&nowy_token=").empty());                          // brak tokenu
  CHECK(!applyForm(c, "zmien_token=1&nowy_token=ze+spacja").empty());                 // zły znak
  CHECK(c.wifiName == before.wifiName && c.wifiPassword == before.wifiPassword && c.token == before.token);
}

TEST(portal_strona_pokazuje_siec_tekstem_i_nie_zaprasza_menedzerow_hasel) {
  const DeviceConfig c = configured();
  const std::string page = settingsPage(c, "x", "");
  CHECK(has(page, "Obecna sieć: <b>DomowaSiec</b>"));
  CHECK(!has(page, "domowe-haslo-1") && !has(page, "token-stary-123"));
  CHECK(has(page, "name=\"zmien_siec\"") && has(page, "name=\"zmien_token\""));
  CHECK(!has(page, "name=\"zmien_siec\" value=\"1\" checked"));      // po pierwszej konfiguracji odznaczone
  CHECK(!has(page, "name=\"wifi\"") && !has(page, "name=\"haslo\"") && !has(page, "name=\"token\""));
  CHECK(!has(page, "type=\"password\""));
  CHECK(has(page, "autocomplete=\"off\"") && has(page, "data-lpignore") && has(page, "data-1p-ignore"));
  CHECK(has(page, "Nie ruszaj pól"));
  // Bez zapisanej sieci pole "Zmień sieć" jest zaznaczone od razu.
  const std::string fresh = settingsPage(DeviceConfig(), "x", "");
  CHECK(has(fresh, "name=\"zmien_siec\" value=\"1\" checked") && has(fresh, "Brak zapisanej sieci"));
}

TEST(portal_potwierdzenie_wypisuje_co_sie_zmienilo) {
  DeviceConfig c = configured();
  const DeviceConfig before = c;
  std::string notes;
  CHECK(applyForm(c, "limit=3", &notes).empty());
  const std::string same = changesSummary(before, c, notes);
  CHECK(has(same, "Sieć: bez zmian (DomowaSiec)") && has(same, "Hasło WiFi: bez zmian") && has(same, "Token: bez zmian"));
  CHECK(!has(same, "próbna"));

  CHECK(applyForm(c, "zmien_siec=1&nowa_siec=Nowa&nowe_haslo=nowe-haslo-12&zmien_token=1&nowy_token=abc", &notes).empty());
  const std::string changed = changesSummary(before, c, notes);
  CHECK(has(changed, "Sieć: zmieniona na Nowa") && has(changed, "Hasło WiFi: zmienione") && has(changed, "Token: zmieniony"));
  CHECK(has(changed, "próbna") && has(changed, "2 minut"));
  CHECK(!has(changed, "nowe-haslo-12") && !has(changed, "abc"));  // nigdy sekretów

  DeviceConfig removed = c;
  removed.token.clear();
  CHECK(has(changesSummary(c, removed, ""), "Token: usunięty"));
  DeviceConfig ignored = configured();
  CHECK(applyForm(ignored, "nowa_siec=X", &notes).empty());
  CHECK(has(changesSummary(before, ignored, notes), "pominięte"));
}

TEST(portal_proba_sieci_wraca_po_dwoch_minutach_bez_polaczenia) {
  const uint32_t limit = kNetworkTrialMs;
  CHECK(limit == 120000);
  CHECK(networkTrialStep(false, true, limit * 5, false) == NetworkTrial::kNone);
  CHECK(networkTrialStep(true, true, 0, false) == NetworkTrial::kWaiting);
  CHECK(networkTrialStep(true, true, limit - 1, false) == NetworkTrial::kWaiting);
  CHECK(networkTrialStep(true, true, limit, false) == NetworkTrial::kRevert);
  CHECK(networkTrialStep(true, true, limit * 3, false) == NetworkTrial::kRevert);
  // Połączenie w terminie potwierdza nową sieć, także po 119 sekundach.
  CHECK(networkTrialStep(true, true, 5000, true) == NetworkTrial::kConfirmed);
  CHECK(networkTrialStep(true, true, limit - 1, true) == NetworkTrial::kConfirmed);
  // Bez poprzedniej sieci nie ma dokąd wracać.
  CHECK(networkTrialStep(true, false, limit * 3, false) == NetworkTrial::kWaiting);

  DeviceConfig a = configured();
  DeviceConfig b = a;
  CHECK(!networkChanged(a, b));
  b.wifiPassword = "inne-haslo-123";
  CHECK(networkChanged(a, b));
  b = a;
  b.wifiName = "Inna";
  CHECK(networkChanged(a, b));
  b = a;
  b.token = "inny";
  CHECK(!networkChanged(a, b));  // sam token nie uruchamia próby sieci
}

TEST(pobieranie_przyczyna_bledu_w_jednym_zdaniu) {
  FetchFailure f;
  f.status = 400;
  f.freeInternal = 31 * 1024;
  f.largestInternal = 12 * 1024;
  const std::string http = describeFetchFailure(f, "ESP_OK", "{\"message\":\"Unsupported API version\"}");
  CHECK(has(http, "HTTP 400") && has(http, "Unsupported API version") && has(http, "wolna 31 KB") && has(http, "blok 12 KB"));
  CHECK(!has(http, "Możliwy brak pamięci"));  // przy kodzie HTTP połączenie TLS się udało

  FetchFailure tls;
  tls.status = 0;
  tls.error = 0x8001;
  tls.errnoValue = 11;
  tls.freeInternal = 20 * 1024;
  tls.largestInternal = 9 * 1024;
  const std::string no = describeFetchFailure(tls, "ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME", "");
  CHECK(has(no, "brak odpowiedzi: ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME (0x8001), errno 11"));
  CHECK(has(no, "Możliwy brak pamięci"));  // największy blok poniżej bufora rekordu TLS
  tls.largestInternal = 40 * 1024;
  CHECK(!has(describeFetchFailure(tls, "X", ""), "Możliwy brak pamięci"));
  // Odpowiedź serwera nie przenosi cudzysłowów ani znaków sterujących na stronę pilota.
  const std::string odd = describeFetchFailure(f, "", "a\"b\\c\n\x01zz");
  CHECK(!has(odd, "\"") && !has(odd, "\\") && !has(odd, "\n"));
}

TEST(pobieranie_slad_pamieci_opisuje_koszt_polaczenia) {
  FetchTrace t;
  CHECK(has(describeHeapTrace(t), "jeszcze nie było"));
  t.valid = true;
  t.before = {31 * 1024, 20 * 1024, 5 * 1024};
  t.during = {9 * 1024, 4 * 1024, 3 * 1024};
  t.after = {30 * 1024, 19 * 1024, 3 * 1024};
  const std::string text = describeHeapTrace(t);
  CHECK(has(text, "przed 31 KB") && has(text, "w trakcie 9 KB") && has(text, "koszt połączenia 22 KB"));
  CHECK(has(text, "po zwolnieniu 30 KB (nie oddano 1 KB)") && has(text, "najmniej od startu 3 KB"));
  t.after.freeBytes = 33 * 1024;  // po zwolnieniu więcej niż przed (inne zadania oddały pamięć)
  CHECK(has(describeHeapTrace(t), "oddano więcej o 2 KB"));
}
