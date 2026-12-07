// Czytanie dane.json, stan danych (ostrzeżenia) i kalendarze giełd.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "json_reader.h"
#include "market_clock.h"
#include "render.h"
#include "screens/day_screen.h"
#include "testing.h"

using namespace tablica;

namespace {

// Testy uruchamiane są z katalogu głównego projektu (tools/testy.py).
std::string mockText() {
  std::ifstream in("mock/dane.json", std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Dzień 0 to 30.11.2026.
int64_t warsaw(int day, int hour, int minute) { return fromWarsaw(2026, 12, day, hour, minute); }

std::string wrap(const std::string& fields) { return "{\"wersja\":2,\"stopy\":[]," + fields + "}"; }

bool sameFrames(const FrameBuffer& a, const FrameBuffer& b) {
  for (int i = 0; i < kWidth * kHeight; ++i) {
    if (a.data()[i] != b.data()[i]) return false;
  }
  return true;
}

}  // namespace

TEST(czytnik_json_typy_i_pomijanie) {
  JsonReader r(R"( {"a": [1, -2.5e1, "x\"\u0041\n", true, null, {"b": []}], "c": "d"} )");
  double first = 0, second = 0, notNumber = 7;
  std::string text, last;
  bool flag = false;
  int fields = 0;
  CHECK(r.object([&](std::string_view key) {
    ++fields;
    if (key == "a") {
      int n = 0;
      r.array([&]() {
        if (n == 0) r.number(first);
        else if (n == 1) r.number(second);
        else if (n == 2) r.string(text);
        else if (n == 3) r.boolean(flag);
        else if (n == 4) CHECK(!r.number(notNumber));
        ++n;
      });
      CHECK(n == 6);
    } else {
      r.string(last);
    }
  }));
  CHECK(r.ok() && r.atEnd());
  CHECK(fields == 2 && first == 1 && second == -25 && text == "x\"A\n" && flag && notNumber == 7 && last == "d");
}

TEST(czytnik_json_bledy) {
  const char* bad[] = {"",       "{",          "{\"a\"}",  "{\"a\":}",  "{\"a\":1,}", "[1,]",     "{\"a\":01x}",
                       "\"abc",  "{\"a\":tru}", "{a:1}",   "{\"a\":1}x", "[1 2]",      "\"\\q\"",  "\"\\u12G4\"",
                       "-",      "1.",         "1e",       "{\"a\":\"\n\"}"};
  for (const char* text : bad) {
    JsonReader r(text);
    r.skip();
    testing::check(!(r.ok() && r.atEnd()), text, __FILE__, __LINE__);
  }
  // Bardzo głębokie zagnieżdżenie kończy się błędem, a nie przepełnieniem stosu.
  const std::string deep(100000, '[');
  JsonReader r(deep);
  r.skip();
  CHECK(!r.ok());
}

TEST(czas_utc_z_napisu) {
  int64_t t = 0;
  CHECK(parseUtc("2026-12-01T14:42:00Z", t) && t == utcMsFromCivil(2026, 12, 1, 14, 42));
  CHECK(parseUtc("2026-12-01T14:42:05.25Z", t) && t == utcMsFromCivil(2026, 12, 1, 14, 42, 5) + 250);
  const char* bad[] = {"2026-12-01", "2026-12-01 14:42:00Z", "2026-13-01T00:00:00Z", "2026-12-01T24:00:00Z",
                       "2026-12-01T14:42:00+01:00", "2026-12-01T14:42:00.Z", "x", ""};
  for (const char* text : bad) testing::check(!parseUtc(text, t), text, __FILE__, __LINE__);
}

TEST(mock_wczytuje_sie_w_calosci) {
  BoardData data;
  CHECK(parseBoardData(mockText(), data) == ParseStatus::kOk);
  CHECK(data.loaded && data.mock);
  CHECK(data.countries.size() == 38);
  CHECK(data.ticker.size() == 20);
  CHECK(data.gpwPhases.size() == 8);
  CHECK(data.weather.night.size() == 14);
  CHECK(data.weather.temp == -3 && data.weather.icon == "part");
  CHECK(data.iss.valid());
  const CountryData* pl = data.country("PL");
  CHECK(pl != nullptr && pl->rate == 4.0 && pl->yield == 5.21 && pl->yieldChange == -0.18);
  CHECK(pl != nullptr && pl->yieldDate.day == 30 && pl->yieldDate.month == 11 && pl->sessions.size() == 2);
  const CountryData* estonia = data.country("EE");
  CHECK(estonia != nullptr && std::isnan(estonia->yield) && estonia->rate == 2.0);
  CHECK(data.country("XX") == nullptr);
}

