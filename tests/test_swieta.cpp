// Ekran świąteczny F5: zgodność z wzorcami z makiety co do diody oraz testy z punktu 14
// specyfikacji (docs/F5_niebo_geochron.md): pozycje ciał, chwile pojawiania się, napis i sanie.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

#include "civil_time.h"
#include "render.h"
#include "screens/xmas_screen.h"
#include "sky_view.h"
#include "testing.h"

using namespace tablica;

namespace {

constexpr int kBytes = kWidth * kHeight * 3;
constexpr double kLat = 52.2297, kLon = 21.0122;
// Numery obiektów w SkyView: cztery planety, potem gwiazdy w kolejności katalogu.
constexpr int kVenus = 0, kSirius = 4, kVega = 6;

XmasLayers& layersA() {
  static XmasLayers* const layers = createXmasLayers(nullptr);
  return *layers;
}
XmasLayers& layersB() {
  static XmasLayers* const layers = createXmasLayers(nullptr);
  return *layers;
}

std::string readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

bool readSky(std::istringstream& s, SkyView& sky) {
  s >> sky.sunAz >> sky.sunAlt >> sky.moonAz >> sky.moonAlt >> sky.moonLit >> sky.moonElongation >> sky.latitude >>
      sky.count;
  if (!s || sky.count < 0 || sky.count > kMaxSkyObjects) return false;
  for (int i = 0; i < sky.count; ++i) {
    SkyObject& o = sky.objects[i];
    uint32_t color = 0;
    int planet = 0, pleiades = 0;
    s >> o.az >> o.alt >> o.mag >> color >> planet >> pleiades;
    o.color = rgb(color);
    o.planet = planet != 0;
    o.pleiades = pleiades != 0;
  }
  return static_cast<bool>(s);
}

// Chwila podana czasem warszawskim (grudzień i styczeń: UTC+1).
int64_t warsaw(int year, int month, int day, int hour, int minute) {
  return fromWarsaw(year, month, day, hour, minute);
}

XmasInfo show(int64_t nowMs, int64_t screenMs, const char* icon = "sun") {
  static FrameBuffer frame;
  BoardData data;
  data.weather.temp = -4;
  data.weather.icon = icon;
  Settings settings;
  settings.latitude = kLat;
  settings.longitude = kLon;
  XmasInfo info;
  drawXmasScreen(frame, nowMs, screenMs, data, settings, layersA(), false, &info);
  return info;
}

bool sees(int64_t nowMs, int object) { return (show(nowMs, 0).visible >> object) & 1; }

double distance(double az1, double alt1, double az2, double alt2) {
  const double dx = xmasSkyX(az1) - xmasSkyX(az2), dy = xmasSkyY(alt1) - xmasSkyY(alt2);
  return std::sqrt(dx * dx + dy * dy);
}

// Czy ciało w ogóle trafia na ekran (poza nim różnica niczego nie zmienia).
bool onScreen(double az, double alt) { return alt > 0 && xmasSkyX(az) > -2 && xmasSkyX(az) < kWidth + 1; }

}  // namespace

