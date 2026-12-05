// Zasady sieciowe F8 z firmware (firmware/logika/f8_siec): odstępy, błędy, trasy, WiFi, formularz.
#include <cstring>
#include <string>

#include "f8_siec.h"
#include "konfiguracja.h"
#include "testing.h"

using namespace tablica;
using namespace tablica::fw;

namespace {

bool contains(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

}  // namespace

TEST(f8_zapytania_nigdy_czesciej_niz_co_10_s) {
  F8PollPlan plan;
  plan.beginShow(1000000);
  CHECK(plan.due(1000000));
  plan.result(200, true, 1000000);
  CHECK(!plan.due(1009999) && plan.due(1010000) && !plan.spare());
  // 429 i 5xx: 30, 60, 120, 240, 480, najwyżej 600 s.
  const int waits[] = {30, 60, 120, 240, 480, 600, 600};
  int64_t at = 1010000;
  for (int i = 0; i < 7; ++i) {
    plan.result(i % 2 ? 503 : 429, false, at);
    CHECK(plan.nextMs() - at == waits[i] * 1000LL);
    at = plan.nextMs();
  }
  plan.result(200, true, at);  // sukces zeruje wydłużanie
  CHECK(plan.nextMs() - at == 10000);
  plan.result(404, false, at);
  CHECK(plan.nextMs() - at == 30000);
  // 403: koniec zapytań do końca pokazu.
  plan.result(403, false, at);
  CHECK(plan.stopped() && !plan.due(at + 3600000));
  plan.beginShow(at);
  CHECK(!plan.stopped() && plan.due(at));
}

TEST(f8_trzy_bledy_sieci_przelaczaja_na_zapas) {
  F8PollPlan plan;
  plan.beginShow(0);
  plan.result(-1, false, 0);
  CHECK(plan.nextMs() == 10000 && !plan.spare());
  plan.result(200, false, 10000);  // urwana odpowiedź też się liczy
  CHECK(!plan.spare());
  plan.result(-1, false, 20000);
  CHECK(plan.spare() && plan.nextMs() == 30000);
  // Zapas też zawodzi: dwa razy co 10 s, potem coraz rzadziej, bez powrotu.
  plan.result(-1, false, 30000);
  plan.result(-1, false, 40000);
  CHECK(plan.nextMs() == 50000);
  plan.result(-1, false, 50000);
  CHECK(plan.nextMs() == 80000 && plan.spare());
  plan.result(200, true, 80000);
  CHECK(plan.nextMs() == 90000 && plan.spare());
}

TEST(f8_pamiec_tras) {
  static F8RouteCache cache;
  F8Route route;
  std::strcpy(route.origin, "XTAA");
  std::strcpy(route.destination, "EPWA");
  F8Route out;
  CHECK(!cache.known("AAA1", 0) && !cache.find("AAA1", 0, out));
  cache.store("AAA1", &route, 1000);
  cache.store("AAA2", nullptr, 1000);  // 404 też pamiętamy
  CHECK(cache.known("AAA1", 2000) && cache.find("AAA1", 2000, out) && std::strcmp(out.origin, "XTAA") == 0);
  CHECK(cache.known("AAA2", 2000) && !cache.find("AAA2", 2000, out));
  const int64_t later = 1000 + F8RouteCache::kValidMs;
  CHECK(!cache.known("AAA1", later) && !cache.find("AAA1", later, out));
  // Po 128 znakach wypada najstarszy.
  for (int i = 0; i < F8RouteCache::kSize; ++i) {
    cache.store(("B" + std::to_string(1000 + i)).c_str(), nullptr, 5000 + i);
  }
  CHECK(!cache.known("AAA1", 6000) && cache.known("B1000", 6000) && cache.known("B1127", 6000));
}

TEST(f8_limit_zapytan_o_trasy) {
  F8RouteBudget budget;
  budget.beginShow();
  CHECK(budget.mayAsk(10000));
  budget.asked(10000);
  CHECK(!budget.mayAsk(12999) && budget.mayAsk(13000));
  int64_t at = 13000;
  for (int i = 1; i < F8RouteBudget::kPerHour; ++i, at += 3000) {
    CHECK(budget.mayAsk(at));
    budget.asked(at);
  }
  CHECK(!budget.mayAsk(at + 60000));                      // 40 w tej godzinie
  CHECK(budget.mayAsk(10000 + F8RouteBudget::kHourMs));  // najstarsze wypadło
  budget.stop();
  CHECK(!budget.mayAsk(at + 2 * F8RouteBudget::kHourMs));
  budget.beginShow();
  CHECK(budget.mayAsk(at + 2 * F8RouteBudget::kHourMs));
}

TEST(f8_znak_w_adresie_i_licznik_wifi) {
  CHECK(f8SafeCallsign("LOT4KK") && !f8SafeCallsign("") && !f8SafeCallsign("A B") && !f8SafeCallsign("A/../B") &&
        !f8SafeCallsign("abc") && !f8SafeCallsign("ABCDEFGHI") && !f8SafeCallsign(nullptr));
  WifiUsers users;
  CHECK(users.add() && !users.add() && users.count() == 2);
  CHECK(!users.remove() && users.remove() && !users.remove() && users.count() == 0);
}

TEST(f8_formularz_portalu) {
  DeviceConfig config;
  CHECK(!config.settings.f8Enabled && !config.settings.homeShown);
  CHECK(!contains(settingsPage(config, "x", ""), "action=\"/f8\""));
  // Współrzędne testowe, nie żaden prawdziwy dom.
  CHECK(applyForm(config, "dom_szer=52%2C2000&dom_dlug=21.0000&f8=1").empty());
  CHECK(config.settings.f8Enabled && config.settings.homeShown && config.settings.homeLatitude == 52.2);
  const std::string page = settingsPage(config, "x", "");
  CHECK(contains(page, "action=\"/f8\"") && contains(page, "https://adsb.fi") && contains(page, "OpenStreetMap"));
  CHECK(applyForm(config, "limit=3").empty() && config.settings.f8Enabled && config.settings.homeShown);
  CHECK(!applyForm(config, "dom_szer=52.2&dom_dlug=").empty() && config.settings.homeShown);
  CHECK(applyForm(config, "dom_szer=&dom_dlug=").empty());
  CHECK(!config.settings.f8Enabled && !config.settings.homeShown);
}

TEST(f8_pamiec_decyduje_biezaca_wolna_i_najwiekszy_blok) {
  // Odczyty z Diagnostyki (docs/00_stan.md): przed pobraniem 49 KB wolne, blok 30 KB, minimum od startu 27 KB.
  // Dawny próg 30 KB wobec minimum od startu wyłączał F8 na stałe, teraz liczy się stan bieżący.
  CHECK(f8MemoryAllowsConnect(49 * 1024, 30 * 1024));
  CHECK(f8MemoryAllowsConnect(kF8MinFreeInternal, kF8MinBlockInternal));
  CHECK(!f8MemoryAllowsConnect(kF8MinFreeInternal - 1, 30 * 1024));
  CHECK(!f8MemoryAllowsConnect(49 * 1024, kF8MinBlockInternal - 1));
  // Chwilowy brak pamięci nie jest trwały: po powrocie pamięci wolno znowu.
  CHECK(!f8MemoryAllowsConnect(20 * 1024, 8 * 1024));
  CHECK(f8MemoryAllowsConnect(40 * 1024, 24 * 1024));
  CHECK(kF8MinFreeInternal == 36 * 1024 && kF8MinBlockInternal == 20 * 1024);
}