TEST(uszkodzony_plik_nie_psuje_dobrych_danych) {
  const std::string good = mockText();
  BoardData data;
  CHECK(parseBoardData(good, data) == ParseStatus::kOk);
  // Ucięte pobieranie w dowolnym miejscu.
  const std::size_t end = good.rfind('}');
  for (std::size_t n = 0; n <= end; n += n + 40 > end ? 1 : 37) {
    if (!CHECK(parseBoardData(std::string_view(good).substr(0, n), data) == ParseStatus::kBadJson)) break;
  }
  CHECK(parseBoardData("{\"wersja\":1,\"stopy\":[]}", data) == ParseStatus::kNotData);
  CHECK(parseBoardData("{\"wersja\":2}", data) == ParseStatus::kNotData);
  CHECK(parseBoardData("[1,2,3]", data) == ParseStatus::kNotData);
  CHECK(data.countries.size() == 38 && data.ticker.size() == 20);
}

TEST(losowo_popsute_bajty_nie_wywracaja_programu) {
  const std::string good = mockText();
  const char junk[] = "{}[]\",:0123456789-+.eEtfn\\ x";
  uint32_t seed = 20261129;
  const auto next = [&seed]() { return seed = seed * 1664525u + 1013904223u; };
  static FrameBuffer frame;
  const Settings settings;
  int accepted = 0;
  for (int round = 0; round < 600; ++round) {
    std::string text = good;
    for (int k = 0; k <= round % 4; ++k) {
      text[(next() >> 8) % text.size()] = junk[(next() >> 8) % (sizeof(junk) - 1)];
    }
    BoardData data;
    if (parseBoardData(text, data) != ParseStatus::kOk) continue;
    ++accepted;
    // Dane, które przeszły, muszą dać się narysować.
    renderScreen(frame, static_cast<Screen>(round % 4), warsaw(1, round % 24, 7), round * 91, data, settings);
  }
  CHECK(accepted > 20);
}

TEST(zle_wartosci_sa_pomijane) {
  BoardData data;
  const std::string text = wrap(
      R"("pasek":[{"nazwa":"A","wartosc":"duzo"},{"wartosc":1},{"nazwa":"B","wartosc":-5,"zmiana_proc_1d":1e999}],)"
      R"("rentownosci_10y":[{"kod":"PL","wartosc":9000},{"kod":"zle","wartosc":1}],)"
      R"("gieldy":[{"kod":"PL","sesje_utc":[["2026-12-01T10:00:00Z","2026-12-01T09:00:00Z"],["x"],[]]}],)"
      R"("pogoda":{"teraz":{"temp":500},"noc":[{"czas_utc":"2026-12-01T18:00:00Z","T":1}]},)"
      R"("iss_tle":["1","2"],"nieznane":{"a":[1,2]})");
  CHECK(parseBoardData(text, data) == ParseStatus::kOk);
  CHECK(data.ticker.size() == 2 && std::isnan(data.ticker[0].value) && std::isnan(data.ticker[1].value));
  CHECK(data.countries.size() == 1 && std::isnan(data.countries[0].yield));
  CHECK(data.countries[0].hasCalendar && data.countries[0].sessions.empty());
  CHECK(std::isnan(data.weather.temp) && data.weather.night.empty() && !data.iss.valid());
  // Brak wartości też musi dać się narysować.
  static FrameBuffer frame;
  renderScreen(frame, Screen::kDay, warsaw(1, 12, 10), 500, data, Settings{});
}

TEST(ostrzezenia_o_wieku_danych) {
  BoardData data;
  CHECK(activeWarnings(data, 0).size() == 1 && activeWarnings(data, 0)[0].failure);  // brak danych
  data.loaded = true;
  data.generatedMs = warsaw(1, 15, 42);  // wtorek
  CHECK(activeWarnings(data, warsaw(1, 18, 42)).empty());
  const auto late = activeWarnings(data, warsaw(1, 18, 43));
  CHECK(late.size() == 1 && !late[0].failure && late[0].text == "DANE Z 01.12 15:42, BRAK POLACZENIA");
  CHECK(activeWarnings(data, warsaw(5, 12, 0)).empty());  // sobota
  CHECK(!activeWarnings(data, warsaw(7, 12, 0)).empty());  // poniedziałek
  data.mock = true;
  CHECK(activeWarnings(data, warsaw(7, 12, 0)).empty());
  data.mock = false;

  data.warnings = {{false, "STARE", ""}, {true, "PADLO", "10Y_PL"}};
  const auto both = activeWarnings(data, warsaw(7, 12, 0));
  CHECK(both.size() == 2 && both[0].text == "PADLO" && both[1].text == "STARE");
  CHECK(hasFailure(data, "10Y_", "PL"));
  CHECK(!hasFailure(data, "10Y_", "US"));
  CHECK(!hasFailure(data, "STOPA_", "PL"));
}

