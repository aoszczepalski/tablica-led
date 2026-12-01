// Przeniesione z renderVals() makiety F8_Warszawa.dc.html: te same wzory i kolejność rysowania.
// Dane mapy, palety i słownik: core/assets/f8_gen (tools/zasoby/f8.js).
#include "f8_screen.h"

#include <cmath>
#include <cstring>
#include <new>
#include <string>

#include "../assets/f8_gen.h"
#include "../astro.h"
#include "../civil_time.h"
#include "../f8_traffic.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../symbols.h"
#include "../text.h"

namespace tablica {

struct F8Layers {
  Rgb base[kWidth * kHeight];  // teren i światła: zależą tylko od pory
  int part = -1;
  double wavePhase[kWidth * kHeight];  // faza odblasków, tylko dla rzeki
};

namespace {

constexpr double kMapLat = 52.215, kMapLon = 21.025;
constexpr double kPerLon = 284.2, kPerLat = 460.7;  // diod na stopień
constexpr double kWarsawLat = 52.23, kWarsawLon = 21.01;

enum Terrain { kBuildings = 1, kRiver = 2, kStreet = 3, kBridge = 4, kRunway = 5, kGreen = 6, kAirfield = 7,
               kSuburbs = 8, kFields = 9, kRails = 10 };

int jsRound(double v) { return static_cast<int>(std::floor(v + 0.5)); }

Rgb mix(Rgb a, Rgb b, double t) {
  const double k = t < 0 ? 0 : t > 1 ? 1 : t;
  const auto channel = [k](int x, int y) { return static_cast<uint8_t>(jsRound(x + (y - x) * k)); };
  return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b)};
}

// Los dla diody: stały w czasie, żeby faktura miasta nie skakała.
double noise(int64_t i, int64_t k = 0) {
  // Liczby bez znaku: przy dowolnie długim pokazie nic się nie przepełnia w sposób niezdefiniowany.
  auto h = static_cast<uint32_t>(static_cast<uint64_t>(i) * 374761393u + static_cast<uint64_t>(k) * 668265263u);
  h = (h ^ (h >> 13)) * 1274126177u;
  return static_cast<double>(h ^ (h >> 16)) / 4294967296.0;
}

int terrainAt(int x, int y) {
  return x < 0 || y < 0 || x >= kWidth || y >= kHeight ? -1 : gen::kF8Map[y * kWidth + x] >> 3;
}

void buildBase(F8Layers& l, F8DayPart part) {
  const gen::F8Palette& p = gen::kF8Palettes[static_cast<int>(part)];
  const bool night = part == F8DayPart::kNight;
  const gen::F8Place palace = gen::kF8Landmarks[gen::kF8Palace], castle = gen::kF8Landmarks[gen::kF8Castle];
  // Światła nocne: ciepłe biele.
  const Rgb lamps[4] = {rgb(0xf0e4c8), rgb(0xe8dcc0), rgb(0xfff2d8), rgb(0xe0e4f0)};
  for (int i = 0; i < kWidth * kHeight; ++i) {
    const int v = gen::kF8Map[i], level = v & 7, terrain = v >> 3, x = i % kWidth, y = i / kWidth;
    // Los wspólny dla bloku 2x2: faktura bez szumu.
    const double r = noise((y >> 1) * kWidth + (x >> 1), 11), r2 = noise((y >> 1) * kWidth + (x >> 1), 2);
    const int pick = r2 < 0.5 ? 0 : 1;
    Rgb c;
    if (terrain == kRiver) c = p.river;
    else if (terrain == kStreet) c = p.street;
    else if (terrain == kBridge) c = p.bridge;
    else if (terrain == kRunway) c = p.runway;
    else if (terrain == kAirfield) c = p.airfield;
    else if (terrain == kRails) c = p.rail;
    else if (terrain == kFields) {
      c = p.field[static_cast<int>(std::floor(noise((y / 2) * kWidth + x / 3, 12) * 2))];  // pola: łaty 3x2
    } else if (terrain == kGreen) {
      c = r < 0.3 ? p.forest2 : p.forest;
    } else {
      const double toPalace = std::hypot(x - palace.x, y - palace.y), toCastle = std::hypot(x - castle.x, y - castle.y);
      if (toCastle < 2.6) c = p.oldTown;
      else if (toPalace < 5.5 && level >= 5) c = r < 0.25 ? p.glass : p.centre[pick];
      else if (terrain == kSuburbs || level <= 2) c = r < 0.12 + level * 0.04 ? p.roof : p.house[pick];
      else if (level <= 5) c = p.block[pick];
      else c = p.centre[pick];
      // Piaszczyste plaże po praskiej stronie Wisły (poza nocą).
      if (!night && terrainAt(x - 1, y) == kRiver && terrainAt(x + 1, y) != kRiver && noise(i, 3) < 0.6 && y > 14) {
        c = p.sand;
      }
    }
    if (p.lights > 0 && (terrain == kBuildings || terrain == kSuburbs || terrain == kFields || terrain == kGreen)) {
      const double chance = (terrain == kGreen    ? 0.02
                             : terrain == kFields  ? 0.015
                             : terrain == kSuburbs ? 0.08 + level * 0.04
                                                   : std::pow(level / 7.0, 1.5) * 0.7 + 0.04) *
                            p.lights;
      if (noise(i, 21) < chance) {
        const Rgb lamp = lamps[static_cast<int>(std::floor(noise(i, 1) * 4))];
        c = mix(rgb(0x14100a), lamp, 0.3 + 0.6 * std::pow(level / 7.0, 0.8));
      } else if (night && terrain == kBuildings) {
        c = mix(rgb(0x000000), rgb(0x1a1610), level / 7.0 * 0.6);  // poświata gęstej zabudowy
      }
    }
    l.base[i] = c;
    l.wavePhase[i] = terrain == kRiver ? noise(i, 4) * 6 : 0;
  }
  l.part = static_cast<int>(part);
}

