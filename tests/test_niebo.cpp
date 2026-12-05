// Mapa, orbita ISS, czas w miastach, ocena nieba i Voyager.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "assets/maps_gen.h"
#include "astro.h"
#include "civil_time.h"
#include "data_model.h"
#include "map_projection.h"
#include "render.h"
#include "screens/map_screen.h"
#include "screens/sky_screen.h"
#include "screens/solar_screen.h"
#include "sgp4.h"
#include "sky_rating.h"
#include "testing.h"
#include "world_time.h"

using namespace tablica;

namespace {

bool sameFrames(const FrameBuffer& a, const FrameBuffer& b) {
  for (int i = 0; i < kWidth * kHeight; ++i) {
    if (a.data()[i] != b.data()[i]) return false;
  }
  return true;
}

bool positionNear(const Sgp4& orbit, double minutes, double x, double y, double z, double toleranceKm) {
  double r[3] = {0, 0, 0};
  if (!orbit.positionTeme(minutes, r)) return false;
  const double error = std::sqrt((r[0] - x) * (r[0] - x) + (r[1] - y) * (r[1] - y) + (r[2] - z) * (r[2] - z));
  if (error > toleranceKm) std::printf("  minuta %.0f: blad %.4f km\n", minutes, error);
  return error <= toleranceKm;
}

}  // namespace

// Przykład weryfikacyjny z Vallado i in. (2006), satelita 00005, stałe WGS-72.
TEST(sgp4_zgodny_z_przykladem_vallado) {
  Sgp4 orbit;
  CHECK(orbit.init("1 00005U 58002B   00179.78495062  .00000023  00000-0  28098-4 0  4753",
                   "2 00005  34.2682 348.7242 1859667 331.7664  19.3264 10.82419157413667"));
  CHECK(positionNear(orbit, 0, 7022.46529266, -1400.08296755, 0.03995155, 0.001));
  CHECK(positionNear(orbit, 360, -7154.03120202, -3783.17682504, -3536.19412294, 0.001));
}

// Przykład ze Spacetrack Report #3 (satelita 88888, niska orbita z silnym oporem). Wartości z raportu
// liczono w pojedynczej precyzji i innymi stałymi pomocniczymi, stąd tolerancja 1 km.
TEST(sgp4_zgodny_z_raportem_spacetrack) {
  Sgp4 orbit;
  CHECK(orbit.init("1 88888U          80275.98708465  .00073094  13844-3  66816-4 0    87",
                   "2 88888  72.8435 115.9689 0086731  52.6988 110.5714 16.05824518  1058"));
  CHECK(positionNear(orbit, 0, 2328.97048951, -5995.22076416, 1719.97067261, 1.0));
  CHECK(positionNear(orbit, 360, 2456.10705566, -6071.93853760, 1222.89727783, 1.0));
  CHECK(positionNear(orbit, 1440, 2742.55133057, -6079.67144775, -326.38095856, 1.0));
}

TEST(sgp4_odrzuca_uszkodzone_linie) {
  const std::string one = "1 00005U 58002B   00179.78495062  .00000023  00000-0  28098-4 0  4753";
  const std::string two = "2 00005  34.2682 348.7242 1859667 331.7664  19.3264 10.82419157413667";
  Sgp4 orbit;
  CHECK(!orbit.init("", ""));
  CHECK(!orbit.init(one.substr(0, 50), two));
  CHECK(!orbit.init(two, one));
  std::string changed = two;
  changed[12] = '9';  // zła suma kontrolna
  CHECK(!orbit.init(one, changed));
  double lat = 0, lon = 0;
  CHECK(!orbit.valid() && !orbit.subpoint(0, lat, lon));
}

TEST(iss_z_przykladowej_orbity) {
  BoardData data;
  CHECK(parseBoardData(
            R"({"wersja":2,"stopy":[],"iss_tle":[)"
            R"("1 25544U 98067A   26333.00000000  .00000000  00000-0  00000-0 0  9997",)"
            R"("2 25544  51.6400 107.8958 0000000   0.0000   0.0000 15.50053821000006"]})",
            data) == ParseStatus::kOk);
  CHECK(data.iss.valid());
  CHECK(data.iss.epochMs() == utcMsFromCivil(2026, 11, 29));
  double lat = 90, lon = 0;
  CHECK(data.iss.subpoint(data.iss.epochMs(), lat, lon));
  // Start nad równikiem w okolicy 40 stopni długości wschodniej, jak w makiecie.
  CHECK(std::fabs(lat) < 0.5 && std::fabs(lon - 40) < 0.5);
  double highest = 0;
  for (int m = 0; m < 200; ++m) {
    CHECK(data.iss.subpoint(data.iss.epochMs() + m * kMinuteMs, lat, lon));
    highest = std::fmax(highest, std::fabs(lat));
    CHECK(lon >= -180 && lon <= 180);
  }
  CHECK(highest > 51.4 && highest < 52.1);

  // Stacja jest widoczna od pierwszej klatki; orbita starsza niż 3 dni znika.
  static FrameBuffer with, without;
  const Settings settings;
  const int64_t soon = data.iss.epochMs() + 2 * kDayMs, late = data.iss.epochMs() + 4 * kDayMs;
  renderScreen(with, Screen::kMap, soon, 0, data, settings);
  drawMapScreen(without, soon, 0, nullptr);
  CHECK(!sameFrames(with, without));
  renderScreen(with, Screen::kMap, late, 0, data, settings);
  without.clear();
  drawMapScreen(without, late, 0, nullptr);
  CHECK(sameFrames(with, without));
}