TEST(brak_dostepu_pokazuje_stare_dane) {
  BoardData data;
  data.accessDenied = true;
  CHECK(activeWarnings(data, 0).size() == 1 && activeWarnings(data, 0)[0].text == "BRAK DANYCH: SPRAWDZ TOKEN");

  const std::string text = mockText();
  CHECK(parseBoardData(text, data) == ParseStatus::kOk);
  CHECK(!data.accessDenied);  // udane pobranie kasuje stan
  static FrameBuffer fresh, denied, empty;
  const int64_t now = warsaw(1, 12, 10);
  renderScreen(fresh, Screen::kDay, now, 0, data, Settings{});
  data.accessDenied = true;
  renderScreen(denied, Screen::kDay, now, 0, data, Settings{});
  // Komunikat jest pierwszy, czerwony i podaje wiek danych; nie ma drugiego o braku połączenia.
  data.mock = false;
  const auto shown = activeWarnings(data, warsaw(3, 12, 0));
  CHECK(shown.size() == 1 && shown[0].failure && shown[0].text == "BRAK DOSTEPU (TOKEN), DANE Z 01.12 15:42");
  // To nie jest pusty ekran: wartości zostają, tylko na żółto (PL 10Y w wierszu y17, kolumny 60-87).
  int white = 0, yellow = 0;
  for (int y = 17; y < 24; ++y) {
    for (int x = 60; x <= 87; ++x) {
      white += fresh.get(x, y) == color::kWhite ? 1 : 0;
      yellow += denied.get(x, y) == color::kYellow ? 1 : 0;
    }
  }
  CHECK(white > 20 && yellow == white);
  renderScreen(empty, Screen::kDay, now, 0, BoardData{}, Settings{});
  CHECK(!sameFrames(denied, empty));
}

TEST(jeden_komunikat_dla_wielu_kodow) {
  BoardData data;
  std::string codes;
  for (int i = 0; i < 40; ++i) codes += std::string(i ? "," : "") + "\"10Y_K" + std::to_string(i) + "\"";
  CHECK(parseBoardData(wrap("\"ostrzezenia\":[{\"poziom\":\"awaria\",\"tekst\":\"BRAK: 10Y X40 (EBC)\",\"kody\":[" +
                            codes + "]},{\"poziom\":\"awaria\",\"tekst\":\"BRAK: ISS (CELESTRAK)\",\"kody\":[]}]"),
                       data) == ParseStatus::kOk);
  CHECK(hasFailure(data, "10Y_", "K0"));
  CHECK(hasFailure(data, "10Y_", "K39"));
  CHECK(!hasFailure(data, "10Y_", "K40"));
  const auto shown = activeWarnings(data, 0);
  CHECK(shown.size() == 2 && shown[0].text == "BRAK: 10Y X40 (EBC)" && shown[1].text == "BRAK: ISS (CELESTRAK)");
}

TEST(kwarantanna_z_pliku) {
  BoardData data;
  CHECK(parseBoardData(wrap("\"kwarantanna\":[{\"poz\":\"STOPA TR\",\"wartosc\":47.5,\"od_utc\":\"2026-12-05T10:30:00Z\"},"
                            "{\"poz\":\"SPX\",\"wartosc\":681240,\"od_utc\":\"2026-12-05T11:00:00Z\"},{\"wartosc\":1}]"),
                       data) == ParseStatus::kOk);
  CHECK(data.quarantine.size() == 2);  // wpis bez pozycji jest pomijany
  CHECK(data.quarantine[0].name == "STOPA TR" && data.quarantine[0].value == 47.5);
  CHECK(data.quarantine[0].sinceMs == fromWarsaw(2026, 12, 5, 11, 30));
  CHECK(data.quarantine[1].name == "SPX" && data.quarantine[1].value == 681240);
  // Brak pola, zły czas i zła liczba nie psują pliku; limit 8 pozycji.
  std::string many;
  for (int i = 0; i < 12; ++i) many += std::string(i ? "," : "") + "{\"poz\":\"P" + std::to_string(i) + "\",\"wartosc\":\"x\",\"od_utc\":\"zle\"}";
  BoardData bad;
  CHECK(parseBoardData(wrap("\"kwarantanna\":[" + many + "]"), bad) == ParseStatus::kOk);
  CHECK(bad.quarantine.size() == 8 && bad.quarantine[0].sinceMs == kNoTime && std::isnan(bad.quarantine[0].value));
  BoardData none;
  CHECK(parseBoardData(wrap("\"mock\":false"), none) == ParseStatus::kOk && none.quarantine.empty());
  // Kwarantanna nie zmienia ostrzeżeń na tablicy.
  CHECK(activeWarnings(data, data.generatedMs).size() == activeWarnings(none, none.generatedMs).size());
}