void drawRiver(Canvas& frame, const F8Layers& l, const gen::F8Palette& p, double t) {
  for (int i = 0; i < kWidth * kHeight; ++i) {  // odblaski płyną z prądem
    if (gen::kF8Map[i] >> 3 != kRiver) continue;
    const int y = i / kWidth;
    if (std::sin(y * 0.9 + t * 1.6 + l.wavePhase[i]) > 0.82) frame.set(i % kWidth, y, p.wave);
  }
  if (!(p.night > 0)) return;
  for (int i = 0; i < kWidth * kHeight; ++i) {  // w nocy Wisła odbija światła mostów
    if (gen::kF8Map[i] >> 3 != kRiver) continue;
    const int x = i % kWidth, y = i / kWidth;
    const int near[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
    for (const auto& d : near) {
      const int j = (y + d[1]) * kWidth + x + d[0];
      if (j >= 0 && j < kWidth * kHeight && gen::kF8Map[j] >> 3 == kBridge) {
        frame.set(x, y, mix(p.river, p.bridge, 0.22 * p.night));
        break;
      }
    }
  }
}

void drawLandmarks(Canvas& frame, bool night) {
  const auto place = [](gen::F8Landmark which, int& x, int& y) {
    x = jsRound(gen::kF8Landmarks[which].x);
    y = jsRound(gen::kF8Landmarks[which].y);
  };
  int x = 0, y = 0;
  place(gen::kF8Palace, x, y);
  frame.set(x, y - 3, rgb(0xffffff));
  frame.set(x, y - 2, night ? rgb(0x9cbcff) : rgb(0xf0ece0));
  frame.set(x, y - 1, night ? rgb(0xffe6c8) : rgb(0xe8e2d4));
  frame.rect(x - 1, y, 3, 1, night ? rgb(0xffd08a) : rgb(0xd8d0c0));
  for (const gen::F8Landmark tower : {gen::kF8Varso, gen::kF8Zlota, gen::kF8Spire}) {
    place(tower, x, y);
    frame.set(x, y, night ? rgb(0xdce8ff) : rgb(0xe4e4e4));
  }
  place(gen::kF8Stadium, x, y);
  frame.rect(x - 1, y - 1, 3, 3, night ? rgb(0xe8e8f0) : rgb(0xd0d0d8));
  frame.set(x, y, night ? rgb(0x1e5cff) : rgb(0x3a3c44));
  place(gen::kF8Castle, x, y);
  frame.set(x, y, night ? rgb(0xffc070) : rgb(0xd0603c));
  place(gen::kF8Wilanow, x, y);
  frame.set(x, y, night ? rgb(0xfff0b0) : rgb(0xe8c870));
}

// Pozycja na zamkniętej pętli długości len.
double wrap(double value, double len) { return std::fmod(std::fmod(value, len) + len, len); }

void drawCars(Canvas& frame, F8DayPart part, double t) {
  const bool night = part == F8DayPart::kNight;
  const Rgb paints[4] = {rgb(0x000000), rgb(0x3a3a44), rgb(0xff9a00), rgb(0x1a5cff)};
  const double traffic = part == F8DayPart::kDusk ? 1.3 : part == F8DayPart::kDawn ? 0.8 : night ? 1 : 0.9;
  for (int n = 0; n < gen::kF8RoadCount; ++n) {
    const gen::F8Line road = gen::kF8RoadLines[n];
    const int len = road.count;
    const int rounded = jsRound(len / 12.0 * traffic);
    const int cars = rounded > 1 ? rounded : 1;
    for (int k = 0; k < cars; ++k) {
      for (const int dir : {1, -1}) {
        const double offset = noise(n * 31 + k, dir > 0 ? 5 : 6) * len;
        const double speed = 1.6 + noise(n * 7 + k, 7) * 1.4;
        const double pos = wrap(offset + dir * t * speed, len);
        const gen::F8Point at = gen::kF8RoadPoints[road.first + static_cast<int>(std::floor(pos))];
        if (at.x < 0 || at.y < 0 || at.x >= kWidth || at.y >= kHeight) continue;
        Rgb c;
        if (night || part == F8DayPart::kDusk) c = dir > 0 ? rgb(0xffffff) : rgb(0x7a0c0c);  // przednie i tylne
        else c = paints[static_cast<int>(std::floor(noise(n * 13 + k + (dir > 0 ? 0 : 99), 8) * 4))];
        frame.set(at.x, at.y, mix(frame.get(at.x, at.y), c, night ? 0.9 : 0.8));
      }
    }
  }
}

void drawWindows(Canvas& frame, double t) {  // w nocy co dwie sekundy gasną i zapalają się okna
  const auto step = static_cast<int64_t>(std::floor(t / 2));
  for (int k = 0; k < 14; ++k) {
    const int i = static_cast<int>(std::floor(noise(k + step * 17, 9) * kWidth * kHeight));
    const int v = gen::kF8Map[i];
    if (v >> 3 == kBuildings && (v & 7) >= 4) {
      frame.set(i % kWidth, i / kWidth, noise(k, 10) < 0.5 ? rgb(0xfff8e8) : rgb(0x0a0806));
    }
  }
}

void drawTrains(Canvas& frame, bool night, double t) {
  for (int n = 0; n < gen::kF8RailCount; ++n) {
    const gen::F8Line line = gen::kF8RailLines[n];
    const int len = line.count;
    const int trains = len > 40 ? 2 : 1;
    for (int k = 0; k < trains; ++k) {
      const int dir = (n + k) % 2 ? 1 : -1;
      const double speed = 1.4 + noise(n, 14) * 0.8;
      const double head = wrap(noise(n * 5 + k, 15) * len + dir * t * speed, len);
      for (int car = 0; car < 3; ++car) {
        const int q = static_cast<int>(std::floor(wrap(head - dir * car, len)));
        const gen::F8Point at = gen::kF8RailPoints[line.first + q];
        const Rgb c = car == 0 ? (night ? rgb(0xffffff) : rgb(0xffe24a)) : night ? rgb(0xffd060) : rgb(0xffffff);
        frame.set(at.x, at.y, c);
      }
    }
  }
}

Rgb kindColor(F8Kind kind, bool night) {
  // Odloty turkusowe, przyloty bursztynowe (w nocy żółte): oś niebieski-żółty, widoczna przy daltonizmie.
  if (kind == F8Kind::kDeparture) return rgb(0x38d8ff);
  if (kind == F8Kind::kArrival) return night ? rgb(0xffd23f) : rgb(0xffb000);
  return rgb(0xc8c8d2);
}

void drawPlane(Canvas& frame, const F8Plane& p, bool night, double t) {
  const Rgb c = kindColor(p.kind, night);
  const bool passing = p.kind == F8Kind::kOverflight, taxiing = p.kind == F8Kind::kTaxi;
  const int x = jsRound(p.x), y = jsRound(p.y);
  if (x < -2 || y < -2 || x > kWidth + 1 || y > kHeight + 1) return;
  double lastX = p.x, lastY = p.y;
  for (int n = 0; n < p.trailCount; ++n) {  // linia śladu z poprzednich odczytów, coraz słabsza
    const double qx = p.trailX[n], qy = p.trailY[n];
    const int rounded = jsRound(std::hypot(qx - lastX, qy - lastY));
    const int steps = rounded > 1 ? rounded : 1;
    for (int i = 1; i <= steps; ++i) {
      const int tx = jsRound(lastX + (qx - lastX) * i / steps), ty = jsRound(lastY + (qy - lastY) * i / steps);
      if (tx < 0 || ty < 0 || tx >= kWidth || ty >= kHeight || !(std::hypot(tx - x, ty - y) > 1.5)) continue;
      const double amount =
          (passing ? 0.4 : 0.8) * (1 - (n + static_cast<double>(i) / steps) / 3.2) * p.strength;
      frame.set(tx, ty, mix(frame.get(tx, ty), passing ? rgb(0xffffff) : c, amount));
    }
    lastX = qx;
    lastY = qy;
  }
  if (taxiing) {
    frame.set(x, y, mix(color::kBlack, rgb(0xd8d8e0), p.strength));
    return;
  }
  for (int dy = -2; dy <= 2; ++dy) {  // czarna obwódka
    for (int dx = -2; dx <= 2; ++dx) {
      const int m = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
      if (m == 2 || (m == 3 && !passing)) frame.set(x + dx, y + dy, color::kBlack);
    }
  }
  if (!passing) {
    const int arms[4][2] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}};
    for (const auto& a : arms) frame.set(x + a[0], y + a[1], mix(color::kBlack, c, p.strength));
  }
  const bool flash = static_cast<int64_t>(std::floor(t * 4 + x)) % 4 == 0;
  frame.set(x, y, mix(color::kBlack, night && flash ? rgb(0xff3020) : rgb(0xffffff), p.strength));
  if (p.labelled && static_cast<int64_t>(std::floor(t * 3)) % 2 == 0) {  // pulsująca obwódka
    const int ring[8][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (const auto& r : ring) frame.set(x + r[0], y + r[1], c);
  }
}

