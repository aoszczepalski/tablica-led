// Model ruchu lotniczego F8: nagranie z 1.12 przeciw tests/f8/oczekiwane.json (liczonemu z makiety),
// filtry i reguły z punktu 5 docs/F8_warszawa.md, czytanie odpowiedzi serwerów.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>

#include "f8_data.h"
#include "json_reader.h"
#include "screens/f8_screen.h"
#include "testing.h"

using namespace tablica;

namespace {

std::string readText(const char* path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

using Spans = std::map<std::string, std::pair<double, double>>;

void extend(Spans& spans, const std::string& key, double t) {
  const auto found = spans.find(key);
  if (found == spans.end()) spans[key] = {t, t};
  else found->second.second = t;
}

Spans expectedSpans(const std::string& text, std::string_view section) {
  Spans spans;
  JsonReader r(text);
  r.object([&](std::string_view key) {
    if (key != section) return;
    r.object([&](std::string_view name) {
      const std::string kept(name);
      double values[2] = {-1, -1};
      int n = 0;
      r.array([&]() {
        if (n < 2) r.number(values[n]);
        ++n;
      });
      spans[kept] = {values[0], values[1]};
    });
  });
  return spans;
}

void compare(const Spans& expected, const Spans& got, const char* what) {
  CHECK(expected.size() == got.size());
  for (const auto& [key, span] : expected) {
    const auto found = got.find(key);
    const bool same = found != got.end() && found->second == span;
    if (!same) {
      std::printf("  %s %s: oczekiwane %.1f-%.1f, jest %.1f-%.1f\n", what, key.c_str(), span.first, span.second,
                  found == got.end() ? -1 : found->second.first, found == got.end() ? -1 : found->second.second);
    }
    CHECK(same);
  }
  for (const auto& [key, span] : got) {
    if (expected.find(key) == expected.end()) {
      std::printf("  %s %s: nadmiarowe %.1f-%.1f\n", what, key.c_str(), span.first, span.second);
    }
  }
}

// Samolot do testów: nad lotniskiem, leci na północ.
F8Aircraft plane(const char* id, const char* callsign = "") {
  F8Aircraft a;
  std::strncpy(a.id, id, kF8IdSize - 1);
  std::strncpy(a.callsign, callsign, kF8CallSize - 1);
  a.latitude = 52.19;
  a.longitude = 20.97;
  a.altitude = 1200;
  a.speed = 150;
  a.track = 0;
  a.verticalRate = 1500;
  a.positionAge = 0;
  return a;
}

F8Traffic& traffic() {
  static F8Traffic t;
  f8Clear(t);
  return t;
}

F8View& view() {
  static F8View v;
  return v;
}

F8Snapshot& snapshot(int64_t receivedMs) {
  static F8Snapshot s;
  s = F8Snapshot();
  s.receivedMs = receivedMs;
  return s;
}

void put(F8Snapshot& s, const F8Aircraft& a) { s.aircraft[s.count++] = a; }

bool visible(const F8Aircraft& a) {
  F8Traffic& t = traffic();
  F8Snapshot& s = snapshot(1000000);
  put(s, a);
  f8Add(t, s);
  f8Evaluate(t, 1000000, nullptr, nullptr, view());
  return view().count == 1;
}

}  // namespace

TEST(f8_nagranie_daje_oczekiwane_wyniki) {
  static F8Recording recording;
  static F8RouteList routes;
  CHECK(parseF8Recording(readText("tests/f8/nagranie_2026-12-01_1415.json"), recording));
  CHECK(parseF8Routes(readText("tests/f8/trasy_mock.json"), routes));
  CHECK(recording.readings.size() == 80 && recording.stepMs == 10000 && routes.entries.size() == 5);
  const std::string expected = readText("tests/f8/oczekiwane.json");
  static F8Playback playback;
  playback.start(&recording);
  Spans kinds, labels;
  for (int k = 0; k < 800; ++k) {
    const double t = k + 0.5;
    int64_t clock = 0;
    playback.view(k * 1000 + 500, routes, view(), clock);
    CHECK(clock == recording.startMs + k * 1000 + 500);
    for (int i = 0; i < view().count; ++i) {
      const F8Plane& p = view().planes[i];
      extend(kinds, std::string(p.name) + "|" + f8KindName(p.kind), t);
    }
    for (int i = 0; i < view().labelCount; ++i) {
      const F8Label& l = view().labels[i];
      if (f8LabelBrightness(l.age) < 0.08) continue;
      extend(labels, std::string(l.callsign) + "|" + l.city + "|" + (l.departure ? "odlot" : "przylot"), t);
    }
  }
  compare(expectedSpans(expected, "typy"), kinds, "rodzaj");
  compare(expectedSpans(expected, "napisy"), labels, "napis");
  // Awionetki znad Bielan nigdy nie są pokazane jako odlot ani przylot.
  for (const char* light : {"SPCFA", "SPGBR", "SPACS", "SPKOG", "SEEOT"}) {
    CHECK(kinds.count(std::string(light) + "|odlot") == 0 && kinds.count(std::string(light) + "|przylot") == 0);
  }
  std::printf("      nagranie: %d rodzajow i %d napisow zgodnych z oczekiwane.json\n", static_cast<int>(kinds.size()),
              static_cast<int>(labels.size()));
  // Po zapętleniu model zaczyna od nowa i daje to samo.
  int64_t clock = 0;
  playback.view(800000 + 55000, routes, view(), clock);
  CHECK(view().labelCount == 1 && std::strcmp(view().labels[0].callsign, "DLH7KJ") == 0 && view().labels[0].city[0] == 0);
}

TEST(f8_filtry_rzetelnosci) {
  CHECK(visible(plane("a00001")));
  F8Aircraft a = plane("a00001");
  a.vehicle = true;
  CHECK(!visible(a));
  a = plane("a00001");
  a.ground = true, a.altitude = -1, a.speed = 3;
  CHECK(!visible(a));
  a.speed = 4;
  CHECK(visible(a));
  a = plane("a00001");
  a.speed = NAN;
  CHECK(!visible(a));
  a = plane("a00001");
  a.altitude = NAN;
  CHECK(!visible(a));
  a = plane("a00001");
  a.speed = 601;
  CHECK(!visible(a));
  a = plane("a00001");
  a.positionAge = 31;
  CHECK(!visible(a));
  a.positionAge = 30;
  CHECK(visible(a));
}

TEST(f8_skok_pozycji_i_gasniecie) {
  F8Traffic& t = traffic();
  F8Aircraft a = plane("a00001");
  F8Snapshot& first = snapshot(1000000);
  put(first, a);
  f8Add(t, first);
  // Po 10 s przy 150 węzłach samolot powinien być ok. 0,77 km dalej na północ.
  F8Snapshot& second = snapshot(1010000);
  a.latitude += 0.0069;
  put(second, a);
  f8Add(t, second);
  f8Evaluate(t, 1010000, nullptr, nullptr, view());
  CHECK(view().count == 1 && view().planes[0].trailCount == 1);
  F8Snapshot& third = snapshot(1020000);
  a.latitude += 0.05;  // ponad 3 km od przewidzianego miejsca
  put(third, a);
  f8Add(t, third);
  f8Evaluate(t, 1020000, nullptr, nullptr, view());
  CHECK(view().count == 0);

  // Ruch po kursie najwyżej przez 20 s, potem 10 s gaśnięcia.
  F8Traffic& fresh = traffic();
  F8Snapshot& only = snapshot(2000000);
  put(only, plane("a00002"));
  f8Add(fresh, only);
  f8Evaluate(fresh, 2000000, nullptr, nullptr, view());
  const double y0 = view().planes[0].y;
  f8Evaluate(fresh, 2020000, nullptr, nullptr, view());
  const double y20 = view().planes[0].y;
  CHECK(y20 < y0 && view().planes[0].strength == 1);
  f8Evaluate(fresh, 2025000, nullptr, nullptr, view());
  CHECK(view().count == 1 && view().planes[0].y == y20 && std::fabs(view().planes[0].strength - 0.5) < 1e-9);
  f8Evaluate(fresh, 2031000, nullptr, nullptr, view());
  CHECK(view().count == 0);
}

TEST(f8_plynny_ruch_do_nowej_pozycji) {
  F8Traffic& t = traffic();
  F8Aircraft a = plane("a00003");
  F8Snapshot& first = snapshot(1000000);
  put(first, a);
  f8Add(t, first);
  // Nowy odczyt 10 s pozniej: samolot jest o ok. 0,3 km (kilka diod) dalej na wschod niz wynikalo z kursu.
  a.longitude += 0.0045;
  F8Snapshot& second = snapshot(1010000);
  put(second, a);
  f8Add(t, second);

  // Surowa pozycja nowego odczytu (po 1,5 s i pozniej) oraz miejsce wedlug poprzedniego odczytu (w chwili odbioru).
  f8Evaluate(t, 1010000 + 1500, nullptr, nullptr, view());
  const double newX = view().planes[0].x, newY = view().planes[0].y;
  f8Evaluate(t, 1010000, nullptr, nullptr, view());
  const double oldX = view().planes[0].x, oldY = view().planes[0].y;
  CHECK(std::fabs(newX - oldX) > 0.5);  // skok bylby widoczny

  // Po drodze samolot przesuwa sie ciagle: srodek okna to srodek drogi (ruch po kursie dodaje te sama poprawke).
  f8Evaluate(t, 1010000 + 750, nullptr, nullptr, view());
  const double midX = view().planes[0].x;
  CHECK(midX > std::fmin(oldX, newX) && midX < std::fmax(oldX, newX));
  double previous = oldX;
  for (int ms = 100; ms <= 1500; ms += 100) {
    f8Evaluate(t, 1010000 + ms, nullptr, nullptr, view());
    const double x = view().planes[0].x;
    CHECK(std::fabs(x - previous) < std::fabs(newX - oldX) / 5);  // zadnego skoku w srodku okna
    previous = x;
  }

  // Po oknie pozycja jest dokladnie taka jak bez wygladzania; rodzaj, napis i gasniecie sie nie zmieniaja.
  f8Evaluate(t, 1010000 + 1500, nullptr, nullptr, view());
  CHECK(view().planes[0].x == newX && view().planes[0].y == newY && view().planes[0].strength == 1);
  f8Evaluate(t, 1010000 + 5000, nullptr, nullptr, view());
  CHECK(view().count == 1 && view().planes[0].trailCount == 1);
  (void)oldY;

  // Nowy samolot (bez poprzedniego odczytu) pojawia sie od razu na swoim miejscu.
  F8Aircraft b = plane("a00004");
  b.longitude += 0.01;
  F8Snapshot& third = snapshot(1020000);
  put(third, b);
  f8Add(t, third);
  F8Traffic& solo = traffic();
  F8Snapshot& only = snapshot(1020000);
  put(only, b);
  f8Add(solo, only);
  f8Evaluate(solo, 1020000, nullptr, nullptr, view());
  const double soloX = view().planes[0].x;
  f8Evaluate(t, 1020000, nullptr, nullptr, view());
  CHECK(view().count == 1 && view().planes[0].x == soloX);
}

TEST(f8_miasto_tylko_po_regule_epwa) {
  static F8RouteList routes;
  CHECK(parseF8Routes(R"({"trasy":{"AAA1":["EPWA","EPKK"],"AAA2":["XTAC","XTAD"],"AAA3":["EPKK","EPWA"]},
                         "miasta":{"XTAC":"Fikcyjno","XTAD":"Zmysliny"}})",
                      routes));
  const auto city = [](const char* callsign) {
    F8Traffic& t = traffic();
    F8Snapshot& s = snapshot(1000000);
    put(s, plane("a00001", callsign));
    f8Add(t, s);
    f8Evaluate(t, 1003000, &F8RouteList::lookup, &routes, view());
    return view().labelCount == 1 ? std::string(view().labels[0].city) : std::string("-");
  };
  CHECK(city("AAA1") == "KRAKOW");  // odlot z Warszawy: pokazujemy cel
  CHECK(city("AAA2").empty());      // trasa bez EPWA: sam znak
  CHECK(city("AAA3").empty());      // EPWA po złej stronie przy odlocie
  CHECK(city("AAA4").empty());      // brak trasy
}