TEST(kontrola_serii_z_pliku) {
  BoardData data;
  CHECK(parseBoardData(wrap("\"kontrola_serii\":[{\"poz\":\"SPX\",\"powod\":\"ZAMROZONA\",\"data\":\"2026-12-01\"},"
                            "{\"poz\":\"10Y PL\",\"powod\":\"COFNIETA\",\"data\":\"2026-11-30\"},{\"powod\":\"ZAMROZONA\"}]"),
                       data) == ParseStatus::kOk);
  CHECK(data.seriesNotes.size() == 2);  // wpis bez pozycji jest pomijany
  CHECK(data.seriesNotes[0].name == "SPX" && data.seriesNotes[0].reason == "ZAMROZONA" &&
        data.seriesNotes[0].date == "2026-12-01");
  CHECK(data.seriesNotes[1].name == "10Y PL" && data.seriesNotes[1].reason == "COFNIETA");
  std::string many;
  for (int i = 0; i < 12; ++i) many += std::string(i ? "," : "") + "{\"poz\":\"P" + std::to_string(i) + "\",\"powod\":\"ZAMROZONA\",\"data\":\"2026-12-01\"}";
  BoardData capped;
  CHECK(parseBoardData(wrap("\"kontrola_serii\":[" + many + "]"), capped) == ParseStatus::kOk && capped.seriesNotes.size() == 8);
  BoardData none;
  CHECK(parseBoardData(wrap("\"mock\":false"), none) == ParseStatus::kOk && none.seriesNotes.empty());
  // Kontrola serii nie zmienia ostrzeżeń na tablicy (stara wartość jest rysowana regułą świeżości, nie tym polem).
  CHECK(activeWarnings(data, data.generatedMs).size() == activeWarnings(none, none.generatedMs).size());
}

TEST(fazy_gpw_i_sesje_z_danych) {
  BoardData data;
  CHECK(parseBoardData(mockText(), data) == ParseStatus::kOk);
  const auto phase = [&data](int h, int m) { return gpwPhaseAt(data, warsaw(1, h, m)); };
  CHECK(phase(8, 29) == GpwPhase::kClosed);
  CHECK(phase(8, 30) == GpwPhase::kPreOpen);
  CHECK(phase(9, 0) == GpwPhase::kTrading);
  CHECK(phase(16, 49) == GpwPhase::kTrading);
  CHECK(phase(16, 50) == GpwPhase::kPreClose);
  CHECK(phase(17, 0) == GpwPhase::kAfterHours);
  CHECK(phase(17, 5) == GpwPhase::kClosed);
  CHECK(gpwPhaseAt(data, warsaw(5, 12, 0)) == GpwPhase::kClosed);

  // Tokio: sesja 1:00-3:30 i 4:30-7:30 czasu warszawskiego, w środku przerwa.
  const CountryData* japan = data.country("JP");
  CHECK(marketStateAt(japan, warsaw(1, 2, 0)) == MarketState::kOpen);
  CHECK(marketStateAt(japan, warsaw(1, 4, 0)) == MarketState::kClosed);
  CHECK(marketStateAt(japan, warsaw(1, 5, 0)) == MarketState::kOpen);
  CHECK(marketStateAt(nullptr, 0) == MarketState::kUnknown);
  const CountryData noCalendar;
  CHECK(marketStateAt(&noCalendar, 0) == MarketState::kUnknown);
}

