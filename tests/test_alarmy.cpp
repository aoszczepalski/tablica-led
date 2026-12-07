// C6: alarmy cen (docs/21_c6_alarmy_cen.md): zbocze i histereza, stare dane, kasowanie, zapis progów, polecenia, baner.
// Pamięć: tests/test_wytrzymalosc.cpp, rozmiar stanu: tests/test_wybor.cpp.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "alarms.h"
#include "alarmy_zapis.h"
#include "civil_time.h"
#include "data_model.h"
#include "framebuffer.h"
#include "render.h"
#include "screens/alarm_banner.h"
#include "testing.h"

using namespace tablica;

namespace {

constexpr int kBtc = 11, kEurPln = 14;

std::string mockText() {
  std::ifstream in("mock/dane.json", std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Plik z jedną pozycją paska; każde wywołanie to nowy plik (nowe generatedMs). Dane przykładowe (mock), żeby reguły
// sesji nie zależały od daty; reguły świeżości sprawdza osobny test.
struct Feed {
  BoardData data;
  int64_t now = fromWarsaw(2026, 12, 7, 12, 0);
  Feed(const char* name, double value) {
    data.mock = true;
    TickerItem item;
    item.name = name;
    item.value = value;
    item.date.year = 2026;
    item.date.month = 12;
    item.date.day = 5;
    data.ticker.push_back(item);
    data.generatedMs = now;
  }
  void next(double value, int64_t after = 15 * kMinuteMs) {
    now += after;
    data.generatedMs = now;
    data.ticker[0].value = value;
  }
};

struct Rig {
  AlarmConfig config;
  AlarmState state;
  AlarmBanners banners;
  void set(int id, float upper, float lower) {
    AlarmThreshold t;
    t.value[kAlarmUpper] = upper;
    t.value[kAlarmLower] = lower;
    CHECK(setAlarmThreshold(config, state, id, t));
  }
  int step(const Feed& feed) {
    evaluateAlarms(feed.data, config, state, feed.now);
    alarmBanners(config, state, banners);
    return banners.count;
  }
  AlarmPhase phase(int id, int side) const { return state.side[id][side].phase; }
};

int lit(const FrameBuffer& f, int from, int to) {
  int n = 0;
  for (int y = from; y < to; ++y)
    for (int x = 0; x < kWidth; ++x) n += !(f.get(x, y) == color::kBlack) ? 1 : 0;
  return n;
}

bool sameRows(const FrameBuffer& a, const FrameBuffer& b, int from, int to) {
  for (int y = from; y < to; ++y)
    for (int x = 0; x < kWidth; ++x)
      if (!(a.get(x, y) == b.get(x, y))) return false;
  return true;
}

fw::AlarmCommand command(const char* query, Rig& rig) {
  const char* error = "";
  const fw::AlarmCommand result = fw::applyAlarmCommand(query, rig.config, rig.state, error);
  CHECK((result == fw::AlarmCommand::kError) == (error[0] != '\0'));
  return result;
}

}  // namespace

TEST(alarmy_tabela_nazw_zgodna_z_paskiem) {
  BoardData data;
  CHECK(parseBoardData(mockText(), data) == ParseStatus::kOk);
  CHECK(data.ticker.size() == static_cast<size_t>(kAlarmItems));
  for (const TickerItem& item : data.ticker) CHECK(alarmId(item.name) >= 0);
  for (int i = 0; i < kAlarmItems; ++i) CHECK(alarmId(kAlarmNames[i]) == i);
  CHECK(std::string(kAlarmNames[kBtc]) == "BTC" && std::string(kAlarmNames[kEurPln]) == "EURPLN");
  CHECK(alarmId("FTSE") == -1);
}

TEST(alarmy_zbocze_rownosc_i_oba_progi) {
  Rig rig;
  rig.set(kBtc, 100000, 90000);
  Feed feed("BTC", 95000);
  CHECK(rig.step(feed) == 0);
  CHECK(rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kArmed && rig.phase(kBtc, kAlarmLower) == AlarmPhase::kArmed);
  feed.next(99999);
  CHECK(rig.step(feed) == 0);
  feed.next(100000);  // równość zapala
  CHECK(rig.step(feed) == 1 && rig.banners.item[0].upper && rig.banners.item[0].threshold == 100000);
  CHECK(rig.banners.item[0].sinceMs == feed.now && !rig.banners.item[0].stale);
  feed.next(89000);  // spadek: górny wraca do gotowości, dolny się zapala
  CHECK(rig.step(feed) == 1 && !rig.banners.item[0].upper);
  CHECK(rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kArmed);
  // Równość progu, którego float nie zapisuje dokładnie.
  Rig fx;
  fx.set(kEurPln, 4.3f, 4.2f);
  Feed rate("EURPLN", 4.25);
  fx.step(rate);
  rate.next(4.2);
  CHECK(fx.step(rate) == 1);
  rate.next(4.3);
  CHECK(fx.step(rate) == 1 && fx.banners.item[0].upper);
}

TEST(alarmy_histereza_nie_miga) {
  for (const bool upper : {true, false}) {
    Rig rig;
    rig.set(kBtc, upper ? 100000.0f : 0.0f, upper ? 0.0f : 100000.0f);
    const double away = upper ? -1 : 1;  // kierunek cofania
    Feed feed("BTC", 100000 * (1 + away * 0.02));
    rig.step(feed);
    int starts = 0;
    int64_t since = 0;
    for (int i = 0; i < 100; ++i) {
      feed.next(100000 * (1 + (i % 2 == 0 ? -away : away) * 0.004), kMinuteMs);  // ±0,4% wokół progu
      CHECK(rig.step(feed) == 1);
      if (rig.banners.item[0].sinceMs != since) ++starts;
      since = rig.banners.item[0].sinceMs;
    }
    CHECK(starts == 1);
    feed.next(100000 * (1 + away * 0.0049));
    CHECK(rig.step(feed) == 1);
    feed.next(100000 * (1 + away * 0.0051));  // cofnięcie o ponad 0,5%
    CHECK(rig.step(feed) == 0 && rig.phase(kBtc, upper ? kAlarmUpper : kAlarmLower) == AlarmPhase::kArmed);
    feed.next(100000 * (1 - away * 0.001));
    CHECK(rig.step(feed) == 1);
  }
}

TEST(alarmy_prog_juz_przekroczony_jest_cichy) {
  Rig rig;
  Feed feed("BTC", 105000);
  rig.step(feed);
  rig.set(kBtc, 100000, 0);
  // Ten sam plik: nowy próg i tak dostaje stan od razu.
  CHECK(rig.step(feed) == 0 && rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kBeyond);
  feed.next(110000);
  CHECK(rig.step(feed) == 0);
  feed.next(99000);
  CHECK(rig.step(feed) == 0 && rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kArmed);
  feed.next(100500);
  CHECK(rig.step(feed) == 1);
  // Bez nowego pliku nic się nie przełącza.
  feed.data.ticker[0].value = 50000;
  CHECK(rig.step(feed) == 1);
  // Zmiana progu zeruje stan, ten sam próg nie.
  rig.set(kBtc, 100000, 0);
  CHECK(rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kTriggered);
  rig.set(kBtc, 101000, 0);
  CHECK(rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kUnset);
}

TEST(alarmy_niewiarygodne_dane_zamrazaja_stan) {
  const auto spoil = [](Feed& feed, int how) {
    if (how == 0) feed.data.ticker[0].delayed = true;
    if (how == 1) feed.data.accessDenied = true;
    if (how == 2) feed.data.seriesNotes.push_back(SeriesNote{"BTC", "ZAMROZONA", "2026-12-05"});
    if (how == 3) feed.data.ticker.clear();
    if (how == 4) feed.data.ticker[0].value = kNoValue;
  };
  for (int how = 0; how < 5; ++how) {
    // Nie zapala.
    Rig rig;
    rig.set(kBtc, 100000, 0);
    Feed feed("BTC", 95000);
    rig.step(feed);
    feed.next(120000);
    spoil(feed, how);
    CHECK(rig.step(feed) == 0 && rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kArmed);
    CHECK(alarmPausedCount(rig.config, rig.state) == 1);
    // Nie uzbraja i nie chowa banera; baner jest oznaczony jako stary.
    Rig shown;
    shown.set(kBtc, 100000, 0);
    Feed other("BTC", 95000);
    shown.step(other);
    other.next(101000);
    CHECK(shown.step(other) == 1);
    other.next(50000);
    spoil(other, how);
    CHECK(shown.step(other) == 1 && shown.banners.item[0].stale);
    if (how != 3 && how != 4) CHECK(shown.banners.item[0].month == 12 && shown.banners.item[0].day == 5);
  }
}

TEST(alarmy_stary_plik_i_cena_z_poprzedniej_sesji) {
  Rig rig;
  rig.set(kBtc, 100000, 0);
  Feed feed("BTC", 95000);
  feed.data.mock = false;
  rig.step(feed);
  CHECK(rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kArmed && !rig.state.quote[kBtc].stale);
  // Ponad 3 godziny bez nowego pliku w dzień roboczy: cena oznaczona jako stara.
  evaluateAlarms(feed.data, rig.config, rig.state, feed.now + 4 * 60 * kMinuteMs);
  CHECK(rig.state.quote[kBtc].stale);
  // Nowy plik, ale oglądany po godzinie (krypto): nie jest dowodem przekroczenia.
  feed.next(120000);
  evaluateAlarms(feed.data, rig.config, rig.state, feed.now + 2 * 60 * kMinuteMs);
  CHECK(rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kArmed);
  feed.next(120000);
  CHECK(rig.step(feed) == 1);
  // Pusty model (przed pierwszym pobraniem) niczego nie zmienia.
  const BoardData none;
  evaluateAlarms(none, rig.config, rig.state, feed.now);
  alarmBanners(rig.config, rig.state, rig.banners);
  CHECK(rig.banners.count == 1 && rig.banners.item[0].stale);
}

TEST(alarmy_kasowanie_reczne_i_po_szesciu_godzinach) {
  Rig rig;
  rig.set(kBtc, 100000, 0);
  Feed feed("BTC", 95000);
  rig.step(feed);
  CHECK(!silenceAlarm(rig.state, kBtc));
  feed.next(101000);
  CHECK(rig.step(feed) == 1);
  CHECK(silenceAlarm(rig.state, kBtc));
  feed.next(102000);
  CHECK(rig.step(feed) == 0 && rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kSilenced);
  feed.next(99000);
  rig.step(feed);
  feed.next(101000);
  CHECK(rig.step(feed) == 1);
  const int64_t since = feed.now;
  evaluateAlarms(feed.data, rig.config, rig.state, since + kAlarmExpiryMs - 1);
  CHECK(rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kTriggered);
  evaluateAlarms(feed.data, rig.config, rig.state, since + kAlarmExpiryMs);
  CHECK(rig.phase(kBtc, kAlarmUpper) == AlarmPhase::kSilenced);
  // Restart: progi zostają, stany nie, więc cena za progiem jest cicha.
  Rig after;
  after.config = rig.config;
  CHECK(after.step(feed) == 0 && after.phase(kBtc, kAlarmUpper) == AlarmPhase::kBeyond);
}

TEST(alarmy_zapis_progow_i_uszkodzenia) {
  Rig rig;
  for (int i = 0; i < kAlarmItems; ++i) rig.set(i, 1000.0f + static_cast<float>(i), i % 2 == 0 ? 4.25f : 0.0f);
  uint8_t blob[fw::kAlarmBlobMax] = {};
  const size_t size = fw::encodeAlarmBlob(rig.config, blob, sizeof blob);
  CHECK(size == 206);
  AlarmConfig back;
  CHECK(fw::decodeAlarmBlob(blob, size, back));
  CHECK(std::memcmp(&back, &rig.config, sizeof back) == 0);
  for (size_t i = 0; i < size; ++i) {
    blob[i] ^= 0x5A;
    AlarmConfig target;
    CHECK(!fw::decodeAlarmBlob(blob, size, target) && alarmConfiguredCount(target) == 0);
    blob[i] ^= 0x5A;
    CHECK(!fw::decodeAlarmBlob(blob, i, target));
  }
  CHECK(fw::encodeAlarmBlob(AlarmConfig(), blob, sizeof blob) == 0);
  float v = 0;
  CHECK(fw::parseThreshold("100000", v) && v == 100000.0f);
  CHECK(fw::parseThreshold("4.2", v) && v == 4.2f);
  CHECK(fw::parseThreshold(".5", v) && v == 0.5f);
  CHECK(fw::parseThreshold("", v) && v == 0);
  for (const char* bad : {"0", "-1", "4,2", "1e5", "1.2.3", ".", "abc", "1000000001", "1234567890123456", " 5"}) {
    CHECK(!fw::parseThreshold(bad, v));
  }
}

TEST(alarmy_polecenia_i_odpowiedzi) {
  Rig rig;
  CHECK(command("c=jasniej", rig) == fw::AlarmCommand::kNotMine);
  CHECK(command("c=alarm&n=11&g=100000&d=&zap=0", rig) == fw::AlarmCommand::kDone);
  CHECK(command("c=alarm&n=14&d=4.2&zap=1", rig) == fw::AlarmCommand::kSave);
  const AlarmConfig kept = rig.config;
  for (const char* bad : {"c=alarm&g=1", "c=alarm&n=20&g=1", "c=alarm&n=-1&g=1", "c=alarm&n=11&g=5&d=5", "c=alarm&n=11&g=5&d=6",
                          "c=alarm&n=11&g=0", "c=alarm&n=11&g=x", "c=alarm&n=11&g=1234567890123456789012345",
                          "c=alarm&n=11&g=1&zap=x", "c=alarmkasuj&n=11", "c=alarmusun&n=99"}) {
    CHECK(command(bad, rig) == fw::AlarmCommand::kError);
    CHECK(std::memcmp(&kept, &rig.config, sizeof kept) == 0);
  }
  Feed feed("BTC", 95000);
  rig.step(feed);
  feed.next(100000.5);
  CHECK(rig.step(feed) == 1);
  std::string json;
  json.reserve(fw::kAlarmJsonCapacity);
  fw::alarmsJsonInto(json, rig.config, rig.state);
  CHECK(json.find("{\"p\":[{\"n\":11,\"g\":100000,\"d\":null,\"sg\":3,\"sd\":0,\"og\":\"12:15\",\"od\":\"\"}") == 0);
  CHECK(json.find("\"n\":14,\"g\":null,\"d\":4.2,") != std::string::npos);
  CHECK(json.find("[100000.5,0,0,\"05.12\"]") != std::string::npos);
  CHECK(json.find("[null,0,1,\"\"]") != std::string::npos);
  fw::AlarmStatus status;
  fw::fillAlarmStatus(rig.config, rig.state, status);
  std::string fields;
  fw::appendAlarmStatus(fields, status);
  CHECK(fields == ",\"alarmN\":2,\"alarmW\":1,\"alarmy\":[{\"n\":11,\"k\":1,\"od\":\"12:15\",\"st\":0}]");
  CHECK(command("c=alarmkasuj&n=11", rig) == fw::AlarmCommand::kDone);
  CHECK(command("c=alarmusun&n=11", rig) == fw::AlarmCommand::kSave);
  CHECK(alarmConfiguredCount(rig.config) == 1);
  // Najdłuższa odpowiedź mieści się w stałym buforze.
  Rig big;
  for (int i = 0; i < kAlarmItems; ++i) big.set(i, 999999936.0f, 0.000123456f);
  for (int i = 0; i < kAlarmItems; ++i) {
    for (AlarmSide& side : big.state.side[i]) side.phase = AlarmPhase::kTriggered;
    big.state.quote[i] = AlarmQuote{-123456789.125, true, true, 6, 31, 12};
  }
  fw::AlarmStatus full;
  fw::fillAlarmStatus(big.config, big.state, full);
  CHECK(full.count == kAlarmItems);  // oba progi wywołane: jeden wpis na pozycję
  const char* data = json.data();
  fw::alarmsJsonInto(json, big.config, big.state);
  std::printf("  najdluzsza odpowiedz /api/alarmy: %zu B z %zu B bufora\n", json.size(), fw::kAlarmJsonCapacity);
  CHECK(json.size() < fw::kAlarmJsonCapacity && json.data() == data);
}

TEST(alarmy_baner_zamiast_paska_i_bez_alarmow_bez_zmian) {
  BoardData data;
  CHECK(parseBoardData(mockText(), data) == ParseStatus::kOk);
  const int64_t now = data.generatedMs + kMinuteMs;
  const Settings settings;
  static FrameBuffer base, other, later;
  renderScreen(base, Screen::kDay, now, 0, data, settings);
  AlarmBanners banners;
  data.alarms = &banners;  // pusta lista
  renderScreen(other, Screen::kDay, now, 0, data, settings);
  CHECK(sameRows(base, other, 0, kHeight));
  banners.count = 1;
  banners.item[0] = AlarmBanner{static_cast<uint8_t>(kBtc), true, false, 0, 5, 12, 101250, 100000, now};
  renderScreen(other, Screen::kDay, now, 0, data, settings);
  CHECK(sameRows(base, other, 0, 44) && !sameRows(base, other, 53, kHeight));  // do 44: iskry z paska lecą w górę
  CHECK(other.get(127, 63) == rgb(0x241800) && other.get(5, 56) == color::kYellow);  // wierzchołek trójkąta w górę
  renderScreen(later, Screen::kDay, now, 1500, data, settings);
  CHECK(sameRows(later, other, 53, kHeight));  // nie miga i nie jedzie
  // Dolny próg: trójkąt w dół i inny kolor.
  banners.item[0].upper = false;
  renderScreen(later, Screen::kDay, now, 0, data, settings);
  CHECK(later.get(2, 56) == color::kOrange && !(later.get(2, 59) == color::kOrange));
  // Dwa alarmy zmieniają się co 3 s.
  banners.count = 2;
  banners.item[1] = AlarmBanner{static_cast<uint8_t>(kEurPln), false, true, 4, 5, 12, 4.1812, 4.2f, now};
  renderScreen(other, Screen::kDay, now, 0, data, settings);
  renderScreen(later, Screen::kDay, now, 2999, data, settings);
  CHECK(sameRows(later, other, 53, kHeight));
  renderScreen(later, Screen::kDay, now, 3000, data, settings);
  CHECK(!sameRows(later, other, 53, kHeight));
  renderScreen(later, Screen::kDay, now, 6000, data, settings);
  CHECK(sameRows(later, other, 53, kHeight));
  // Baner wygrywa z własnym napisem na pasku.
  Settings withText;
  std::strcpy(withText.custom.text.text, "OBIAD");
  withText.textOnStrip = true;
  renderScreen(later, Screen::kDay, now, 0, data, withText);
  CHECK(sameRows(later, other, 53, kHeight));
  // Każda pozycja z najdłuższą ceną i progiem zostaje w ramach ekranu.
  for (int i = 0; i < kAlarmItems; ++i) {
    banners.count = 1;
    banners.item[0] = AlarmBanner{static_cast<uint8_t>(i), true, i % 2 == 0, 4, 31, 12, 123456.7891, 123456.0f, now};
    renderScreen(later, Screen::kDay, now, 0, data, settings);
    CHECK(lit(later, 53, kHeight) == 128 * 11);
  }
  data.alarms = nullptr;
}