// Makieta źle rysowała noc w środku kolumny (docs/07, M1). Rdzeń liczy każdą diodę osobno.
TEST(noc_na_mapie_wokol_rownonocy) {
  CHECK(daylightAt(64, 32, 0, 0) == Daylight::kDay);
  CHECK(daylightAt(0, 32, 0, 0) == Daylight::kNight);
  CHECK(daylightAt(127, 32, 0, 0) == Daylight::kNight);
  // Przy równonocy i Słońcu nad 0 st. kolumna po nocnej stronie ma noc w środku, nie przy biegunach.
  CHECK(daylightAt(0, 0, 0.5, 0) != Daylight::kDay);
  int night = 0, twilight = 0;
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      night += daylightAt(x, y, -0.4, 0) == Daylight::kNight ? 1 : 0;
      twilight += daylightAt(x, y, -0.4, 0) == Daylight::kTwilight ? 1 : 0;
    }
  }
  CHECK(night > 3200 && night < 4096 && twilight > 200);
}

// Regresja (5.12.2026, decyzja właściciela): znacznik Słońca i linia nocy na mapie liczone z sunPosition, z równaniem czasu.
// Dawny wzór (deklinacja z cosinusa, długość ze średniego Słońca) mylił się do 4,11 st. (1,46 diody) na długości.
// Referencja: JPL Horizons (API publiczne), Słońce (COMMAND=10), obserwator w środku Ziemi (500@399), pozorne
// R.A. i Dec (QUANTITIES=2) o 12:00 UTC 15. dnia każdego miesiąca 2027. Długość podsłoneczna = R.A. minus GMST,
// GMST z IAU 1982 (280,46061837 + 360,98564736629 d + 0,000387933 T^2 - T^3/38710000), liczone poza kodem rdzenia.
// Wartości pobrane i przeliczone 5.12.2026.
TEST(mapa_slonce_zgodne_z_horizons_z_rownaniem_czasu) {
  struct Ref {
    int month;
    double lonDeg, decDeg;
  };
  static const Ref refs[12] = {{1, 2.3335, -21.11164},  {2, 3.5291, -12.65769},  {3, 2.2460, -2.11484},
                               {4, 0.0272, 9.78804},    {5, -0.9055, 18.88141},  {6, 0.1214, 23.30945},
                               {7, 1.5019, 21.50958},   {8, 1.1401, 14.02653},   {9, -1.1745, 3.00211},
                               {10, -3.5417, -8.53478}, {11, -3.8627, -18.49224}, {12, -1.2485, -23.26584}};
  static FrameBuffer frame;
  double worstLon = 0, worstLat = 0;
  for (const Ref& r : refs) {
    const int64_t t = utcMsFromCivil(2027, r.month, 15, 12);
    const SubsolarPoint p = subsolarPoint(t);
    worstLon = std::fmax(worstLon, std::fabs(p.lonDeg - r.lonDeg));
    worstLat = std::fmax(worstLat, std::fabs(p.latDeg - r.decDeg));
    CHECK(std::fabs(p.lonDeg - r.lonDeg) < 0.1);
    CHECK(std::fabs(p.latDeg - r.decDeg) < 0.1);
    // Na ekranie: kwadrat 3x3 złoty w diodzie, w której leży punkt z referencji (jedyna możliwa różnica to sąsiednia dioda).
    drawMapScreen(frame, t, 0, nullptr);
    const MapPoint m = projectToMap(r.lonDeg, r.decDeg);
    const int cx = static_cast<int>(std::floor(m.x)), cy = static_cast<int>(std::floor(m.y));
    int gold = 0;
    for (int dy = -1; dy <= 1; ++dy)
      for (int dx = -1; dx <= 1; ++dx) gold += frame.get(cx + dx, cy + dy) == color::kGold ? 1 : 0;
    CHECK(gold >= 4);
  }
  std::printf("  slonce na mapie, najgorszy blad wzgledem Horizons: dlugosc %.4f st., szerokosc %.4f st.\n", worstLon,
              worstLat);
}

