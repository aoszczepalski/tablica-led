// Przeniesione z design/finalna/zrodla_js/mandelbrot.js. Obliczenia w float (na ESP32-S3 podwójna
// precyzja jest programowa) w tej samej kolejności co tools/podglad/makieta_f7.js, więc obraz
// zgadza się z wzorcem co do bitu. Kompilować z -ffp-contract=off.
#include "mandelbrot_screen.h"

#include <cmath>
#include <cstring>
#include <new>
#include <string>

#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../text.h"

namespace tablica {

struct MandelbrotLayers {
  // Ostatnio policzony widok: liczba kroków (maxIterations = wnętrze) i |z|^2 po ucieczce.
  uint16_t steps[kWidth * kHeight];
  float modulus[kWidth * kHeight];
  bool valid = false;
  double left = 0, top = 0, step = 0;
  int maxIterations = 0;
  // Zadanie dla części równoległych.
  float cr[kWidth];
  float ci[kHeight];
  uint32_t work[2];  // wykonane kroki w częściach
  MandelbrotRunner runner = nullptr;
  // Licznik pokazów (w pamięci, po restarcie od zera).
  bool shown = false;
  int64_t lastScreenMs = 0;
  uint32_t shows = 0;
  Rgb palette[kMandelbrotPalettes][24];
};

namespace {

constexpr int kColors = 24;
constexpr double kCycleSeconds = 120, kZoomSeconds = 110;
constexpr double kZoomEnd = 100000;
constexpr double kStartX = -0.62, kStartY = 0;  // cały zbiór

struct Place {
  double x, y;
  const char* name;
};
const Place kPlaces[kMandelbrotPlaces] = {{-0.743643887037151, 0.131825904205330, "KONIKI MORSKIE"},
                                          {-0.7746806106269039, -0.1374168856037867, "SPIRALA"},
                                          {0.2869318689, 0.0142866939, "DOLINA SLONI"}};

// Palety pod daltonizm: w każdym obiegu jasność idzie od prawie czerni do bieli i z powrotem.
const uint32_t kStops[kMandelbrotPalettes][8] = {
    {0x000614, 0x0a2a78, 0x2a6ee0, 0xa0ccff, 0xffffff, 0xffe066, 0xe09a1e, 0x5a3000},
    {0x000410, 0x06205c, 0x1656d0, 0x5aaeff, 0xd8f0ff, 0xffffff, 0x4a90e8, 0x0a2a70},
    {0x000000, 0x3a3a3a, 0x8a8a8a, 0xe0e0e0, 0xffffff, 0xb8b8b8, 0x5a5a5a, 0x141414}};

void buildPalettes(MandelbrotLayers& l) {
  for (int p = 0; p < kMandelbrotPalettes; ++p) {
    for (int i = 0; i < kColors; ++i) {
      const double t = static_cast<double>(i) / kColors * 8;
      const int a = static_cast<int>(std::floor(t));
      const double f = t - a;
      const Rgb from = rgb(kStops[p][a % 8]), to = rgb(kStops[p][(a + 1) % 8]);
      const auto mix = [f](int x, int y) { return static_cast<uint8_t>(std::floor(x + (y - x) * f + 0.5)); };
      l.palette[p][i] = {mix(from.r, to.r), mix(from.g, to.g), mix(from.b, to.b)};
    }
  }
}

// log2 w float: ten sam wynik na każdej platformie (biblioteki matematyczne różnią się ostatnim bitem).
// Błąd poniżej 1e-6 dla dodatnich x.
float log2Float(float x) {
  uint32_t bits = 0;
  std::memcpy(&bits, &x, sizeof bits);
  int e = static_cast<int>((bits >> 23) & 255) - 127;
  bits = (bits & 0x007fffffu) | 0x3f800000u;
  float m = 0;
  std::memcpy(&m, &bits, sizeof m);
  if (m > 1.41421356F) {
    m = m * 0.5F;
    ++e;
  }
  const float s = (m - 1.0F) / (m + 1.0F), s2 = s * s;
  float p = 0.4121985831111324F + s2 * 0.3205988979753252F;
  p = 0.5770780163555854F + s2 * p;
  p = 0.9617966939259756F + s2 * p;
  p = 2.8853900817779268F + s2 * p;
  return static_cast<float>(e) + s * p;
}

void computeRows(void* context, int part, int parts) {
  MandelbrotLayers& l = *static_cast<MandelbrotLayers*>(context);
  const int limit = l.maxIterations;
  uint32_t work = 0;
  for (int j = part; j < kHeight; j += parts) {
    const float ci = l.ci[j];
    for (int i = 0; i < kWidth; ++i) {
      const float cr = l.cr[i];
      float zr = 0, zi = 0, zr2 = 0, zi2 = 0;
      int n = 0;
      // Główna kardioida i duże koło leżą w zbiorze: bez iterowania.
      const float a = cr - 0.25F, ci2 = ci * ci, q = a * a + ci2, b = cr + 1.0F;
      if (q * (q + a) <= 0.25F * ci2 || b * b + ci2 <= 0.0625F) {
        n = limit;
      } else {
        // Wykrywanie okresowości: powrót dokładnie do zapamiętanego punktu oznacza, że ciąg będzie się
        // powtarzał bez końca, więc punkt jest w środku. Obrazu to nie zmienia.
        float seenR = 0, seenI = 0;
        int since = 0, period = 8;
        while (n < limit && zr2 + zi2 <= 256.0F) {
          zi = 2.0F * zr * zi + ci;
          zr = zr2 - zi2 + cr;
          zr2 = zr * zr;
          zi2 = zi * zi;
          ++n;
          ++work;
          if (zr == seenR && zi == seenI && zr2 + zi2 <= 256.0F) {
            n = limit;
            break;
          }
          if (++since == period) {
            since = 0;
            period *= 2;
            seenR = zr;
            seenI = zi;
          }
        }
      }
      l.steps[j * kWidth + i] = static_cast<uint16_t>(n);
      l.modulus[j * kWidth + i] = zr2 + zi2;
    }
  }
  l.work[part & 1] = work;
}

// Napis na prawie czarnej podkładce, żeby był czytelny na fraktalu.
void label(Canvas& frame, int x, int y, const std::string& text, Rgb c) {
  frame.rect(x - 1, y - 1, textWidth(text, kF3) + 2, 7, rgb(0x050505));
  drawText(frame, x, y, text, kF3, c);
}

std::string grouped(long value) {
  const std::string digits = std::to_string(value);
  std::string out;
  for (std::size_t i = 0; i < digits.size(); ++i) {
    if (i > 0 && (digits.size() - i) % 3 == 0) out += ' ';
    out += digits[i];
  }
  return out;
}

}  // namespace

MandelbrotView mandelbrotView(double seconds, int place) {
  if (!(seconds > 0)) seconds = 0;
  const double cycle = std::floor(seconds / kCycleSeconds);
  const double inCycle = seconds - cycle * kCycleSeconds;
  MandelbrotView v{};
  v.place = static_cast<int>((static_cast<int64_t>(cycle) + (place < 0 ? 0 : place)) % kMandelbrotPlaces);
  const Place& target = kPlaces[v.place];
  const double u = (inCycle < kZoomSeconds ? inCycle : kZoomSeconds) / kZoomSeconds;
  const double eased = u * u * (3 - 2 * u);  // łagodny start i hamowanie
  v.zoom = std::pow(kZoomEnd, eased);
  // Do x100 cel płynnie przesuwa się na środek ekranu, potem zoom idzie dokładnie w niego.
  const double away = 1 - std::log10(v.zoom) / 2;
  const double f = away > 0 ? away : 0;
  const double cx = target.x + (kStartX - target.x) * f / v.zoom;
  const double cy = target.y + (kStartY - target.y) * f / v.zoom;
  const double iterations = std::floor(60 + 45 * std::log2(v.zoom) + 0.5);
  v.maxIterations = iterations < 600 ? static_cast<int>(iterations) : 600;
  const double width = 3.2 / v.zoom, height = width * kHeight / kWidth;
  v.left = cx - width / 2;
  v.top = cy + height / 2;
  v.step = width / kWidth;
  return v;
}

std::size_t mandelbrotLayersSize() { return sizeof(MandelbrotLayers); }

MandelbrotLayers* createMandelbrotLayers(void* memory) {
  MandelbrotLayers* l = memory != nullptr ? new (memory) MandelbrotLayers() : new (std::nothrow) MandelbrotLayers();
  if (l != nullptr) buildPalettes(*l);
  return l;
}

void setMandelbrotRunner(MandelbrotLayers& layers, MandelbrotRunner runner) { layers.runner = runner; }

void drawMandelbrot(Canvas& frame, int64_t nowMs, int64_t screenMs, int place, int palette, MandelbrotLayers& l,
                    MandelbrotStats* stats) {
  const double seconds = static_cast<double>(screenMs > 0 ? screenMs : 0) / 1000;
  const MandelbrotView view = mandelbrotView(seconds, place);
  const bool same = l.valid && l.left == view.left && l.top == view.top && l.step == view.step &&
                    l.maxIterations == view.maxIterations;
  if (stats != nullptr) *stats = MandelbrotStats();
  if (!same) {  // w czasie postoju widok się nie zmienia i wystarczy przekolorować
    l.left = view.left, l.top = view.top, l.step = view.step;
    l.maxIterations = view.maxIterations;
    for (int i = 0; i < kWidth; ++i) l.cr[i] = static_cast<float>(view.left + (i + 0.5) * view.step);
    for (int j = 0; j < kHeight; ++j) l.ci[j] = static_cast<float>(view.top - (j + 0.5) * view.step);
    l.work[0] = l.work[1] = 0;
    if (l.runner != nullptr) l.runner(&computeRows, &l);
    else computeRows(&l, 0, 1);
    l.valid = true;
    if (stats != nullptr) {
      stats->computed = true;
      stats->iterations = l.work[0] + l.work[1];
    }
  }

  const Rgb* colors = l.palette[palette >= 0 && palette < kMandelbrotPalettes ? palette : 0];
  const float shift = static_cast<float>(seconds * 0.02);  // kolory powoli płyną
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const int n = l.steps[y * kWidth + x];
      if (n >= view.maxIterations) {
        frame.set(x, y, color::kBlack);
        continue;
      }
      // Gładkie kolorowanie: ułamkowa liczba kroków, potem kolor z palety w kółku.
      const float inner = log2Float(l.modulus[y * kWidth + x]) * 0.5F;
      const float smooth = static_cast<float>(n + 1) - log2Float(inner);
      float v = log2Float(smooth > 1.0F ? smooth : 1.0F) * 0.7F + shift;
      v = v - std::floor(v);
      int index = static_cast<int>(std::floor(v * static_cast<float>(kColors)));
      if (index >= kColors) index -= kColors;
      frame.set(x, y, colors[index]);
    }
  }

  label(frame, 1, 1, "MANDELBROT", rgb(0x7a7a7a));
  const std::string zoom = "X" + grouped(static_cast<long>(std::floor(view.zoom + 0.5)));
  label(frame, 127 - textWidth(zoom, kF3), 1, zoom, rgb(0xe6e6e6));
  label(frame, 1, 58, kPlaces[view.place].name, color::kAmber);
  const LocalTime now = toWarsaw(nowMs);
  const std::string clock{static_cast<char>('0' + now.hour / 10), static_cast<char>('0' + now.hour % 10), ':',
                          static_cast<char>('0' + now.minute / 10), static_cast<char>('0' + now.minute % 10)};
  label(frame, 127 - textWidth(clock, kF3), 58, clock, color::kBlue);
}

void drawMandelbrotScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const Settings& settings,
                          MandelbrotLayers& l) {
  if (!l.shown) {
    l.shown = true;
  } else if (screenMs < l.lastScreenMs) {
    ++l.shows;
  }
  l.lastScreenMs = screenMs;
  drawMandelbrot(frame, nowMs, screenMs, static_cast<int>(l.shows % kMandelbrotPlaces), settings.mandelbrotPalette, l);
}

}  // namespace tablica