TEST(swieta_zgodne_z_makieta) {
  const std::string dir = testing::vectorsDir() + "/ekrany/";
  std::ifstream list(dir + "swieta.tsv", std::ios::binary);
  CHECK(list.good());
  static FrameBuffer frame;
  int compared = 0, identical = 0;
  std::string line;
  while (std::getline(list, line)) {
    std::istringstream s(line);
    std::string name;
    int kind = 0, sleigh = 0;
    XmasInput in;
    s >> name >> in.nowMs >> in.animMs >> kind >> sleigh >> in.temp;
    if (!testing::check(readSky(s, in.sky), name.c_str(), __FILE__, __LINE__)) continue;
    in.cloudMs = in.animMs;  // w makiecie chmury płyną z zegarem animacji
    in.weather = xmasWeatherOf(static_cast<XmasKind>(kind));
    in.sleigh = static_cast<XmasSleigh>(sleigh);
    drawXmasScene(frame, in, layersA(), false);

    const std::string expected = readFile(dir + name + ".rgb");
    if (!testing::check(expected.size() == static_cast<std::size_t>(kBytes), name.c_str(), __FILE__, __LINE__)) {
      continue;
    }
    ++compared;
    const auto* got = reinterpret_cast<const unsigned char*>(frame.data());
    std::ofstream out(testing::outputDir() + "/ekran_" + name + ".ppm", std::ios::binary);
    out << "P6\n" << kWidth << ' ' << kHeight << "\n255\n";
    out.write(reinterpret_cast<const char*>(got), kBytes);
    int different = 0, largest = 0, minX = kWidth, minY = kHeight, maxX = -1, maxY = -1;
    for (int i = 0; i < kWidth * kHeight; ++i) {
      int worst = 0;
      for (int c = 0; c < 3; ++c) {
        const int d = std::abs(static_cast<int>(got[i * 3 + c]) -
                               static_cast<int>(static_cast<unsigned char>(expected[static_cast<std::size_t>(i * 3 + c)])));
        if (d > worst) worst = d;
      }
      if (worst == 0) continue;
      ++different;
      if (worst > largest) largest = worst;
      const int x = i % kWidth, y = i / kWidth;
      minX = x < minX ? x : minX, minY = y < minY ? y : minY;
      maxX = x > maxX ? x : maxX, maxY = y > maxY ? y : maxY;
    }
    if (different == 0) {
      ++identical;
      continue;
    }
    std::printf("  %s: rozne diody: %d, najwieksza roznica kanalu: %d, obszar x %d-%d, y %d-%d\n", name.c_str(),
                different, largest, minX, maxX, minY, maxY);
    testing::check(false, name.c_str(), __FILE__, __LINE__);
  }
  std::printf("      swieta: %d wzorcow porownanych, identycznych co do diody: %d\n", compared, identical);
  CHECK(compared == 33);
}

// Astronomia rdzenia kontra makieta we wszystkich pokazach sezonu, w diodach na ekranie.
TEST(swieta_niebo_rdzenia_jak_w_makiecie) {
  std::ifstream list(testing::vectorsDir() + "/ekrany/swieta_niebo.tsv", std::ios::binary);
  CHECK(list.good());
  double sun = 0, moon = 0, planets = 0, stars = 0, lit = 0;
  int shows = 0;
  std::string line;
  while (std::getline(list, line)) {
    std::istringstream s(line);
    long long utc = 0;
    s >> utc;
    SkyView want;
    if (!CHECK(readSky(s, want))) return;
    const SkyView got = computeSkyView(utc, kLat, kLon);
    if (!CHECK(got.count == want.count)) return;
    ++shows;
    if (onScreen(want.sunAz, want.sunAlt)) {
      sun = std::fmax(sun, distance(got.sunAz, got.sunAlt, want.sunAz, want.sunAlt));
    }
    if (onScreen(want.moonAz, want.moonAlt)) {
      moon = std::fmax(moon, distance(got.moonAz, got.moonAlt, want.moonAz, want.moonAlt));
    }
    lit = std::fmax(lit, std::fabs(got.moonLit - want.moonLit));
    for (int i = 0; i < want.count; ++i) {
      const SkyObject &w = want.objects[i], &g = got.objects[i];
      CHECK(g.planet == w.planet && g.pleiades == w.pleiades && g.color == w.color && g.mag == w.mag);
      if (!onScreen(w.az, w.alt) || w.alt < 1.5) continue;
      double& worst = w.planet ? planets : stars;
      worst = std::fmax(worst, distance(g.az, g.alt, w.az, w.alt));
    }
  }
  std::printf("      %d pokazow, najwiekszy blad w diodach: Slonce %.2f, Ksiezyc %.2f, planety %.2f, gwiazdy %.2f; "
              "oswietlenie Ksiezyca %.1f%%\n",
              shows, sun, moon, planets, stars, lit * 100);
  // Księżyc rdzenia to wzory z ekranu F3 (kilka wyrazów mniej): nisko nad horyzontem bywa do 1 diody
  // od makiety (docs/01_ekrany.md, F5). Chwile z tabeli specyfikacji mieszczą się w 0,5 diody.
  CHECK(sun < 0.5 && moon < 1.0 && planets < 0.5 && stars < 0.5 && lit < 0.02);
}

