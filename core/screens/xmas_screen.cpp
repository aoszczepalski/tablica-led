// Przeniesione z design/finalna/zrodla_js/geo_scene.js: te same wzory i ta sama kolejność rysowania
// (kolory w buforze float jak Float32Array makiety), więc obraz zgadza się z makietą co do diody.
// Różnice wobec makiety: tarcza Księżyca ma morza z mapy z ekranu F3 (punkt 6 specyfikacji;
// to samo w tools/podglad/odstepstwa_f5.js), a pogoda ma zachmurzenie płynne, z danych.

#include "xmas_internal.h"

namespace tablica {
namespace {

void prepareConstants(XmasLayers& l) {
  for (int x = 0; x < kWidth; ++x) l.hill[x] = hillY(x);
  for (int x = kGroundFrom; x <= kGroundTo; ++x) l.ground[x - kGroundFrom] = groundY(x);
  for (int i = 0; i < 62; ++i) {
    XmasFlake& f = l.flakes[i];
    const double spread = hashOf(i) * 9;
    f.speed = 5 + spread;
    f.y = hashOf(i + 99) * 64;
    f.x = hashOf(i + 7) * 128;
    f.drop = hashOf(i + 5) * 64;
    f.column = hashOf(i + 17) * 128;
    f.close = hashOf(i + 31) > 0.78;
  }
}

}  // namespace

std::size_t xmasLayersSize() { return sizeof(XmasLayers); }

int64_t xmasSleighFlightMs(bool event) { return xmas_detail::sleighFlightMs(event); }

XmasLayers* createXmasLayers(void* memory) {
  XmasLayers* layers = memory != nullptr ? new (memory) XmasLayers() : new (std::nothrow) XmasLayers();
  if (layers != nullptr) prepareConstants(*layers);
  return layers;
}

void invalidate(XmasLayers& layers) {
  layers.pass[0].valid = layers.pass[1].valid = false;
  layers.building = false;
  layers.viewStep = INT64_MIN;
}

double xmasSkyX(double azimuthDeg) { return (azimuthDeg - kAzFrom) / (kAzTo - kAzFrom) * (kWidth - 1); }
double xmasSkyY(double altitudeDeg) {
  if (altitudeDeg >= 0) {
    return kHorizonRow - kHorizonHeight * std::pow(std::sin(altitudeDeg * kDeg2Rad), 0.75);
  }
  return kHorizonRow - altitudeDeg * 0.9;
}

XmasWeather xmasWeatherOf(XmasKind kind) {
  switch (kind) {
    case XmasKind::kBroken: return {kind, 0.55};
    case XmasKind::kOvercast: return {kind, 0.95};
    case XmasKind::kSnow:
    case XmasKind::kRain: return {kind, 1.0};
    case XmasKind::kFog: return {kind, 0.85};
    case XmasKind::kClear: break;
  }
  return {XmasKind::kClear, 0.0};
}

XmasWeather xmasWeather(const Weather& w) {
  if (w.icon == "snow") return xmasWeatherOf(XmasKind::kSnow);
  if (w.icon == "rain") return xmasWeatherOf(XmasKind::kRain);
  if (!std::isnan(w.precipitation) && w.precipitation > 0.1) {
    return xmasWeatherOf(!std::isnan(w.temp) && w.temp <= 0.5 ? XmasKind::kSnow : XmasKind::kRain);
  }
  if (w.icon == "fog") return xmasWeatherOf(XmasKind::kFog);
  if (!std::isnan(w.low) && !std::isnan(w.mid) && !std::isnan(w.high)) {
    // Zachmurzenie efektywne jak na ekranie nieba: wysokie cirrusy zasłaniają najmniej.
    const double cover = 1 - (1 - w.low / 100) * (1 - 0.85 * w.mid / 100) * (1 - 0.45 * w.high / 100);
    if (cover < 0.2) return xmasWeatherOf(XmasKind::kClear);
    if (cover < 0.8) return {XmasKind::kBroken, cover};
    return xmasWeatherOf(XmasKind::kOvercast);
  }
  if (w.icon == "part") return xmasWeatherOf(XmasKind::kBroken);
  if (w.icon == "cloud") return xmasWeatherOf(XmasKind::kOvercast);
  return xmasWeatherOf(XmasKind::kClear);
}

namespace {

void drawStars(Surface& s, const Pass& p, double t) {
  for (int i = 0; i < p.starCount; ++i) {
    const Star& o = p.stars[i];
    double b = o.base;
    if (!o.planet) {  // migoczą tylko gwiazdy, mocniej nisko nad horyzontem
      b *= 0.78 + 0.22 * std::sin(t / (260 + o.index * 23) + o.index * 1.7) * (1.2 - o.ext * 0.6);
    }
    if (o.pleiades) {
      s.put(o.x, o.y, o.color, b * 0.7);
      s.put(o.x - 1, o.y - 1, o.color, b * 0.45);
      s.put(o.x + 1, o.y, o.color, b * 0.35);
      continue;
    }
    s.put(o.x, o.y, o.color, b);
    if (o.halo > 0) {
      s.put(o.x + 1, o.y, o.color, b * o.halo);
      s.put(o.x - 1, o.y, o.color, b * o.halo);
      s.put(o.x, o.y + 1, o.color, b * o.halo);
      s.put(o.x, o.y - 1, o.color, b * o.halo);
    }
  }
}

void drawMoonAndSun(Surface& s, const Pass& p) {
  const double litShare = p.input.sky.moonLit;
  for (int i = 0; i < p.moonCount; ++i) {
    const MoonPixel& m = p.moon[i];
    const Col under = s.get(m.x, m.y);
    Col c;
    if (!(p.day > 0.5)) {
      const Col lit = scale(scale({250, 244, 214}, m.shade), 0.86 + 0.14 * m.z);
      // Światło popielate przy cienkim sierpie.
      const Col earth = mix(under, {44, 50, 76}, 0.8 * (1 - smooth(0.15, 0.45, litShare)));
      c = mix(earth, lit, m.lum);
      c = mix(c, mix(under, lit, m.lum * 0.7), p.day * 2);  // w zmierzchu tarcza mniej kontrastowa
    } else {
      const Col pale = mix(under, scale({226, 234, 246}, m.shade), 0.6);
      c = mix(under, pale, m.lum);
    }
    s.putAt(m.x, m.y, c, m.alpha);
  }
  for (int i = 0; i < p.glowCount; ++i) s.add(p.glow[i].x, p.glow[i].y, {70, 82, 112}, p.glow[i].alpha);
  for (int i = 0; i < p.sunCount; ++i) {
    const SunPixel& u = p.sun[i];
    if (u.halo > 0) s.putAt(u.x, u.y, p.sunHalo, u.halo);
    if (u.disk > 0) s.putAt(u.x, u.y, p.sunDisk, u.disk);
  }
}

void drawFireworks(Surface& s, double t) {
  struct Launcher {
    int x, y;
    Col color;
  };
  const Launcher launchers[4] = {{46, 27, col(0xff4a4a)}, {100, 21, col(0xffd23f)}, {66, 19, col(0x5ad0ff)},
                                 {28, 24, col(0x7dff7d)}};
  for (int b = 0; b < 4; ++b) {
    const Launcher& f = launchers[b];
    const double period = 3600 + b * 650;
    const double ph = std::fmod(t + b * 1300, period) / period;
    if (ph < 0.18) {
      const double y = 46 - (46 - f.y) * (ph / 0.18);
      s.put(f.x, y, col(0xfff3b0));
      s.put(f.x, y + 2, col(0xffd23f));
      s.put(f.x, y + 4, col(0xa86a1c));
      continue;
    }
    const double u = (ph - 0.18) / 0.62;
    if (u > 1) continue;
    const double r = 1 + u * 12;
    for (int k = 0; k < 18; ++k) {
      const double a = k / 18.0 * kPiX * 2 + b;
      const double px = f.x + std::cos(a) * r, py = f.y + std::sin(a) * r * 0.9 + u * u * 5;
      if (u > 0.75 && (k & 1)) continue;
      s.put(px, py, u < 0.55 ? f.color : col(0xc8d8f0));
      if (u < 0.6) s.put(f.x + std::cos(a) * r * 0.55, f.y + std::sin(a) * r * 0.5 + u * u * 3, col(0xfff3b0));
    }
  }
}

// ---------- data i napis ----------
struct Caption {
  std::string text;
  std::string date;  // u góry; pusta od 2 do 5.01
  bool event = false;
};

std::string twoDigits(int v) {
  return std::string{static_cast<char>('0' + v / 10 % 10), static_cast<char>('0' + v % 10)};
}

Caption captionFor(const LocalTime& t) {
  const char* const weekdays[7] = {"PN", "WT", "SR", "CZ", "PT", "SB", "ND"};
  const std::string date = std::string(weekdays[t.weekday]) + " " + twoDigits(t.day) + "." + twoDigits(t.month);
  const int month = t.month, day = t.day;
  const auto daysTo = [&t](int m, int d) {
    return static_cast<int>(daysFromCivil(t.year, m, d) - daysFromCivil(t.year, t.month, t.day));
  };
  if (month == 12 && day == 6) return {"MIKOLAJKI DZIS!", date, true};
  if (month == 12 && day == 24) return {"WESOLEJ WIGILII!", date, true};
  if (month == 12 && (day == 25 || day == 26)) return {"WESOLYCH SWIAT!", date, true};
  if (month == 12 && day == 31) return {"SYLWESTER DZIS!", date, true};
  if (month == 1 && day == 1) return {"SZCZESLIWEGO " + std::to_string(t.year), date, true};
  if (month == 1 && day == 6) return {"TRZECH KROLI", date, true};
  if (month == 1) return {date, day >= 2 && day <= 5 ? std::string() : date, false};
  if (month == 12 && day == 23) return {"WIGILIA JUTRO!", date, false};
  const bool toNewYear = month == 12 && day >= 27;
  const int n = toNewYear ? daysTo(12, 31) : daysTo(12, 24);
  const std::string days = std::to_string(n) + (n == 1 ? " DZIEN" : " DNI");
  const std::string full = (toNewYear ? "DO SYLWESTRA " : "DO WIGILII ") + days;
  if (textWidth(full, kF3) <= kMessageMaxWidth) return {full, date, false};
  return {(toNewYear ? "SYLWESTER ZA " : "WIGILIA ZA ") + std::to_string(n) + "D", date, false};
}

const char* iconFor(const XmasWeather& w, bool sunUp) {
  switch (w.kind) {
    case XmasKind::kSnow: return "snow";
    case XmasKind::kRain: return "rain";
    case XmasKind::kFog: return "fog";
    case XmasKind::kOvercast: return "cloud";
    case XmasKind::kBroken: return sunUp ? "part" : "npart";
    case XmasKind::kClear: break;
  }
  return sunUp ? "sun" : "moon";
}

void drawTexts(Canvas& frame, const Pass& p, const XmasInput& in, const LocalTime& now, const Caption& caption,
               bool firstStar) {
  const Rgb shade = rgb(0x0a1a3c), white = rgb(0xffffff);
  const bool bright = p.day > 0.35;  // na jasnym niebie cień pod napisami
  const auto text = [&](int x, int y, std::string_view s, const Font& font, Rgb c) {
    if (bright) drawText(frame, x + 1, y + 1, s, font, shade);
    drawText(frame, x, y, s, font, c);
  };
  const std::string clock = twoDigits(now.hour) + ":" + twoDigits(now.minute);
  text(2, 1, clock, kF5, white);
  text(2 + textWidth(clock, kF5) + 2, 3, ":" + twoDigits(now.second), kF3, bright ? rgb(0xd8eaff) : rgb(0x8fc2ff));
  if (!caption.date.empty()) text(2, 10, caption.date, kF3, bright ? white : rgb(0xbcd8ff));
  if (!std::isnan(in.temp)) {
    const std::string temp = toFixed(roundHalfUp(in.temp), 0) + "°";
    if (bright) drawTextRight(frame, 128, 1, temp, kF5, shade);
    drawTextRight(frame, 127, 0, temp, kF5, in.denied ? color::kYellow : white);
    const int thermometerX = 127 - textWidth(temp, kF5) - 8;
    drawIcon(frame, thermometerX, 0, roundHalfUp(in.temp) < 0 ? "thermc" : "therm");
    drawIcon(frame, thermometerX - 9, 0, iconFor(in.weather, p.h > 0));
  }
  const std::string message = firstStar ? std::string("JEST GWIAZDKA!") : caption.text;
  const int width = textWidth(message, kF3);
  const int x = jsRound(64 - width / 2.0) + 1;
  if (caption.event) {
    const int banner = width + 8 < 72 ? width + 8 : 72;
    const int left = jsRound(64 - banner / 2.0) + 1;
    frame.rect(left, 55, banner, 9, rgb(0xc4121c));
    const int64_t shift = in.animMs / 150;
    for (int i = left; i < left + banner; ++i) {
      frame.set(i, 55, (i + shift) % 4 == 0 ? rgb(0xffd23f) : rgb(0x7a0a12));
    }
    drawText(frame, x, 58, message, kF3, white);
  } else if (!message.empty()) {
    // Odstępstwo od makiety (decyzja właściciela, 3.12.2026): czerwień ginęła na śniegu i krajobrazie.
    // Napis na ciemnogranatowej podkładce z 1 diodą marginesu, litery jasnobursztynowe (kontrast z jasności,
    // nie z koloru), świąteczny akcent w czerwonym obramowaniu podkładki.
    const int plate = width + 4 < 72 ? width + 4 : 72;
    const int left = jsRound(64 - plate / 2.0) + 1;
    frame.rect(left, 55, plate, 9, rgb(0xc4121c));
    frame.rect(left + 1, 56, plate - 2, 7, rgb(0x0a1a3c));
    drawText(frame, x, 57, message, kF3, rgb(0xffe9a8));
  }
}

}  // namespace

void drawXmasScene(Canvas& frame, const XmasInput& in, XmasLayers& layers, bool incremental, XmasInfo* info) {
  const Pass& p = currentPass(layers, in, incremental);
  const LocalTime now = toWarsaw(in.nowMs);
  const Caption caption = captionFor(now);
  const double t = static_cast<double>(in.animMs);
  if (info != nullptr) *info = XmasInfo();

  std::memcpy(layers.work, p.sky, sizeof layers.work);
  Surface s{layers.work};
  drawStars(s, p, t);
  drawMoonAndSun(s, p);
  const bool newYear = (now.month == 12 && now.day == 31) || (now.month == 1 && now.day == 1);
  if (newYear && p.h < -4) drawFireworks(s, t);
  buildLandscape(layers, p, in.animMs, caption.event);
  lightLandscape(s, layers, p);
  drawSleigh(s, p, in.animMs, caption.event, in.sleigh, info);
  drawPrecipitation(s, layers, p, t);

  // Pierwsza gwiazdka w Wigilię, po zachodzie Słońca: napis zawsze (także przy chmurach, decyzja
  // właściciela z 1.12.2026), migające światełko tylko na obiekcie, który naprawdę widać.
  const bool eve = now.month == 12 && now.day == 24 && p.input.sky.sunAz > 180;
  const auto after = [&p](bool has, double height) { return has && p.h < (height < -0.8 ? height : -0.8); };
  if (eve && after(p.hasFirst, p.firstHeight) && p.h > p.firstHeight - 3.5) {
    const double a = 0.55 + 0.45 * std::sin(t / 300);
    const Col light{255, 236, 150};
    const int cross[4][2] = {{2, 0}, {-2, 0}, {0, 2}, {0, -2}};
    const int corners[4][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    for (const auto& d : cross) s.put(p.firstX + d[0], p.firstY + d[1], light, a * 0.7);
    for (const auto& d : corners) s.put(p.firstX + d[0], p.firstY + d[1], light, a * 0.25);
  }
  const bool firstStar = eve && after(p.hasSkyFirst, p.skyFirstHeight) && p.h > p.skyFirstHeight - 6;

  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const float* v = layers.work + (y * kWidth + x) * 3;
      const auto byte = [](float value) {
        if (!(value > 0)) return static_cast<uint8_t>(0);
        if (value >= 255) return static_cast<uint8_t>(255);
        int whole = static_cast<int>(value);
        if (value - static_cast<float>(whole) >= 0.5F) ++whole;
        return static_cast<uint8_t>(whole);
      };
      frame.set(x, y, {byte(v[0]), byte(v[1]), byte(v[2])});
    }
  }
  drawTexts(frame, p, in, now, caption, firstStar);
  if (info != nullptr) {
    info->caption = firstStar ? "JEST GWIAZDKA!" : caption.text;
    info->firstObject = p.firstIndex;
    for (int i = 0; i < p.starCount; ++i) info->visible |= uint64_t{1} << p.stars[i].index;
  }
}