namespace {
int64_t utcMs(int y, int m, int d, int h, int mi) { return utcMsFromCivil(y, m, d, h, mi); }
std::string yieldEntry(const char* code, const char* date, const std::string& extra = "") {
  return std::string("{\"kod\":\"") + code + "\",\"wartosc\":3.5,\"zmiana_1m\":0.1,\"data\":\"" + date + "\"" +
         extra + "}";
}

}  // namespace

TEST(swiezosc_rentownosci_liczona_w_dniach) {
  BoardData data;
  CHECK(parseBoardData(wrap("\"rentownosci_10y\":[" + yieldEntry("DE", "2026-11-27") + "," +
                            yieldEntry("LU", "2026-11-30", ",\"bez_benchmarku\":true") + "]"),
                       data) == ParseStatus::kOk);
  const CountryData& de = *data.country("DE");
  CHECK(de.yieldDate.year == 2026 && !de.noBenchmark && data.country("LU")->noBenchmark);
  // Dane z piątku 27.11: weekend się nie liczy, bieżące do wtorku włącznie, w środę już nie.
  CHECK(!yieldIsOutdated(data, de, warsaw(-1, 12, 0)));  // niedziela 29.11
  CHECK(!yieldIsOutdated(data, de, warsaw(1, 23, 59)));  // wtorek 1.12
  CHECK(yieldIsOutdated(data, de, warsaw(2, 0, 0)));     // środa 2.12
  CHECK(yieldIsFresh(data, &de, warsaw(1, 12, 0)) && !yieldIsFresh(data, &de, warsaw(2, 12, 0)));
  // Dane z czwartku 26.11: w weekend i w poniedziałek rano jeszcze białe, we wtorek żółte.
  CountryData thursday = de;
  thursday.yieldDate = {11, 26, 2026};
  CHECK(!yieldIsOutdated(data, thursday, warsaw(-2, 12, 0)));  // sobota
  CHECK(!yieldIsOutdated(data, thursday, warsaw(0, 6, 0)));    // poniedziałek rano
  CHECK(yieldIsOutdated(data, thursday, warsaw(1, 6, 0)));     // wtorek
  CHECK(!yieldIsFresh(data, data.country("LU"), warsaw(0, 12, 0)));  // miesięczne nigdy nie są świeże
  CHECK(!yieldIsFresh(data, nullptr, 0));
  // Dane przykładowe nie starzeją się.
  data.mock = true;
  data.generatedMs = warsaw(0, 12, 0);
  CHECK(!yieldIsOutdated(data, de, warsaw(20, 12, 0)));
}

TEST(swiezosc_rentownosci_biala_szara_zolta_wg_terminow_z_pliku) {
  BoardData data;
  // US 10Y z piątku 4.12: kolejna publikacja (poniedziałek) wg pliku we wtorek 00:30 UTC, dwie sesje w tyle od środy 00:30.
  const std::string us = yieldEntry("US", "2026-12-04",
                                    ",\"szara_od_utc\":\"2026-12-08T00:30:00Z\",\"zolta_od_utc\":\"2026-12-09T00:30:00Z\"");
  CHECK(parseBoardData(wrap("\"rentownosci_10y\":[" + us + "]"), data) == ParseStatus::kOk);
  const CountryData& c = *data.country("US");
  CHECK(c.yieldGreyFromMs == utcMs(2026, 12, 8, 0, 30) && c.yieldYellowFromMs == utcMs(2026, 12, 9, 0, 30));
  const auto state = [&](int64_t t) { return yieldIsOutdated(data, c, t) ? 2 : yieldIsBehind(data, c, t) ? 1 : 0; };
  CHECK(state(utcMs(2026, 12, 5, 9, 0)) == 0);    // sobota: biała
  CHECK(state(utcMs(2026, 12, 7, 23, 0)) == 0);   // poniedziałek wieczór, przed terminem publikacji
  CHECK(state(utcMs(2026, 12, 8, 0, 31)) == 1);   // po terminie, bez nowej wartości: szara
  CHECK(state(utcMs(2026, 12, 9, 0, 31)) == 2);   // dwie sesje w tyle: żółta z datą
  CHECK(!yieldIsFresh(data, &c, utcMs(2026, 12, 8, 1, 0)));
  // PL 10Y (BondSpot, drugi fixing po 16:00 UTC, lag +1,0 h od 5.12.2026): wartość z piątku 4.12 jest biała przez cały
  // poniedziałek do 17:05 UTC (dawniej lag -5,5 h szarzyła ją rano o 10:35, gdy drugiego fixingu jeszcze nie było).
  BoardData pl;
  const std::string plJson = yieldEntry("PL", "2026-12-04",
                                        ",\"szara_od_utc\":\"2026-12-07T17:05:00Z\",\"zolta_od_utc\":\"2026-12-08T17:05:00Z\"");
  CHECK(parseBoardData(wrap("\"rentownosci_10y\":[" + plJson + "]"), pl) == ParseStatus::kOk);
  const CountryData& plc = *pl.country("PL");
  CHECK(!yieldIsBehind(pl, plc, utcMs(2026, 12, 7, 10, 35)) && yieldIsFresh(pl, &plc, utcMs(2026, 12, 7, 10, 35)));
  CHECK(!yieldIsBehind(pl, plc, utcMs(2026, 12, 7, 17, 4)));
  CHECK(yieldIsBehind(pl, plc, utcMs(2026, 12, 7, 17, 6)) && !yieldIsOutdated(pl, plc, utcMs(2026, 12, 7, 17, 6)));
  CHECK(yieldIsOutdated(pl, plc, utcMs(2026, 12, 8, 17, 6)));
  // Bez terminów w pliku (kraje miesięczne, stary plik, dane przykładowe): reguła dwóch dni roboczych, nigdy szara.
  BoardData old;
  CHECK(parseBoardData(wrap("\"rentownosci_10y\":[" + yieldEntry("DE", "2026-11-27") + "]"), old) == ParseStatus::kOk);
  const CountryData& de = *old.country("DE");
  CHECK(!yieldIsBehind(old, de, utcMs(2026, 12, 8, 12, 0)) && yieldIsOutdated(old, de, utcMs(2026, 12, 8, 12, 0)));
}

