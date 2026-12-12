// Ekran świąteczny: niebo przeliczane co 10 s (chmury, gwiazdy, Księżyc, Słońce).
#include "xmas_internal.h"

namespace tablica {
namespace xmas_detail {

// Zachmurzenie w diodzie (x, y): potrzebne do tła, gwiazd, Księżyca i Słońca.
double cloudsAt(Noise& noise, const Pass& p, int x, int y) {
  const XmasWeather& w = p.input.weather;
  if (!isBroken(w)) return w.cover;
  const double t = static_cast<double>(p.input.cloudMs);
  const double n = 0.65 * noise.at(x / 14.0 + t / 90000, y / 4.5) +
                   0.35 * noise.at(x / 5.0 + t / 60000, y / 2.2 + 7);
  // Im mniej chmur, tym wyższy próg; przy 55% dokładnie jak w makiecie.
  const double shift = (0.55 - w.cover) * 0.5;
  return smooth(0.42 + shift, 0.62 + shift, n) * (y < kHorizonRow ? 1 : 0);
}

double coverAt(Noise& noise, const Pass& p, double x, double y) {
  const int ix = jsRound(x), iy = jsRound(y);
  if (ix < 0 || iy < 0 || ix >= kWidth || iy >= kHeight) return 1;
  return cloudsAt(noise, p, ix, iy);
}

// Początek przeliczenia: światło i tablice zależne tylko od kolumny albo wiersza.
void beginPass(Pass& p, const XmasInput& in) {
  p.valid = false;
  p.rows = 0;
  p.input = in;
  const SkyView& sky = in.sky;
  const double cover = in.weather.cover;
  p.h = sky.sunAlt;
  p.key = keyAt(p.h);
  p.day = smooth(-8, 6, p.h);
  p.dark = 1 - smooth(-7, 2, p.h);
  p.moonUp = clampd(std::sin((sky.moonAlt > 0 ? sky.moonAlt : 0) * kDeg2Rad) / std::sin(25 * kDeg2Rad), 0, 1);
  p.moonLight = std::pow(sky.moonLit, 1.3) * p.moonUp * (1 - p.day) * (1 - 0.7 * cover);
  const Col overDay{128, 136, 150}, overNight{40, 46, 70};
  p.overcast = mix(mix(overNight, overDay, p.day), mix(p.key.horizon, overDay, 0.5),
                   0.25 * (1 - std::fabs(p.day - 0.5) * 2));  // chmury w zmierzchu lekko zabarwione
  const double anti = std::fmod(sky.sunAz + 180, 360.0);
  const double beltStrength = 0.45 * clampd(1 - std::fabs(p.h + 2) / 3.5, 0, 1);  // pas Wenus i cień Ziemi
  for (int x = 0; x < kWidth; ++x) {
    const double az = azOfX(x);
    const double toSun = angDiff(az, sky.sunAz) / p.key.glowWidth;
    p.glowColumn[x] = std::exp(-(toSun * toSun));
    const double toAnti = angDiff(az, anti) / 60;
    p.beltColumn[x] = beltStrength > 0 ? std::exp(-(toAnti * toAnti)) * beltStrength : 0;
  }
  for (int y = 0; y < kHeight; ++y) {
    const double alt = altOfY(y);
    p.glowRow[y] = std::exp(-(alt > 0 ? alt : 0) / (10 + 6 * (1 - p.day)));
  }
}

void skyRows(Noise& noise, Pass& p, int rows) {
  const Key& k = p.key;
  const XmasWeather& w = p.input.weather;
  const int end = p.rows + rows < kHeight ? p.rows + rows : kHeight;
  for (int y = p.rows; y < end; ++y) {
    const double alt = altOfY(y), s = clampd(static_cast<double>(kHorizonRow - y) / kHorizonHeight, 0, 1);
    const double towardZenith = std::pow(s, 0.8);
    const Col base = mix(k.horizon, k.zenith, towardZenith);
    const double beltShape = alt >= 3 && alt < 12 ? std::sin((alt - 3) / 9 * kPiX) : 0;
    for (int x = 0; x < kWidth; ++x) {
      const double glow = k.glowStrength * p.glowColumn[x] * p.glowRow[y];
      Col c = mix(base, k.glow, glow < 0.92 ? glow : 0.92);
      const double belt = p.beltColumn[x];
      if (belt > 0) {
        if (alt < 3) c = mix(c, {52, 62, 100}, belt * 0.8);
        else if (alt < 12) c = mix(c, {196, 118, 150}, belt * 0.6 * beltShape);
      }
      const double cover = cloudsAt(noise, p, x, y);
      if (cover > 0) {
        Col cloud = p.overcast;
        if (isBroken(w)) {
          // Brzegi chmur od strony Słońca biorą kolor poświaty (zachody).
          const double tint = glow * 1.4;
          const Col lit = mix(mix({46, 52, 82}, {214, 218, 228}, p.day), k.glow, tint < 0.85 ? tint : 0.85);
          cloud = mix(mix({36, 40, 64}, {150, 158, 176}, p.day), lit, 0.55);
          cloud = mix(cloud, {150, 160, 190}, 0.35 * p.moonLight);
        }
        c = mix(c, cloud, cover * (isBroken(w) ? 0.92 : 0.88));
      }
      float* out = p.sky + (y * kWidth + x) * 3;
      out[0] = static_cast<float>(c.r);
      out[1] = static_cast<float>(c.g);
      out[2] = static_cast<float>(c.b);
    }
  }
  p.rows = end;
}

void prepareStars(Noise& noise, Pass& p) {
  const SkyView& sky = p.input.sky;
  // Księżyc i miasto gaszą słabe gwiazdy.
  const double limit = 3.3 - 1.4 * std::pow(sky.moonLit, 1.5) * p.moonUp;
  p.starCount = 0;
  p.hasFirst = false;
  p.firstIndex = -1;
  p.hasSkyFirst = false;
  for (int i = 0; i < sky.count; ++i) {
    const SkyObject& o = sky.objects[i];
    if (o.alt < 1.5) continue;
    const double appears = -2.6 - 1.55 * (o.mag + 1);  // wysokość Słońca, przy której obiekt się pojawia
    const double visible = clampd((appears - p.h) / 1.5, 0, 1);
    if (visible <= 0 || o.mag > limit) continue;
    const double x = xmasSkyX(o.az), y = xmasSkyY(o.alt);
    if (x < -1 || x > kWidth) continue;
    if (!o.pleiades && (!p.hasSkyFirst || appears > p.skyFirstHeight)) {
      p.hasSkyFirst = true;
      p.skyFirstHeight = appears;
    }
    const double clear = 1 - coverAt(noise, p, x, y);
    if (clear < 0.15) continue;
    const double ext = smooth(1.5, 8, o.alt);  // przygaszenie przy horyzoncie
    const double base = clampd((limit - o.mag) / 3, 0.28, 1) * visible * clear * (0.55 + 0.45 * ext);
    const double halo = o.mag < -1 ? (o.planet ? 0.55 : 0.45) : o.mag < 0.6 ? 0.16 : 0;
    p.stars[p.starCount++] = {x, y, base, halo, ext, col(static_cast<uint32_t>(o.color.r << 16 | o.color.g << 8 |
                                                                                o.color.b)),
                              i, o.planet, o.pleiades};
    if (!o.pleiades && (!p.hasFirst || appears > p.firstHeight)) {
      p.hasFirst = true;
      p.firstHeight = appears;
      p.firstX = x, p.firstY = y;
      p.firstIndex = i;
    }
  }
}

// Morza na tarczy: średnia z mapy Księżyca (ekran F3) pod diodą, obrócona tak, że północ
// Księżyca wskazuje północny biegun nieba. (nx, ny): kierunek północy na ekranie.
double mareShade(double px, double py, double mx, double my, double nx, double ny) {
  int sum = 0, count = 0;
  for (int sy = 0; sy < 4; ++sy) {
    for (int sx = 0; sx < 4; ++sx) {
      const double u = (px + (sx * 0.25 - 0.375) - mx) / kMoonR;
      const double v = (py + (sy * 0.25 - 0.375) - my) / kMoonR;
      if (u * u + v * v >= 1) continue;
      const double tx = -ny * u + nx * v, ty = -nx * u - ny * v;
      const auto index = [](double t) {
        const int i = static_cast<int>(std::floor((t + 1) / 2 * gen::kMoonSize));
        return i < 0 ? 0 : i >= gen::kMoonSize ? gen::kMoonSize - 1 : i;
      };
      sum += gen::kMoonAlbedo[index(ty) * gen::kMoonSize + index(tx)];
      ++count;
    }
  }
  const double albedo = count > 0 ? static_cast<double>(sum) / count : 160;
  return 0.72 + 0.28 * clampd((albedo - 60) / 100, 0, 1);
}

struct Vec {
  double x, y, z;
};
Vec direction(double az, double alt) {
  return {std::cos(alt * kDeg2Rad) * std::sin(az * kDeg2Rad), std::cos(alt * kDeg2Rad) * std::cos(az * kDeg2Rad),
          std::sin(alt * kDeg2Rad)};
}

void prepareMoon(Noise& noise, Pass& p) {
  p.moonCount = p.glowCount = 0;
  const SkyView& sky = p.input.sky;
  if (!(sky.moonAlt > -1.5)) return;
  const double mx = xmasSkyX(sky.moonAz), my = xmasSkyY(sky.moonAlt);
  if (!(mx > -kMoonR - 1 && mx < kWidth + kMoonR)) return;
  const Vec m = direction(sky.moonAz, sky.moonAlt);
  // Kierunki na ekranie w miejscu Księżyca: w prawo (rosnący azymut) i do zenitu.
  Vec up{-m.z * m.x, -m.z * m.y, 1 - m.z * m.z};
  double length = std::sqrt(up.x * up.x + up.y * up.y + up.z * up.z);
  if (length == 0) length = 1;
  up = {up.x / length, up.y / length, up.z / length};
  const Vec east{std::cos(sky.moonAz * kDeg2Rad), -std::sin(sky.moonAz * kDeg2Rad), 0};
  const auto onScreen = [&](const Vec& target, double& ax, double& ay) {
    const double dot = m.x * target.x + m.y * target.y + m.z * target.z;
    const Vec t{target.x - dot * m.x, target.y - dot * m.y, target.z - dot * m.z};
    ax = t.x * east.x + t.y * east.y;
    ay = -(t.x * up.x + t.y * up.y + t.z * up.z);
    double n = std::sqrt(ax * ax + ay * ay);
    if (n == 0) n = 1;
    ax /= n, ay /= n;
  };
  double ax = 0, ay = 0, nx = 0, ny = 0;
  onScreen(direction(sky.sunAz, sky.sunAlt), ax, ay);  // jasny brzeg: kierunek na Słońce po kole wielkim
  onScreen(direction(0, sky.latitude), nx, ny);        // północ tarczy
  const double psi = sky.moonElongation * kDeg2Rad;
  const double lx = ax * std::sin(psi), ly = ay * std::sin(psi), lz = -std::cos(psi);
  const double visible = 1 - coverAt(noise, p, mx, my) * 0.85;
  for (int dy = -6; dy <= 6; ++dy) {
    for (int dx = -6; dx <= 6; ++dx) {
      const int px = jsRound(mx) + dx, py = jsRound(my) + dy;
      const double u = (px - mx) / kMoonR, v = (py - my) / kMoonR, rr = u * u + v * v;
      const double cov = clampd(kMoonR + 0.5 - std::sqrt((px - mx) * (px - mx) + (py - my) * (py - my)), 0, 1);
      if (cov <= 0 || px < 0 || py < 0 || px >= kWidth || py >= kHeight) continue;
      const double depth = 1 - (rr < 1 ? rr : 1);
      const double z = std::sqrt(depth > 0 ? depth : 0);
      const double lum = smooth(-0.12, 0.12, u * lx + v * ly + z * lz);
      p.moon[p.moonCount++] = {static_cast<int16_t>(px), static_cast<int16_t>(py), lum,
                               mareShade(px, py, mx, my, nx, ny), z, cov * visible};
    }
  }
  if (sky.moonLit > 0.3 && p.day < 0.6) {  // poświata wokół jasnego Księżyca w nocy
    for (int dy = -9; dy <= 9; ++dy) {
      for (int dx = -9; dx <= 9; ++dx) {
        const double d = std::sqrt(static_cast<double>(dx * dx + dy * dy));
        if (d <= kMoonR + 0.6 || d > 9) continue;
        const int x = jsRound(mx + dx), y = jsRound(my + dy);
        if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) continue;
        const double fall = 1 - (d - kMoonR) / (9 - kMoonR);
        p.glow[p.glowCount++] = {static_cast<int16_t>(x), static_cast<int16_t>(y),
                                 0.22 * (sky.moonLit * sky.moonLit) * (1 - p.day) * (fall * fall) * visible};
      }
    }
  }
}

void prepareSun(Noise& noise, Pass& p) {
  p.sunCount = 0;
  const double h = p.h;
  if (!(h > -1.5)) return;
  const double sx = xmasSkyX(p.input.sky.sunAz), sy = xmasSkyY(h);
  const Col color = sunColor(h);
  const double cover = p.input.weather.cover;  // chmury: tarcza znika, zostaje rozmyta jasna plama
  const double radius = 2.3 + 0.6 * (1 - smooth(2, 8, h));
  const double haloRadius = 7 + 4 * cover, haloStrength = (0.35 + 0.3 * (1 - smooth(1, 8, h))) * (1 - 0.4 * cover);
  p.sunHalo = color;
  p.sunDisk = mix(color, {255, 255, 245}, 0.25 * smooth(4, 12, h));
  for (int dy = -11; dy <= 11; ++dy) {
    for (int dx = -11; dx <= 11; ++dx) {
      const int px = jsRound(sx) + dx, py = jsRound(sy) + dy;
      if (px < 0 || py < 0 || px >= kWidth || py >= kHeight) continue;
      const double d = std::sqrt((px - sx) * (px - sx) + (py - sy) * (py - sy));
      const double local = isBroken(p.input.weather) ? coverAt(noise, p, px, py) : cover;
      const double fall = 1 - d / haloRadius;
      const double halo = d < haloRadius ? haloStrength * (fall * fall) : 0;
      const double disk = clampd(radius + 0.5 - d, 0, 1) * (1 - 0.9 * local);
      if (halo > 0 || disk > 0) {
        p.sun[p.sunCount++] = {static_cast<int16_t>(px), static_cast<int16_t>(py), halo, disk};
      }
    }
  }
}

void finishPass(Noise& noise, Pass& p) {
  prepareStars(noise, p);
  prepareMoon(noise, p);
  prepareSun(noise, p);
  p.valid = true;
}

const Pass& currentPass(XmasLayers& layers, const XmasInput& in, bool incremental) {
  Pass& front = layers.pass[layers.front];
  const int64_t age = in.nowMs - front.input.nowMs;
  const bool near = front.valid && front.input.weather.kind == in.weather.kind && age >= 0 &&
                    age < 2 * kXmasSkyStepMs;
  if (front.valid && sameSlow(front.input, in)) return front;
  if (!incremental || !near) {
    ++layers.fullPasses;
    beginPass(front, in);
    skyRows(layers.noise, front, kHeight);
    finishPass(layers.noise, front);
    layers.building = false;
    return front;
  }
  // Następny krok powstaje po kawałku, a tymczasem widać poprzedni.
  Pass& back = layers.pass[1 - layers.front];
  if (!layers.building || !sameSlow(back.input, in)) {
    beginPass(back, in);
    layers.building = true;
  }
  skyRows(layers.noise, back, kRowsPerFrame);
  if (back.rows < kHeight) return front;
  finishPass(layers.noise, back);
  layers.building = false;
  layers.front = 1 - layers.front;
  return back;
}

}  // namespace xmas_detail
}  // namespace tablica