// Tabela z punktu 14: położenia Słońca i Księżyca z tolerancją 0,5 diody.
TEST(swieta_pozycje_z_tabeli_specyfikacji) {
  struct Row {
    int month, day, hour, minute;
    double sunX, sunY, moonX, moonY;  // -1: w tabeli nie ma
  };
  const Row rows[] = {
      {12, 24, 8, 0, 41.8, 46.8, 123, 44.3}, {12, 24, 11, 30, 62.9, 32.8, -1, -1},
      {12, 24, 15, 0, 84.2, 45, -1, -1},     {12, 24, 15, 30, 86.9, 50.1, 1.5, 50},
      {12, 24, 16, 0, -1, -1, 4, 45.2},      {12, 24, 18, 0, -1, -1, 13.7, 30.7},
      {12, 24, 21, 0, -1, -1, 29.2, 14.5},   {12, 12, 16, 0, -1, -1, 74.3, 35.3},
      {1, 3, 8, 0, 41.3, 46.8, 63.3, 33.7},  {12, 24, 20, 0, -1, -1, 23.5, 19.1},
      {12, 6, 11, 0, 60.6, 32.3, 74.4, 34.4},
  };
  for (const Row& r : rows) {
    const SkyView sky = computeSkyView(warsaw(r.month == 1 ? 2027 : 2026, r.month, r.day, r.hour, r.minute) + 12000,
                                       kLat, kLon);
    if (r.sunX >= 0) {
      CHECK(std::fabs(xmasSkyX(sky.sunAz) - r.sunX) <= 0.5 && std::fabs(xmasSkyY(sky.sunAlt) - r.sunY) <= 0.5);
    }
    if (r.moonX >= 0) {
      const bool ok = std::fabs(xmasSkyX(sky.moonAz) - r.moonX) <= 0.5 &&
                      std::fabs(xmasSkyY(sky.moonAlt) - r.moonY) <= 0.5;
      if (!ok) {
        std::printf("  Ksiezyc %02d.%02d %02d:%02d: (%.1f, %.1f), w tabeli (%.1f, %.1f)\n", r.day, r.month, r.hour,
                    r.minute, xmasSkyX(sky.moonAz), xmasSkyY(sky.moonAlt), r.moonX, r.moonY);
      }
      CHECK(ok);
    }
  }
}