namespace {
TickerItem tickerItem(const char* name, const char* date, const char* grey) {
  BoardData data;
  const std::string json = std::string("\"pasek\":[{\"nazwa\":\"") + name + "\",\"wartosc\":1.5,\"zmiana_proc_1d\":0.1,\"data\":\"" +
                           date + "\",\"szara_od_utc\":\"" + grey + "\"}]";
  CHECK(parseBoardData(wrap(json), data) == ParseStatus::kOk);
  return data.ticker.at(0);
}
}  // namespace

TEST(swiezosc_paska_biala_do_otwarcia_nastepnej_sesji) {
  BoardData data;
  // NASDAQ: cena z piątku 4.12 jest biała do otwarcia w poniedziałek 15:30 (14:30 UTC), potem szara aż do nowej ceny.
  const TickerItem friday = tickerItem("NASDAQ", "2026-12-04", "2026-12-07T14:30:00Z");
  CHECK(tickerPriceIsCurrent(data, friday, warsaw(4, 22, 30)));  // piątek 22:30
  CHECK(tickerPriceIsCurrent(data, friday, warsaw(5, 12, 0)));   // sobota
  CHECK(tickerPriceIsCurrent(data, friday, warsaw(7, 15, 0)));    // poniedziałek 15:00
  CHECK(!tickerPriceIsCurrent(data, friday, warsaw(7, 15, 40)));  // 15:40 bez nowej ceny: szara
  // Z ceną z poniedziałku (wtorkowe otwarcie za dobę) pozostaje biała.
  const TickerItem monday = tickerItem("NASDAQ", "2026-12-07", "2026-12-08T14:30:00Z");
  CHECK(tickerPriceIsCurrent(data, monday, warsaw(7, 15, 40)));
  // USDPLN: kurs NBP z piątku jest biały do poniedziałkowego fixingu 12:00; po nim szary, aż pojawi się nowy.
  const TickerItem usd = tickerItem("USDPLN", "2026-12-04", "2026-12-07T11:00:00Z");
  CHECK(tickerPriceIsCurrent(data, usd, warsaw(7, 11, 59)));
  CHECK(!tickerPriceIsCurrent(data, usd, warsaw(7, 12, 1)));
  CHECK(tickerPriceIsCurrent(data, tickerItem("USDPLN", "2026-12-07", "2026-12-08T11:00:00Z"), warsaw(7, 12, 1)));
}