TEST(f8_nazwy_miast) {
  char name[kF8CitySize];
  const auto of = [&name](const char* code, const char* town) {
    f8CityName(code, town, name);
    return std::string(name);
  };
  CHECK(of("EPKK", "Balice") == "KRAKOW");  // słownik ma pierwszeństwo
  CHECK(of("EGLL", "") == "LONDYN");
  CHECK(of("XTAA", "Zielona G\xC3\xB3ra") == "ZIELONA GORA");
  CHECK(of("XTAA", "\xC5\x81\xC3\xB3""d\xC5\xBA") == "LODZ");
  CHECK(of("XTAA", "S\xC3\xA3o Paulo-Guarulhos") == "SAO PAULO-GUAR");
  CHECK(of("XTAA", "Abcdefghijklmnopq") == "ABCDEFGHIJKLMN");
  CHECK(of("XTAA", "\xE6\x9D\xB1\xE4\xBA\xAC").empty() && of("XTAA", nullptr).empty());
}

TEST(f8_limity_napisow_i_samolotow) {
  F8Traffic& t = traffic();
  F8Snapshot& s = snapshot(1000000);
  for (int i = 0; i < kF8MaxAircraft; ++i) put(s, plane(("b" + std::to_string(10000 + i)).c_str()));
  f8Add(t, s);
  f8Evaluate(t, 1001000, nullptr, nullptr, view());
  CHECK(view().count == kF8MaxAircraft && view().labelCount == kF8MaxLabels);
  int highlighted = 0;
  for (int i = 0; i < view().count; ++i) highlighted += view().planes[i].labelled;
  CHECK(highlighted == kF8MaxLabels);
  // Po 12 s od oderwania napisy gasną.
  f8Evaluate(t, 1012500, nullptr, nullptr, view());
  CHECK(view().labelCount == 0);
}