TEST(mapa_bez_animacji_startowej) {
  static FrameBuffer a, b;
  const int64_t now = fromWarsaw(2026, 12, 1, 12, 0);
  // Pierwsza klatka pokazuje bieżącą chwilę. Pary miast i miganie powtarzają się co 90 s (9 par po 10 s),
  // więc te same fazy kilka sekund i kilka minut później muszą dać identyczny obraz.
  for (int ms = 0; ms < 4000; ms += 100) {
    a.clear(), b.clear();
    drawMapScreen(a, now, ms, nullptr);
    drawMapScreen(b, now, ms + 270000, nullptr);
    if (!CHECK(sameFrames(a, b))) break;
  }
  // Poza dwiema kropkami miast pierwsza sekunda niczego nie zmienia.
  a.clear(), b.clear();
  drawMapScreen(a, now, 0, nullptr);
  drawMapScreen(b, now, 999, nullptr);
  int different = 0;
  for (int y = 0; y < 29; ++y) {
    for (int x = 0; x < kWidth; ++x) different += a.get(x, y) != b.get(x, y) ? 1 : 0;
  }
  CHECK(different <= 2);
}

TEST(miasta_na_mapie) {
  static FrameBuffer a, b;
  const int64_t now = fromWarsaw(2026, 12, 1, 12, 0);
  // Co 10 s inna para miast, co 500 ms druga faza migania.
  a.clear(), b.clear();
  drawMapScreen(a, now, 8000, nullptr);
  drawMapScreen(b, now, 12000, nullptr);
  CHECK(!sameFrames(a, b));
  drawMapScreen(b, now, 8500, nullptr);
  CHECK(!sameFrames(a, b));
  drawMapScreen(b, now, 9000, nullptr);
  CHECK(sameFrames(a, b));
}

TEST(czas_w_miastach_zgodny_z_baza_stref) {
  std::ifstream in(testing::vectorsDir() + "/miasta.tsv", std::ios::binary);
  CHECK(in.good());
  std::string line;
  int compared = 0;
  while (std::getline(in, line)) {
    std::istringstream s(line);
    int city = 0, offset = 0;
    long long utc = 0;
    s >> city >> utc >> offset;
    if (!CHECK(city >= 0 && city < kCityCount)) break;
    const int got = utcOffsetMinutes(kCities[city].zone, utc);
    if (testing::check(got == offset, (std::string(kCities[city].name) + " " + line).c_str(), __FILE__, __LINE__)) {
      ++compared;
    }
  }
  std::printf("      %d chwil w miastach zgodnych\n", compared);
  CHECK(compared > 30000);
}

TEST(wieczor_do_ktorego_nalezy_chwila) {
  const int64_t evening = fromWarsaw(2026, 11, 29, 18, 0);
  CHECK(eveningOf(fromWarsaw(2026, 11, 29, 22, 0)) == evening);
  CHECK(eveningOf(fromWarsaw(2026, 11, 30, 2, 0)) == evening);
  CHECK(eveningOf(fromWarsaw(2026, 11, 30, 11, 59)) == evening);
  CHECK(eveningOf(fromWarsaw(2026, 11, 30, 12, 0)) == fromWarsaw(2026, 11, 30, 18, 0));
  CHECK(eveningOf(fromWarsaw(2027, 1, 1, 3, 0)) == fromWarsaw(2026, 12, 31, 18, 0));
}

TEST(prognoza_tylko_dla_wlasciwej_nocy) {
  const int64_t evening = fromWarsaw(2026, 12, 1, 18, 0);
  Weather weather;
  NightPoint a, b;
  a.timeMs = evening, a.temp = 0, a.dew = -4, a.low = 0;
  b = a, b.timeMs = evening + 60 * kMinuteMs, b.temp = -2, b.low = 50;
  weather.night = {a, b};
  NightPoint out;
  CHECK(forecastAt(weather, evening, evening + 30 * kMinuteMs, out));
  CHECK(out.temp == -1 && out.low == 25);
  CHECK(std::fabs(out.humidity - relativeHumidity(-1, -4)) < 1.0);
  // Przed pierwszym i po ostatnim punkcie tej nocy: wartość skrajna.
  CHECK(forecastAt(weather, evening, evening - 5 * 60 * kMinuteMs, out) && out.temp == 0);
  CHECK(forecastAt(weather, evening, evening + 9 * 60 * kMinuteMs, out) && out.temp == -2);
  CHECK(!forecastAt(weather, evening + kDayMs, evening + kDayMs, out));
  CHECK(!forecastAt(Weather{}, evening, evening, out));
}