namespace {
std::string isoUtc(int64_t ms) {
  int y = 0, m = 0, d = 0;
  const int64_t days = ms / 86400000;
  civilFromDays(days, y, m, d);
  const int64_t rest = ms - days * 86400000;
  char text[32];
  snprintf(text, sizeof text, "%04d-%02d-%02dT%02d:%02d:%02dZ", y, m, d, static_cast<int>(rest / 3600000),
           static_cast<int>(rest / 60000 % 60), static_cast<int>(rest / 1000 % 60));
  return text;
}

std::string countryOf(const char* c) { return c == nullptr ? std::string() : std::string(c); }

// Ile razy kraj jest na ekranie w kolejnych godzinach [from, from + count).
int appearances(const BoardData& data, const std::string& code, int64_t fromSlot, int count) {
  int n = 0;
  for (int i = 0; i < count; ++i) {
    const RotationPair p = rotationPair(data, (fromSlot + i) * kRotationSlotMs);
    n += countryOf(p.first) == code || countryOf(p.second) == code ? 1 : 0;
  }
  return n;
}
}  // namespace

TEST(rotacja_losowa_zasady_i_powtarzalnosc) {
  BoardData empty;
  const int64_t base = warsaw(1, 12, 0) / kRotationSlotMs;
  RotationPair previous;
  std::set<std::string> seen;
  for (int i = 0; i < 500; ++i) {
    const int64_t now = (base + i) * kRotationSlotMs + 1234;  // chwila wewnątrz godziny nic nie zmienia
    const RotationPair p = rotationPair(empty, now);
    CHECK(p.first != nullptr && p.second != nullptr);
    CHECK(countryOf(p.first) != countryOf(p.second));                           // nigdy ten sam naraz
    CHECK(countryOf(p.first) != "PL" && countryOf(p.first) != "US" && countryOf(p.second) != "PL" &&
          countryOf(p.second) != "US");
    if (previous.first != nullptr) {  // ani dwa razy pod rząd
      CHECK(countryOf(p.first) != countryOf(previous.first) && countryOf(p.first) != countryOf(previous.second));
      CHECK(countryOf(p.second) != countryOf(previous.first) && countryOf(p.second) != countryOf(previous.second));
    }
    const RotationPair again = rotationPair(empty, (base + i) * kRotationSlotMs + 3599000);
    CHECK(std::string(again.first) == p.first && std::string(again.second) == p.second);  // ziarno z czasu
    seen.insert(p.first);
    seen.insert(p.second);
    previous = p;
  }
  CHECK(seen.size() == static_cast<std::size_t>(kRotationCountries));  // z czasem każdy kraj się pojawia
}

TEST(rotacja_losowa_swieze_dane_maja_wieksza_wage_a_dawno_niewidziane_wracaja) {
  const int64_t now = warsaw(1, 12, 0);
  BoardData data;
  CHECK(parseBoardData(wrap("\"rentownosci_10y\":[" + yieldEntry("DE", "2026-11-30") + "," +
                            yieldEntry("FR", "2026-11-30") + "," + yieldEntry("IT", "2026-10-31") + "]"),
                       data) == ParseStatus::kOk);
  // Dane przykładowe nie starzeją się (liczone od chwili wygenerowania), inaczej po 3 dniach z 2000 godzin
  // każdy kraj byłby opóźniony.
  data.mock = true, data.generatedMs = now;
  const int64_t base = now / kRotationSlotMs;
  const int de = appearances(data, "DE", base, 2000), it = appearances(data, "IT", base, 2000);
  const int pl = appearances(data, "IS", base, 2000);
  // Waga rośnie z czasem nieobecności, więc w długim biegu przewaga wagi 3x daje ok. pierwiastek z 3 (1,7x).
  std::printf("      rotacja 2000 godzin: swiezy DE %d, opozniony IT %d, bez danych IS %d\n", de, it, pl);
  CHECK(de * 10 > it * 14 && de * 10 > pl * 14);
  CHECK(it > 0 && pl > 0);
  // Brak czasu od ostatniego pokazania podnosi wagę, więc nawet opóźniony kraj nie znika na długo.
  int longestGap = 0, gap = 0;
  for (int i = 0; i < 2000; ++i) {
    const RotationPair p = rotationPair(data, (base + i) * kRotationSlotMs);
    if (countryOf(p.first) == "IT" || countryOf(p.second) == "IT") gap = 0;
    else longestGap = std::max(longestGap, ++gap);
  }
  CHECK(longestGap < 60);
}

