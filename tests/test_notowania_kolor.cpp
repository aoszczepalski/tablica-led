// Kolor ceny na pasku Notowań: biała z dzisiejszej sesji, przygaszona z poprzedniego zamknięcia.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "render.h"
#include "screens/day_screen.h"
#include "testing.h"

using namespace tablica;

namespace {

BoardData mockData() {
  std::ifstream in("mock/dane.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  BoardData data;
  CHECK(parseBoardData(text, data) == ParseStatus::kOk);
  return data;
}

void savePpm(const std::string& path, const FrameBuffer& frame) {
  std::ofstream out(path, std::ios::binary);
  out << "P6\n" << kWidth << ' ' << kHeight << "\n255\n";
  out.write(reinterpret_cast<const char*>(frame.data()), kWidth * kHeight * 3);
}

bool current(const BoardData& data, const char* name, int64_t now) {
  for (const TickerItem& item : data.ticker) {
    if (item.name == name) return tickerPriceIsCurrent(data, item, now);
  }
  CHECK(false);
  return false;
}

// Daty notowań, jakie automat podaje o danej porze piątku 4.12.2026 (sobota: nic nowego od piątku).
BoardData scenario(int hour, int minute, bool saturday) {
  BoardData data = mockData();
  const int today = 4;
  const int minutes = hour * 60 + minute;
  const bool plOpen = !saturday && minutes >= 9 * 60 + 5;   // GPW i Xetra: pierwsza cena po otwarciu 9:00
  const bool usOpen = !saturday && minutes >= 15 * 60 + 35;  // USA: 15:30
  const bool fxPl = !saturday && minutes >= 12 * 60;         // NBP około 12:00
  const bool fxEu = !saturday && minutes >= 16 * 60;         // EBC około 16:00
  for (TickerItem& item : data.ticker) {
    int day = 3;
    const std::string& n = item.name;
    if (n == "WIG" || n == "WIG20" || n == "MWIG40" || n == "SWIG80" || n == "DAX" || n == "MDAX" || n == "STOXX600") {
      day = plOpen ? today : (saturday ? 4 : 3);
    } else if (n == "NIKKEI" || n == "KOSPI") {
      day = saturday ? 4 : today;  // Azja otwiera się o 1:00 czasu warszawskiego
    } else if (n == "SPX" || n == "NASDAQ") {
      day = usOpen ? today : (saturday ? 4 : 3);
    } else if (n == "EURPLN" || n == "USDPLN" || n == "GBPPLN") {
      day = fxPl ? today : (saturday ? 4 : 3);
    } else if (n == "EURUSD") {
      day = fxEu ? today : (saturday ? 4 : 3);
    } else if (n == "ZLOTO" || n == "SREBRO" || n == "ROPA") {
      day = saturday ? 4 : today;
    }
    item.date = DataDate{12, day, 2026};
  }
  return data;
}

}  // namespace

TEST(notowania_kolor_ceny_wedlug_sesji) {
  static FrameBuffer f;
  struct Case {
    const char* name;
    int day, hour, minute;
    bool saturday;
  };
  const Case cases[] = {{"0800", 4, 8, 0, false}, {"0920", 4, 9, 20, false}, {"1500", 4, 15, 0, false},
                        {"1600", 4, 16, 0, false}, {"sobota", 5, 12, 0, true}};
  for (const Case& c : cases) {
    BoardData data = scenario(c.hour, c.minute, c.saturday);
    data.generatedMs = fromWarsaw(2026, 12, c.day, c.hour, c.minute) - 5 * kMinuteMs;
    const int64_t now = fromWarsaw(2026, 12, c.day, c.hour, c.minute);
    const bool plWhite = !c.saturday && c.hour * 60 + c.minute >= 9 * 60 + 5;
    const bool usWhite = !c.saturday && c.hour * 60 + c.minute >= 15 * 60 + 35;
    CHECK(current(data, "WIG", now) == plWhite);
    CHECK(current(data, "DAX", now) == plWhite);
    CHECK(current(data, "SPX", now) == usWhite);
    CHECK(current(data, "NIKKEI", now) == !c.saturday);
    CHECK(current(data, "BTC", now));  // całą dobę biała przy świeżych danych
    CHECK(current(data, "EURPLN", now) == (!c.saturday && c.hour >= 12));
    CHECK(current(data, "EURUSD", now) == (!c.saturday && c.hour >= 16));
    renderScreen(f, Screen::kDay, now + 3000, 0, data, Settings{});
    savePpm(testing::outputDir() + "/notowania_kolor_" + c.name + ".ppm", f);
    for (int k = 1; k <= 7; ++k) {  // kolejne ekrany przewijanego paska do podgladu
      renderScreen(f, Screen::kDay, now + 3000, k * 4500, data, Settings{});
      savePpm(testing::outputDir() + "/notowania_kolor_" + c.name + "_" + std::to_string(k) + ".ppm", f);
    }
  }
  // Kryptowaluta starsza niż godzina: szara.
  BoardData data = scenario(12, 0, false);
  const int64_t now = fromWarsaw(2026, 12, 4, 12, 0);
  data.generatedMs = now - 61 * kMinuteMs;
  CHECK(!current(data, "BTC", now));
  data.generatedMs = now - 59 * kMinuteMs;
  CHECK(current(data, "ETH", now));
  // Plik bez dat (stary format): bez przygaszania.
  BoardData old = mockData();
  CHECK(current(old, "WIG", now));
}