TEST(f8_odpowiedz_adsb_v3) {
  static F8Snapshot s;
  const std::string reply =
      R"({"ac":[{"hex":"48ad0c","flight":"LOT4KK  ","type":"adsb_icao","category":"A3","lat":52.17,"lon":20.96,)"
      R"("alt_baro":"ground","gs":12.5,"calc_track":80,"geom_rate":-64,"seen_pos":0.4,"dst":1.2,"rssi":-3.1},)"
      R"({"hex":"~2a0001","type":"adsb_icao_nt","category":"C2","lat":52.16,"lon":20.97,"dst":0.3},)"
      R"({"hex":"4891ff","alt_baro":3200,"gs":210,"track":300,"baro_rate":-700,"lat":52.2,"lon":21.1,"dst":5},)"
      R"({"hex":"bez_pozycji","alt_baro":1000}],"msg":"No error","now":1796130925737,"total":3})";
  CHECK(parseF8Reply(reply, 5000, s));
  CHECK(s.count == 3 && s.receivedMs == 5000);
  const F8Aircraft& a = s.aircraft[0];
  CHECK(std::strcmp(a.callsign, "LOT4KK") == 0 && a.ground && a.altitude == -1 && a.track == 80 &&
        a.verticalRate == -64 && !a.vehicle);
  CHECK(s.aircraft[1].vehicle && s.aircraft[1].callsign[0] == 0);
  CHECK(s.aircraft[2].altitude == 3200 && !s.aircraft[2].ground && std::isnan(s.aircraft[2].positionAge));
  // Ponad 64 samoloty: zostają najbliższe.
  std::string many = R"({"ac":[)";
  for (int i = 0; i < 80; ++i) {
    if (i > 0) many += ",";
    many += R"({"hex":"c)" + std::to_string(10000 + i) + R"(","lat":52.2,"lon":21,"dst":)" + std::to_string(80 - i) + "}";
  }
  many += "]}";
  CHECK(parseF8Reply(many, 0, s) && s.count == kF8MaxAircraft);
  int far = 0;
  for (int i = 0; i < s.count; ++i) far += std::atoi(s.aircraft[i].id + 1) - 10000 < 16;
  CHECK(far == 0);
  CHECK(!parseF8Reply("<html>blad</html>", 0, s) && !parseF8Reply(R"({"msg":"x"})", 0, s));
  CHECK(!parseF8Reply(reply.substr(0, reply.size() / 2), 0, s));
}