TEST(rotacja_losowa_nowe_dane_dawno_niewidzianego_kraju_dostaja_boost) {
  // Dla wielu chwil dotarcia nowych danych NZ liczymy pojawienia w ciągu 2 godzin po dotarciu z polem
  // "nowe_od_utc" i bez niego: boost ma je wyraźnie zwiększyć.
  int withBoost = 0, without = 0;
  const int64_t base = warsaw(1, 12, 0) / kRotationSlotMs;
  for (int k = 0; k < 400; ++k) {
    const int64_t arrivalSlot = base + 100 + k * 7;
    const int64_t arrivalMs = arrivalSlot * kRotationSlotMs;
    BoardData plain, boosted;
    CHECK(parseBoardData(wrap("\"rentownosci_10y\":[" + yieldEntry("NZ", "2026-11-30") + "]"), plain) == ParseStatus::kOk);
    CHECK(parseBoardData(wrap("\"rentownosci_10y\":[" + yieldEntry("NZ", "2026-11-30", ",\"nowe_od_utc\":\"" + isoUtc(arrivalMs) + "\"") + "]"),
                         boosted) == ParseStatus::kOk);
    CHECK(boosted.country("NZ") != nullptr && boosted.country("NZ")->yieldNewMs == arrivalMs);
    withBoost += appearances(boosted, "NZ", arrivalSlot, 2);
    without += appearances(plain, "NZ", arrivalSlot, 2);
  }
  CHECK(withBoost > without * 12 / 10);
}

TEST(rekord_w_pasku_od_razu_po_przebiciu_szczytu) {
  const auto frameFor = [](const std::string& item) {
    BoardData data;
    CHECK(parseBoardData(wrap("\"mock\":true,\"pasek\":[" + item + "]"), data) == ParseStatus::kOk);
    static FrameBuffer frame;
    renderScreen(frame, Screen::kDay, warsaw(1, 12, 10), 0, data, Settings{});
    int gold = 0;
    for (int y = 55; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) gold += frame.get(x, y) == color::kGold ? 1 : 0;
    }
    return gold;
  };
  CHECK(frameFor(R"({"nazwa":"WIG","wartosc":101,"ath":100,"od_szczytu_proc":-0.5})") > 0);
  CHECK(frameFor(R"({"nazwa":"WIG","wartosc":99,"ath":100,"od_szczytu_proc":-1})") == 0);
  CHECK(frameFor(R"({"nazwa":"WIG","wartosc":99,"od_szczytu_proc":0})") > 0);
}

TEST(opoznione_notowanie_ma_date_na_pasku) {
  const auto yellow = [](const std::string& item) {
    BoardData data;
    CHECK(parseBoardData(wrap("\"mock\":true,\"pasek\":[" + item + "]"), data) == ParseStatus::kOk);
    static FrameBuffer frame;
    renderScreen(frame, Screen::kDay, warsaw(1, 12, 10), 0, data, Settings{});
    int count = 0;
    for (int y = 55; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) count += frame.get(x, y) == color::kYellow ? 1 : 0;
    }
    return count;
  };
  const std::string base = R"({"nazwa":"SPX","wartosc":7,"zmiana_proc_1d":1,"data":"2026-11-25")";
  CHECK(yellow(base + "}") == 0);
  CHECK(yellow(base + R"(,"opozniony":false})") == 0);
  CHECK(yellow(base + R"(,"opozniony":true})") > 20);
  CHECK(yellow(R"({"nazwa":"SPX","wartosc":7,"opozniony":true})") == 0);  // bez daty nie ma czego pokazać
}

TEST(pasek_przewija_sie_w_petli) {
  BoardData data;
  CHECK(parseBoardData(wrap(R"("mock":true,"pasek":[{"nazwa":"SPX","wartosc":1}])"), data) == ParseStatus::kOk);
  static FrameBuffer start, later, again;
  const int64_t now = warsaw(1, 12, 10);
  renderScreen(start, Screen::kDay, now, 0, data, Settings{});
  renderScreen(later, Screen::kDay, now, 1000, data, Settings{});
  CHECK(!sameFrames(start, later));
  // 22 diody na sekundę: po sekundzie obraz paska jest przesunięty dokładnie o 22 kolumny.
  for (int y = 55; y < kHeight; ++y) {
    for (int x = 0; x < kWidth - kTickerSpeed; ++x) {
      if (!CHECK(later.get(x, y) == start.get(x + kTickerSpeed, y))) return;
    }
  }
  // Krótki pasek powtarza się, aż wypełni szerokość, i wraca do początku.
  int lit = 0;
  for (int x = 96; x < kWidth; ++x) {
    for (int y = 55; y < kHeight; ++y) lit += later.get(x, y) != color::kBlack ? 1 : 0;
  }
  CHECK(lit > 0);
  renderScreen(again, Screen::kDay, now, 9000000000000000LL, data, Settings{});
}
