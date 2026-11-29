// Plik z automatu danych (złożony z nagranych prawdziwych odpowiedzi) czytany i rysowany przez rdzeń.
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "market_clock.h"
#include "render.h"
#include "testing.h"

using namespace tablica;

namespace {
std::string readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
}  // namespace

TEST(rdzen_czyta_plik_automatu) {
  BoardData data;
  const std::string text = readFile(testing::vectorsDir() + "/automat.json");
  CHECK(!text.empty());
  CHECK(parseBoardData(text, data) == ParseStatus::kOk);
  CHECK(data.loaded && !data.mock);
  CHECK(data.countries.size() == 38);
  CHECK(data.ticker.size() == 13);
  CHECK(data.warnings.empty());

  const CountryData* poland = data.country("PL");
  CHECK(poland != nullptr && std::fabs(poland->yield - 6.05) < 1e-9 && std::fabs(poland->rate - 3.75) < 1e-9);
  CHECK(poland != nullptr && poland->yieldDate.day == 27 && poland->yieldDate.month == 11);
  const CountryData* turkey = data.country("TR");
  CHECK(turkey != nullptr && std::isnan(turkey->yield) && !std::isnan(turkey->rate));
  for (const TickerItem& item : data.ticker) CHECK(!std::isnan(item.value) && !std::isnan(item.changePct));

  // Poniedziałek 30.11.2026 w południe: GPW handluje, jest orbita ISS i Voyager.
  const int64_t noon = fromWarsaw(2026, 11, 30, 12, 0);
  CHECK(gpwPhaseAt(data, noon) == GpwPhase::kTrading);
  CHECK(marketStateAt(poland, noon) == MarketState::kOpen);
  CHECK(marketStateAt(data.country("US"), noon) == MarketState::kClosed);
  CHECK(marketStateAt(data.country("CR"), noon) == MarketState::kUnknown);
  CHECK(data.iss.valid());
  CHECK(data.voyager.km > 2.5e10);
  CHECK(!std::isnan(data.weather.temp) && data.weather.night.size() == 14);
  CHECK(activeWarnings(data, data.generatedMs + 60 * kMinuteMs).empty());

  static FrameBuffer frame;
  for (int screen = 0; screen < 4; ++screen) {
    renderScreen(frame, static_cast<Screen>(screen), noon, 5000, data, Settings{});
  }
}