TEST(swieta_pierwsza_gwiazdka_i_pojawianie_sie_obiektow) {
  const auto wigilia = [](int hour, int minute) { return warsaw(2026, 12, 24, hour, minute); };
  CHECK(show(wigilia(8, 0), 0).caption == "WESOLEJ WIGILII!");
  CHECK(show(wigilia(15, 30), 0).caption == "WESOLEJ WIGILII!");
  const XmasInfo four = show(wigilia(16, 0), 0);
  CHECK(four.caption == "JEST GWIAZDKA!" && four.firstObject == kVega);
  // Napis trwa, aż Słońce zejdzie o kolejne 6 stopni (ok. 16:40).
  CHECK(show(wigilia(16, 30), 0).caption == "JEST GWIAZDKA!");
  CHECK(show(wigilia(17, 0), 0).caption == "WESOLEJ WIGILII!");
  // Napis jest także przy chmurach (decyzja właściciela), choć samej gwiazdy nie widać.
  for (const char* icon : {"cloud", "part", "snow", "rain", "fog"}) {
    CHECK(show(wigilia(16, 0), 0, icon).caption == "JEST GWIAZDKA!");
    CHECK(show(wigilia(8, 0), 0, icon).caption == "WESOLEJ WIGILII!");
    CHECK(show(wigilia(17, 0), 0, icon).caption == "WESOLEJ WIGILII!");
  }
  CHECK(show(wigilia(16, 0), 0, "cloud").firstObject == -1);
  CHECK(show(warsaw(2026, 12, 23, 16, 0), 0, "cloud").caption == "WIGILIA JUTRO!");
  // Wega około 15:55, Syriusz dopiero po wschodzie wieczorem.
  CHECK(!sees(wigilia(15, 45), kVega) && sees(wigilia(16, 0), kVega));
  CHECK(!sees(wigilia(17, 0), kSirius) && sees(wigilia(21, 0), kSirius));
  // Wenus rano przed przesileniem: widoczna o świcie, znika w pełnym dniu.
  CHECK(sees(warsaw(2026, 12, 21, 7, 0), kVenus) && !sees(warsaw(2026, 12, 21, 9, 0), kVenus));
}

// Ogon iskier (37 diod za saniami) nie może zniknąć naraz z ekranu: w ostatniej klatce przelotu i w pierwszej po nim
// obraz ma być taki sam jak bez sań, a w ostatniej klatce przed ostatnim ogonem sanie lub iskry jeszcze widać.
TEST(swieta_sanie_i_iskry_zjezdzaja_za_brzeg_przed_koncem_przelotu) {
  static FrameBuffer withSleigh, withoutSleigh;
  BoardData data;
  data.weather.temp = -4;
  data.weather.icon = "sun";
  Settings settings;
  settings.latitude = kLat;
  settings.longitude = kLon;
  int checked = 0;
  for (const bool event : {false, true}) {
    const int64_t now = warsaw(2026, 12, event ? 24 : 21, 11, 30);
    const int64_t period = event ? 14000 : 24000, flight = xmasSleighFlightMs(event);
    CHECK(flight > period / 2 && flight < period);  // przelot dłuższy niż dawniej, ale przerwa zostaje
    for (int n = 0; n < 4; ++n) {                    // oba kierunki, po dwa przeloty
      const int64_t start = n * period;
      for (const int64_t offset : {flight - 1, flight, flight + 1}) {
        XmasInput in;
        in.nowMs = now;
        in.animMs = start + offset;
        in.cloudMs = in.animMs;
        in.temp = -4;
        in.sky.latitude = kLat;
        in.sleigh = XmasSleigh::kEvery;
        XmasInfo info;
        drawXmasScene(withSleigh, in, layersA(), false, &info);
        in.sleigh = XmasSleigh::kHidden;
        drawXmasScene(withoutSleigh, in, layersA(), false);
        const bool flying = info.sleighDirection != 0;
        CHECK(flying == (offset < flight));  // ostatnia klatka przelotu jeszcze leci, pierwsza po nim już nie
        if (offset == flight - 1) CHECK(info.sleighDirection == (n % 2 == 0 ? 1 : -1));
        const bool same = std::memcmp(withSleigh.data(), withoutSleigh.data(), kBytes) == 0;
        if (!same) std::printf("  sanie lub iskry jeszcze na ekranie: swieto %d, przelot %d, +%lld ms\n", event, n, static_cast<long long>(offset));
        CHECK(same);
        ++checked;
      }
    }
  }
  CHECK(checked == 24);
}