// Napisy "ZNAK -> MIASTO" i "ZNAK <- MIASTO" w lewym górnym rogu.
void drawLabels(Canvas& frame, const F8View& view, bool night) {
  for (int n = 0; n < view.labelCount; ++n) {
    const F8Label& label = view.labels[n];
    const double brightness = f8LabelBrightness(label.age);
    if (brightness < 0.08) continue;
    const int y = 1 + n * 7;
    const Rgb c = kindColor(label.departure ? F8Kind::kDeparture : F8Kind::kArrival, night);
    const int callWidth = textWidth(label.callsign, kF3), cityWidth = textWidth(label.city, kF3);
    const bool city = label.city[0] != 0;
    const int width = city ? callWidth + 8 + cityWidth : callWidth + 6;  // bez miasta podkładka węższa
    frame.rect(0, y - 1, width + 2, 7, color::kBlack);
    drawText(frame, 1, y, label.callsign, kF3, mix(color::kBlack, c, brightness));
    const int ax = 1 + callWidth + 2;
    const Rgb arrow = mix(color::kBlack, c, brightness);
    frame.rect(ax, y + 2, 4, 1, arrow);
    const int head = label.departure ? ax + 2 : ax + 1;
    frame.set(head, y + 1, arrow);
    frame.set(head, y + 3, arrow);
    if (city) drawText(frame, ax + 6, y, label.city, kF3, mix(color::kBlack, rgb(0xffffff), brightness));
  }
}