TEST(ocena_nieba_wedlug_tabeli) {
  NightPoint w;
  w.temp = 0, w.dew = -8, w.wind = 2, w.gust = 4, w.jetWind = 20, w.aerosols = 0.05;
  SkyRating r = rateSky(w);
  CHECK(r.cloudScore == 5 && r.transparency == 5 && r.seeing == 5 && std::fabs(r.points - 10) < 1e-9 && !r.fog);
  w.high = 80;  // cirrusy: przeszkadzają, ale najmniej
  r = rateSky(w);
  CHECK(std::fabs(r.effectiveClouds - 0.36) < 1e-9 && r.cloudScore == 3 && r.transparency == 4);
  w.high = 0, w.jetWind = 46, w.gust = 11, w.wind = 7;
  CHECK(rateSky(w).seeing == 1);
  w.jetWind = 20, w.gust = 0, w.wind = 0, w.dew = -1, w.humidity = 95;
  r = rateSky(w);
  CHECK(r.fog && r.points <= 2);
  w.dew = -8, w.humidity = 50, w.low = 90;
  CHECK(rateSky(w).points <= 2);
}

TEST(voyager_z_danych_albo_z_modelu) {
  const int64_t now = utcMsFromCivil(2026, 11, 29, 21);
  // docs/07, M9: model z makiety daje w tej chwili 25 925 046 617 km.
  CHECK(std::fabs(voyagerModelKm(now) - 25925046617.0) < 2);
  BoardData data;
  CHECK(voyagerDistanceKm(data, now) == voyagerModelKm(now));
  data.voyager = {now, 25923436584.0, 20.71};
  CHECK(voyagerDistanceKm(data, now) == 25923436584.0);
  CHECK(std::fabs(voyagerDistanceKm(data, now + 3600000) - (25923436584.0 + 20.71 * 3600)) < 1e-3);
  CHECK(voyagerDistanceKm(data, now + 8 * kDayMs) == voyagerModelKm(now + 8 * kDayMs));
  // Licznik zmienia się co sekundę, nie częściej.
  static FrameBuffer a, b;
  const Settings settings;
  drawSolarScreen(a, now, data, settings);
  drawSolarScreen(b, now + 999, data, settings);
  CHECK(sameFrames(a, b));
  b.clear();
  drawSolarScreen(b, now + 1000, data, settings);
  CHECK(!sameFrames(a, b));
}

TEST(niebo_bez_prognozy_nie_zmysla) {
  static FrameBuffer frame;
  const BoardData none;
  renderScreen(frame, Screen::kSky, fromWarsaw(2026, 12, 1, 22, 10), 0, none, Settings{});
  // Bez prognozy nie ma temperatury w prawym górnym rogu ani zielonych ocen w prawej kolumnie.
  for (int y = 0; y < 44; ++y) {
    for (int x = 37; x < kWidth; ++x) {
      const Rgb c = frame.get(x, y);
      if (!CHECK(c != color::kGreen && c != color::kRed)) return;
    }
  }
}

// Noc na mapie (zadanie 7): ocean prawie czarny, światła miast ciepłe i jasne, zmierzch płynny (bez skoków).
TEST(mapa_noc_ocean_czarny_swiatla_cieple_zmierzch_plynny) {
  static FrameBuffer frame;
  const int64_t night = utcMsFromCivil(2027, 1, 15);  // Słońce nad 180 st., noc w Europie
  drawMapScreen(frame, night, 0, nullptr);
  const MapPoint ocean = projectToMap(-30, 0), paris = projectToMap(2.35, 48.85);
  const Rgb o = frame.get(static_cast<int>(ocean.x), static_cast<int>(ocean.y));
  const Rgb p = frame.get(static_cast<int>(paris.x), static_cast<int>(paris.y));
  CHECK(o.r < 6 && o.g < 8 && o.b < 14);
  CHECK(p.r > 100 && p.r > p.g && p.g > p.b);  // słabsze światła (5.12.2026): poziom 2 ma r 128
  // Kolejne diody oceanu w jednym wierszu: jasność zmienia się stopniowo od dnia do nocy.
  const int y = 40;
  int maxJump = 0;
  for (int x = 1; x < kWidth; ++x) {
    const bool sea = gen::kMapClass[gen::kDayMaps[0][y * kWidth + x]] == gen::kClassOcean &&
                     gen::kMapClass[gen::kDayMaps[0][y * kWidth + x - 1]] == gen::kClassOcean;
    if (!sea) continue;
    const Rgb a = frame.get(x - 1, y), b = frame.get(x, y);
    maxJump = std::max(maxJump, std::abs(a.r + a.g + a.b - b.r - b.g - b.b));
  }
  CHECK(maxJump < 100);
}