TEST(swieta_sanie_kierunek_i_swiatlo) {
  const int64_t ordinary = warsaw(2026, 12, 21, 11, 30);  // cykl 24 s
  const int64_t holiday = warsaw(2026, 12, 24, 11, 30);   // cykl 14 s
  CHECK(show(ordinary, 1000).sleighDirection == 1);
  CHECK(show(ordinary, 20000).sleighDirection == 0);  // przerwa
  CHECK(show(ordinary, 25000).sleighDirection == -1);
  CHECK(show(ordinary, 49000).sleighDirection == 1);
  CHECK(show(holiday, 1000).sleighDirection == 1 && show(holiday, 15000).sleighDirection == -1 &&
        show(holiday, 29000).sleighDirection == 1);
  struct Light {
    int day, hour, minute;
    double r, g, b;
  };
  // Przykłady z punktu 8a: dzień, zachód, noc bez Księżyca, noc przy Księżycu.
  const Light lights[] = {{24, 11, 30, 1.00, 1.00, 1.00}, {24, 15, 30, 0.80, 0.66, 0.70},
                          {9, 20, 0, 0.47, 0.51, 0.80},   {21, 21, 0, 0.68, 0.73, 0.90}};
  for (const Light& l : lights) {
    const XmasInfo info = show(warsaw(2026, 12, l.day, l.hour, l.minute), 1000);
    const bool ok = std::fabs(info.sleighLight[0] - l.r) <= 0.05 && std::fabs(info.sleighLight[1] - l.g) <= 0.05 &&
                    std::fabs(info.sleighLight[2] - l.b) <= 0.05;
    if (!ok) {
      std::printf("  swiatlo san %d.12 %d:%02d: %.2f %.2f %.2f\n", l.day, l.hour, l.minute, info.sleighLight[0],
                  info.sleighLight[1], info.sleighLight[2]);
    }
    CHECK(ok);
  }
}

TEST(swieta_pogoda_z_danych) {
  Weather w;
  w.temp = -2;
  const auto kind = [&w]() { return xmasWeather(w).kind; };
  const auto layers = [&w](double low, double mid, double high) { w.low = low, w.mid = mid, w.high = high; };
  w.icon = "sun";
  CHECK(kind() == XmasKind::kClear);
  w.icon = "part";
  CHECK(kind() == XmasKind::kBroken && xmasWeather(w).cover == 0.55);
  w.icon = "cloud";
  CHECK(kind() == XmasKind::kOvercast);
  // Warstwy mają pierwszeństwo przed ikoną; cirrusy zasłaniają mniej.
  layers(0, 0, 30);
  CHECK(kind() == XmasKind::kClear);
  layers(30, 20, 0);
  CHECK(kind() == XmasKind::kBroken && std::fabs(xmasWeather(w).cover - 0.419) < 0.001);
  layers(90, 0, 0);
  CHECK(kind() == XmasKind::kOvercast);
  w.icon = "fog";
  CHECK(kind() == XmasKind::kFog);
  w.precipitation = 0.4;
  CHECK(kind() == XmasKind::kSnow);
  w.temp = 3;
  CHECK(kind() == XmasKind::kRain);
  w.icon = "snow";
  CHECK(kind() == XmasKind::kSnow);
}

// Tablica liczy niebo po kawałku; po przeliczeniu obraz jest taki sam jak liczony od razu.
TEST(swieta_niebo_po_kawalku_daje_ten_sam_obraz) {
  static FrameBuffer partial, whole;
  BoardData data;
  data.weather.temp = 1;
  data.weather.icon = "part";
  const Settings settings;
  static RenderCache cache;
  cache.xmas = &layersB();
  invalidate(layersB());
  const int64_t start = warsaw(2026, 12, 24, 15, 0);
  renderScreen(partial, Screen::kXmas, start, 0, data, settings, &cache);
  for (int i = 1; i <= 10; ++i) {
    renderScreen(partial, Screen::kXmas, start + 10000 + i * 50, 10000 + i * 50, data, settings, &cache);
  }
  drawXmasScreen(whole, start + 10500, 10500, data, settings, layersA(), false);
  int different = 0;
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) different += partial.get(x, y) != whole.get(x, y);
  }
  CHECK(different == 0);
}