void drawHome(Canvas& frame, const F8Home& home, double t) {
  if (!home.shown) return;
  // Ramka 3x3 (inny kształt niż krzyżyk samolotu), pulsuje jasnością, środek czarny.
  const Rgb c = static_cast<int64_t>(std::floor(t)) % 2 == 0 ? rgb(0xffffff) : rgb(0x6a6a74);
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      if (dx != 0 || dy != 0) frame.set(home.x + dx, home.y + dy, c);
    }
  }
  frame.set(home.x, home.y, color::kBlack);
}

void drawWeather(Canvas& frame, const Weather& weather, bool night, bool denied) {
  if (std::isnan(weather.temp)) return;
  const char* icon = "part";
  const std::string& name = weather.icon;
  if (name == "sun" || name == "moon") icon = night ? "moon" : "sun";
  else if (name == "part") icon = night ? "npart" : "part";
  else if (name == "cloud") icon = "cloud";
  else if (name == "rain") icon = "rain";
  else if (name == "snow") icon = "snow";
  else if (name == "fog") icon = "fog";
  else if (name == "storm") icon = "storm";
  const double rounded = roundHalfUp(weather.temp);
  const std::string text = std::string(rounded > 0 ? "+" : "") + toFixed(rounded, 0) + "°";
  const int width = textWidth(text, kF3);
  const int iconX = 127 - width - 9;
  frame.rect(iconX - 1, 0, width + 11, 8, color::kBlack);
  drawIcon(frame, iconX, 0, icon);
  drawText(frame, 127 - width + 1, 1, text, kF3,
           denied ? color::kYellow : rounded < 0 ? rgb(0x5ab4ff) : rgb(0xffb000));
}