TEST(f8_odpowiedz_adsbdb) {
  F8Route route;
  CHECK(parseF8RouteReply(R"({"response":{"flightroute":{"callsign":"XXX1",)"
                          R"("origin":{"icao_code":"XTAA","municipality":"Testowo Dolne"},)"
                          R"("destination":{"icao_code":"EPWA","municipality":"Warsaw"}}}})",
                          route));
  CHECK(std::strcmp(route.origin, "XTAA") == 0 && std::strcmp(route.originCity, "TESTOWO DOLNE") == 0 &&
        std::strcmp(route.destination, "EPWA") == 0);
  CHECK(!parseF8RouteReply(R"({"response":"unknown callsign"})", route));
  CHECK(!parseF8RouteReply("", route));
}

TEST(f8_szara_kropka_braku_danych) {
  static FrameBuffer frame;
  static F8Layers* const layers = createF8Layers(nullptr);
  const auto dot = [](const F8View* traffic, int64_t clockMs, int64_t animMs) {
    F8Scene scene;
    scene.clockMs = clockMs;
    scene.animMs = animMs;
    scene.traffic = traffic;
    drawF8(frame, scene, *layers);
    const Rgb c = frame.data()[61 * kWidth + 1];
    return c.r == color::kGray.r && c.g == color::kGray.g && c.b == color::kGray.b;
  };
  F8Traffic& t = traffic();
  // Przed pierwszym odczytem liczy się czas od wejścia na ekran.
  f8Evaluate(t, 1000000, nullptr, nullptr, view());
  CHECK(view().lastDataMs == -1);
  CHECK(!dot(&view(), 1000000, kF8NoDataMs) && dot(&view(), 1000000, kF8NoDataMs + 1));
  CHECK(!dot(nullptr, 1000000, 600000));  // samo miasto: bez kropki
  // Udany odczyt bez samolotów to też dane: kropka dopiero 30 s po nim.
  f8Add(t, snapshot(1000000));
  f8Evaluate(t, 1000000 + kF8NoDataMs, nullptr, nullptr, view());
  CHECK(view().lastDataMs == 1000000 && !dot(&view(), 1000000 + kF8NoDataMs, 600000));
  CHECK(dot(&view(), 1000001 + kF8NoDataMs, 600000));
}

TEST(f8_nieudane_odczyty_w_nagraniu) {
  static F8Recording recording;
  static F8RouteList routes;
  static F8Playback playback;
  CHECK(parseF8Recording(R"({"t0":1000000,"krok_s":10,"ac":{},"s":[[],null,null,null,null,[]]})", recording));
  CHECK(recording.readings.size() == 6 && recording.missed.size() == 6);
  CHECK(!recording.missed[0] && recording.missed[1] && recording.missed[4] && !recording.missed[5]);
  playback.start(&recording);
  int64_t clock = 0;
  playback.view(45000, routes, view(), clock);
  CHECK(view().lastDataMs == 1000000 && clock - view().lastDataMs > kF8NoDataMs);
  playback.view(50000, routes, view(), clock);
  CHECK(view().lastDataMs == 1050000);
}

