// Zadanie 3 (11.12.2026): długie obliczenia ekranów robią się z wyprzedzeniem w wolnych chwilach klatek, więc pierwsza
// klatka po wejściu na ekran niczego nie liczy w całości. Czasu na tablicy tu nie mierzymy (komputer jest 500-1000 razy
// szybszy): sprawdzamy, że pierwsza klatka nie wykonuje pełnego liczenia i że obraz jest taki sam jak bez przygotowania.
#include "civil_time.h"
#include "render.h"
#include "screens/map_screen.h"
#include "screens/xmas_screen.h"
#include "testing.h"

using namespace tablica;

namespace {
int differentPixels(const Canvas& a, const Canvas& b) {
  int different = 0;
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) different += a.get(x, y) != b.get(x, y);
  }
  return different;
}
}  // namespace

TEST(przygotowanie_mapa_pierwsza_klatka_bez_pelnego_liczenia_i_ten_sam_obraz) {
  static FrameBuffer cached, direct;
  static RenderCache cache;
  const BoardData data;
  const Settings settings;
  const int64_t minuteStart = utcMsFromCivil(2026, 6, 15, 10) + 0;  // 10:00:00 UTC
  // Do 15. sekundy minuty nic nie składa się na następną, a bieżąca nie jest jeszcze pamiętana: składa się bieżąca.
  int calls = 0;
  while (prewarmCaches(settings, data, minuteStart + 20000, &cache)) {
    CHECK(++calls <= kHeight + 1);  // po jednym wierszu: 64 wywołania
  }
  CHECK(calls == kHeight);
  // Wejście na ekran w następnej minucie: tylko kopiowanie, obraz identyczny z liczonym bez pamięci.
  const int64_t entry = minuteStart + 61000;
  renderScreen(cached, Screen::kMap, entry, 0, data, settings, &cache);
  CHECK(cache.mapFullBuilds == 0);
  renderScreen(direct, Screen::kMap, entry, 0, data, settings, nullptr);
  CHECK(differentPixels(cached, direct) == 0);
  // Bez przygotowania (inna minuta) mapa liczy się w całości, jak dawniej.
  renderScreen(cached, Screen::kMap, minuteStart + 5 * 60000, 0, data, settings, &cache);
  CHECK(cache.mapFullBuilds == 1);
  // Gotowa minuta nie jest składana drugi raz.
  CHECK(!prewarmCaches(settings, data, entry, &cache) || cache.mapMinute != entry / kMinuteMs);
}

TEST(przygotowanie_swieta_pierwsza_klatka_bez_calego_przejscia_i_ten_sam_obraz) {
  static FrameBuffer cached, direct;
  static RenderCache cache;
  static XmasLayers* const layers = createXmasLayers(nullptr);
  static XmasLayers* const reference = createXmasLayers(nullptr);
  CHECK(layers != nullptr && reference != nullptr);
  cache.xmas = layers;
  BoardData data;
  data.weather.temp = 1;
  data.weather.icon = "part";
  const Settings settings;
  const int64_t now = utcMsFromCivil(2026, 12, 24, 12, 0);  // sezon świąteczny
  int calls = 0;
  while (prewarmCaches(settings, data, now, &cache)) {
    CHECK(++calls <= kHeight + 1);
  }
  CHECK(calls >= 1 && calls <= kHeight);
  CHECK(xmasFullPasses(*layers) == 0);
  renderScreen(cached, Screen::kXmas, now, 300, data, settings, &cache);
  CHECK(xmasFullPasses(*layers) == 0);  // pierwsza klatka po wejściu: gotowe niebo, bez przejścia w całości
  drawXmasScreen(direct, now, 300, data, settings, *reference, false);
  CHECK(differentPixels(cached, direct) == 0);
  CHECK(!prewarmCaches(settings, data, now, &cache));  // to samo niebo nie jest składane drugi raz
}

TEST(przygotowanie_bez_pamieci_nic_nie_robi) {
  const BoardData data;
  const Settings settings;
  CHECK(!prewarmCaches(settings, data, 0, nullptr));
}