// Samoloty przestały przychodzić (albo jeszcze nie przyszły): bez tej kropki pusta mapa wyglądałaby
// jak brak ruchu. Pusty, ale udany odczyt jej nie zapala.
void drawNoData(Canvas& frame, const F8Scene& scene) {
  if (scene.traffic == nullptr) return;
  const int64_t last = scene.traffic->lastDataMs;
  if ((last >= 0 ? scene.clockMs - last : scene.animMs) <= kF8NoDataMs) return;
  frame.rect(0, 60, 4, 4, color::kBlack);
  frame.rect(1, 61, 2, 2, color::kGray);
}

void drawClock(Canvas& frame, int64_t ms) {
  const LocalTime now = toWarsaw(ms);
  const auto two = [](int v) {
    return std::string{static_cast<char>('0' + v / 10), static_cast<char>('0' + v % 10)};
  };
  const std::string hm = two(now.hour) + ":" + two(now.minute), seconds = ":" + two(now.second);
  const int width = textWidth(hm + seconds, kF3);
  const int x = 127 - width + 1;
  frame.rect(x - 1, 57, width + 2, 7, color::kBlack);
  drawText(frame, x, 58, hm, kF3, rgb(0x5ab4ff));
  drawText(frame, x + textWidth(hm, kF3) + 1, 58, seconds, kF3, rgb(0x3a7fc0));
}

}  // namespace

F8DayPart f8DayPart(int64_t utcMs) {
  const double altitude = sunAltitude(kWarsawLat, kWarsawLon, utcMs);
  if (altitude > 6) return F8DayPart::kDay;
  if (altitude < -8) return F8DayPart::kNight;
  return toWarsaw(utcMs).hour < 12 ? F8DayPart::kDawn : F8DayPart::kDusk;
}

double f8MapX(double longitude) { return 63.5 + (longitude - kMapLon) * kPerLon; }
double f8MapY(double latitude) { return 31.5 + (kMapLat - latitude) * kPerLat; }

F8Home f8HomeAt(double latitude, double longitude) {
  F8Home home;
  const double x = f8MapX(longitude), y = f8MapY(latitude);
  if (!(x >= -0.5 && x < kWidth - 0.5 && y >= -0.5 && y < kHeight - 0.5)) return home;
  home.shown = true;
  home.x = jsRound(x);
  home.y = jsRound(y);
  return home;
}

std::size_t f8LayersSize() { return sizeof(F8Layers); }

F8Layers* createF8Layers(void* memory) {
  return memory != nullptr ? new (memory) F8Layers() : new (std::nothrow) F8Layers();
}

void drawF8(Canvas& frame, const F8Scene& scene, F8Layers& l) {
  if (l.part != static_cast<int>(scene.part)) buildBase(l, scene.part);
  const gen::F8Palette& palette = gen::kF8Palettes[static_cast<int>(scene.part)];
  const bool night = scene.part == F8DayPart::kNight;
  const double t = static_cast<double>(scene.animMs > 0 ? scene.animMs : 0) / 1000;
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) frame.set(x, y, l.base[y * kWidth + x]);
  }
  drawRiver(frame, l, palette, t);
  drawLandmarks(frame, night);
  if (palette.night > 0.5) {  // światła pasów w nocy: co trzecia dioda, migocze
    const auto shift = static_cast<int64_t>(std::floor(t * 2));
    for (int i = 0; i < kWidth * kHeight; ++i) {
      if (gen::kF8Map[i] >> 3 == kRunway && (i + shift) % 3 == 0) frame.set(i % kWidth, i / kWidth, rgb(0xc8dcff));
    }
  }
  drawCars(frame, scene.part, t);
  if (night) drawWindows(frame, t);
  drawTrains(frame, night, t);
  if (scene.traffic != nullptr) {
    for (int i = 0; i < scene.traffic->count; ++i) drawPlane(frame, scene.traffic->planes[i], night, t);
    drawLabels(frame, *scene.traffic, night);
  }
  drawHome(frame, scene.home, t);
  if (scene.weather != nullptr) drawWeather(frame, *scene.weather, night, scene.denied);
  drawClock(frame, scene.clockMs);
  drawNoData(frame, scene);
}

}  // namespace tablica