namespace {
XmasInput makeInput(int64_t nowMs, int64_t screenMs, const BoardData& data, const Settings& settings, XmasLayers& layers) {
  XmasInput in;
  in.nowMs = nowMs;
  in.animMs = screenMs > 0 ? screenMs : 0;
  const int64_t step = nowMs - nowMs % kXmasSkyStepMs;
  in.cloudMs = step % kDayMs;
  if (layers.viewStep != step || layers.viewLat != settings.latitude || layers.viewLon != settings.longitude) {
    layers.view = computeSkyView(step, settings.latitude, settings.longitude);
    layers.viewStep = step;
    layers.viewLat = settings.latitude;
    layers.viewLon = settings.longitude;
  }
  in.sky = layers.view;
  in.weather = xmasWeather(data.weather);
  in.temp = data.weather.temp;
  in.denied = data.accessDenied;
  return in;
}
}  // namespace

bool prewarmXmas(XmasLayers& layers, int64_t nowMs, const BoardData& data, const Settings& settings, int rows) {
  const XmasInput in = makeInput(nowMs, 0, data, settings, layers);
  Pass& front = layers.pass[layers.front];
  if (front.valid && sameSlow(front.input, in)) return false;  // niebo na ten krok już jest
  Pass& back = layers.pass[1 - layers.front];
  if (!layers.building || !sameSlow(back.input, in)) {
    beginPass(back, in);
    layers.building = true;
  }
  skyRows(layers.noise, back, rows > 0 ? rows : 1);
  if (back.rows < kHeight) return true;
  finishPass(layers.noise, back);
  layers.building = false;
  layers.front = 1 - layers.front;
  ++layers.prewarmed;
  return true;
}

int xmasFullPasses(const XmasLayers& layers) { return layers.fullPasses; }

void drawXmasScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data, const Settings& settings,
                    XmasLayers& layers, bool incremental, XmasInfo* info) {
  const XmasInput in = makeInput(nowMs, screenMs, data, settings, layers);
  drawXmasScene(frame, in, layers, incremental, info);
}

}  // namespace tablica
