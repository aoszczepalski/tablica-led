// Model panelu, szacunek prądu i ekrany zastępcze.
#include <cmath>
#include <cstdlib>

#include "civil_time.h"
#include "framebuffer.h"
#include "panel_model.h"
#include "power_estimate.h"
#include "render.h"
#include "testing.h"

using namespace tablica;

namespace {

bool near(double a, double b, double tolerance = 1e-9) { return std::fabs(a - b) <= tolerance; }

int litPixels(const Canvas& c) {
  int n = 0;
  for (int i = 0; i < c.width() * c.height(); ++i) {
    if (c.data()[i] != color::kBlack) ++n;
  }
  return n;
}

}  // namespace

TEST(model_panelu_gamma) {
  CHECK(panelDuty(0, 8) == 0.0);
  CHECK(panelDuty(255, 8) == 1.0);
  CHECK(panelDuty(255, 4) == 1.0);
  for (int v = 1; v < 256; ++v) CHECK(panelDuty(static_cast<uint8_t>(v), 8) >= panelDuty(static_cast<uint8_t>(v - 1), 8));
  // Połowa wartości to około 19% światła (CIE 1931).
  CHECK(near(panelDuty(128, 8), 0.1857, 0.005));
  // Najciemniejsze kolory znikają przy małej głębi koloru.
  CHECK(panelDuty(0x1e, 8) > 0.0);
  CHECK(panelDuty(0x1e, 5) == 0.0);
}

TEST(podglad_na_monitorze) {
  CHECK(previewChannel(0, 8, 100) == 0);
  CHECK(previewChannel(255, 8, 100) == 255);
  CHECK(previewChannel(255, 8, 0) == 0);
  CHECK(previewChannel(255, 8, 200) == 255);
  // Przy pełnej jasności kolor na monitorze jest bliski kolorowi z makiety.
  for (int v = 40; v < 256; v += 5) {
    CHECK(std::abs(previewChannel(static_cast<uint8_t>(v), 8, 100) - v) <= 10);
  }
  // 25% światła to dla oka znacznie więcej niż 25% sygnału.
  CHECK(previewChannel(255, 8, 25) == 137);
}

TEST(prad_czerni_i_bieli) {
  static FrameBuffer fb;
  fb.clear();
  CHECK(near(estimateAmps(fb, 8, 100), 0.8));
  fb.rect(0, 0, 128, 64, rgb(0xffffff));
  CHECK(near(estimateAmps(fb, 8, 100), 16.8, 1e-6));
  CHECK(near(estimateAmps(fb, 8, 25), 4.8, 1e-6));
  CHECK(near(estimateAmps(fb, 8, 0), 0.8));
  fb.clear();
  fb.rect(0, 0, 64, 32, rgb(0xff0000));  // ćwierć ekranu, jeden kanał z trzech
  CHECK(near(estimateAmps(fb, 8, 100), 0.8 + 16.0 / 12.0, 1e-6));
}

TEST(dithering_4x4_zachowuje_srednia_i_czyste_kolory) {
  for (const int bits : {6, 8}) {
    const int max = (1 << bits) - 1;
    for (int v = 0; v < 256; ++v) {
      if (v < kDitherMinChannel) {  // ciemne kanaly bez ditheringu: ten sam kod w calym bloku
        for (int y = 0; y < 4; ++y) {
          for (int x = 0; x < 4; ++x) CHECK(ditheredCode(static_cast<uint8_t>(v), bits, x, y) == ditheredCode(static_cast<uint8_t>(v), bits, 0, 0));
        }
        continue;
      }
      double sum = 0;
      int prev = -1;
      for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
          const int code = ditheredCode(static_cast<uint8_t>(v), bits, x, y);
          CHECK(code >= 0 && code <= max);
          sum += code;
          // Kod nie rozjeżdża się o więcej niż 1 w obrębie bloku.
          if (prev >= 0) CHECK(std::abs(code - prev) <= 1);
          prev = code;
        }
      }
      // Średnia z bloku 4x4 to gamma przed obcięciem (z dokładnością do 1/16 kodu).
      const double lightness = v * 100.0 / 255.0;
      const double linear = lightness <= 8.0 ? lightness / 903.3 : std::pow((lightness + 16.0) / 116.0, 3.0);
      CHECK(near(sum / 16.0, linear * max, 1.0 / 16.0 + 1e-9) || sum / 16.0 >= max - 1.0 / 16.0);
    }
    for (int y = 0; y < 4; ++y) {
      for (int x = 0; x < 4; ++x) {
        CHECK(ditheredCode(0, bits, x, y) == 0 && ditheredCode(255, bits, x, y) == max);
        int last = 0;
        for (int v = 0; v < 256; ++v) {
          const int code = ditheredCode(static_cast<uint8_t>(v), bits, x, y);
          CHECK(code >= last);
          last = code;
        }
      }
    }
    // Biblioteka z NO_CIE1931 liczy (w*256 + 2^(shift-1) - 1) >> shift: po obcięciu wraca dokładnie ten kod.
    const int shift = 16 - bits;
    for (int code = 0; code <= max; ++code) {
      const int w = codeToPanelValue(code, bits);
      CHECK(((w * 256 + (1 << (shift - 1)) - 1) >> shift) == code);
    }
  }
  // Podgląd z ditheringiem: jedna wartość daje co najwyżej dwa sąsiednie poziomy, pełna biel i czerń bez szumu.
  CHECK(previewChannelDithered(255, 6, 100, 1, 2) == 255 && previewChannelDithered(0, 6, 100, 3, 3) == 0);
}

TEST(prad_i_ogranicznik_przy_6_bitach) {
  static FrameBuffer fb;
  // Gradient szarości (jak niebo i mapa): 6 bitów zmienia szacunek o ułamek procenta.
  for (int x = 0; x < 128; ++x) fb.rect(x, 0, 1, 64, rgb(static_cast<uint32_t>((x * 2) * 0x010101)));
  const double a8 = estimateAmps(fb, 8, 100), a6 = estimateAmps(fb, 6, 100);
  CHECK(std::fabs(a6 - a8) / a8 < 0.01);
  // Ciemny gradient (0..40): ciemne wartości spadają do zera, szacunek rośnie o mniej niż 10% w dół.
  for (int x = 0; x < 128; ++x) fb.rect(x, 0, 1, 64, rgb(static_cast<uint32_t>((x * 40 / 127) * 0x010101)));
  const double d8 = estimateAmps(fb, 8, 100) - 0.8, d6 = estimateAmps(fb, 6, 100) - 0.8;
  CHECK(d6 <= d8 && d6 > 0.9 * d8);
  // Ogranicznik przy 6 bitach dotrzymuje limitu na obu klatkach i na pełnej bieli (0,8 A + 16 A * jasność).
  fb.rect(0, 0, 128, 64, rgb(0xffffff));
  const double white = limitedBrightness(fb, 6, 100, 3.5);
  CHECK(near(white, 16.8, 1e-9) && estimateAmps(fb, 6, white) <= 3.5 + 1e-9);
  for (int x = 0; x < 128; ++x) fb.rect(x, 0, 1, 64, rgb(static_cast<uint32_t>((x * 2) * 0x010101)));
  const double ramp = limitedBrightness(fb, 6, 100, 3.5);
  CHECK(estimateAmps(fb, 6, ramp) <= 3.5 + 1e-9 && (ramp == 100 || estimateAmps(fb, 6, ramp + 0.1) > 3.5));
  // Kalibracja watomierzem dla 6 bitów odtwarza zmierzone prądy.
  const double gray = 17.0 * kSupplyEfficiency / 5;
  const PowerModel measured = calibratedPower(6.0, 17.0, 6);
  fb.clear(rgb(0x606060));
  CHECK(near(estimateAmps(fb, 6, 100, measured), gray, 1e-6));
}

TEST(ogranicznik_pradu) {
  static FrameBuffer fb;
  fb.clear();
  // Czerń i ciemne klatki zostają przy ustawionej jasności.
  CHECK(limitedBrightness(fb, 8, 100, 3.5) == 100);
  fb.rect(0, 0, 128, 64, rgb(0xffffff));
  // Pełna biel: 0,8 A + 16 A * jasność, więc w limicie mieści się 16,8%.
  const double white = limitedBrightness(fb, 8, 100, 3.5);
  CHECK(near(white, 16.8, 1e-9));
  CHECK(estimateAmps(fb, 8, white) <= 3.5);
  CHECK(estimateAmps(fb, 8, white + 0.1) > 3.5);
  // Jasność niższa od granicy nie jest podnoszona.
  CHECK(limitedBrightness(fb, 8, 10, 3.5) == 10);
  CHECK(limitedBrightness(fb, 8, 0, 3.5) == 0);
  // Limit poniżej poboru spoczynkowego: nic więcej nie da się zrobić niż zgasić diody.
  CHECK(limitedBrightness(fb, 8, 100, 0.5) == 0);
  // Kalibracja watomierzem: model odtwarza zmierzone prądy.
  const double idle = 6.0 * kSupplyEfficiency / 5, gray = 17.0 * kSupplyEfficiency / 5;
  const PowerModel measured = calibratedPower(6.0, 17.0, 8);
  fb.clear(rgb(0x606060));  // 0x60 = 96, wzór kalibracyjny
  CHECK(near(estimateAmps(fb, 8, 100, measured), gray, 1e-9));
  fb.clear();
  CHECK(near(estimateAmps(fb, 8, 100, measured), idle, 1e-9));
  // Bzdurne albo brakujące pomiary: model domyślny.
  for (const double black : {0.0, 40.0, 6.0}) CHECK(calibratedPower(black, 6.5, 8).fullWhiteAmps == 16.0);
  CHECK(calibratedPower(0, 0, 8).idleAmps == 0.8);
  // Model z większym prądem przyciemnia mocniej.
  fb.clear(rgb(0xffffff));
  PowerModel strong;
  strong.fullWhiteAmps = 22;
  CHECK(limitedBrightness(fb, 8, 100, 3.5, strong) < limitedBrightness(fb, 8, 100, 3.5));
  for (int bits = 4; bits <= 8; ++bits) {
    CHECK(estimateAmps(fb, bits, limitedBrightness(fb, bits, 100, 3.5)) <= 3.5);
  }
  Settings wrong;
  wrong.powerLimitAmps = 50;
  CHECK(sanitized(wrong).powerLimitAmps == 3.5);
  wrong.powerLimitAmps = 2.5;
  CHECK(sanitized(wrong).powerLimitAmps == 2.5);
}

TEST(wszystkie_ekrany_bez_danych_i_na_skrajnych_czasach) {
  static FrameBuffer fb;
  const Settings settings;
  const BoardData none;
  const int64_t now = fromWarsaw(2026, 12, 1, 15, 42);
  for (int i = 0; i < kScreenCount; ++i) {
    // Przed pierwszym pobraniem danych każdy ekran coś pokazuje.
    renderScreen(fb, static_cast<Screen>(i), now, 0, none, settings);
    if (static_cast<Screen>(i) != Screen::kDrawing && static_cast<Screen>(i) != Screen::kText) CHECK(litPixels(fb) > 150);  // rysunek bez płótna jest czarny
    // Skrajne czasy nie wychodzą poza bufor (sanitizer na Linuksie).
    renderScreen(fb, static_cast<Screen>(i), 0, -1000, none, settings);
    renderScreen(fb, static_cast<Screen>(i), fromWarsaw(2040, 12, 31, 23, 59), 9000000000000LL, none, settings);
  }
}

TEST(rysowanie_zaczyna_od_czystej_klatki) {
  static FrameBuffer a, b;
  const Settings settings;
  const int64_t now = fromWarsaw(2026, 12, 1, 22, 10);
  a.rect(0, 0, 128, 64, rgb(0xffffff));
  const BoardData none;
  renderScreen(a, Screen::kSky, now, 500, none, settings);
  renderScreen(b, Screen::kSky, now, 500, none, settings);
  for (int i = 0; i < kWidth * kHeight; ++i) {
    if (!CHECK(a.data()[i] == b.data()[i])) break;
  }
}

TEST(dithering_wylaczony_to_samo_zaokraglenie_bez_wzoru) {
  CHECK(ditheredCode(255, 6, 0, 0, false) == 63 && ditheredCode(0, 6, 1, 1, false) == 0);
  for (int v = 0; v < 256; ++v) {
    for (int y = 0; y < 4; ++y) {
      for (int x = 0; x < 4; ++x) {
        CHECK(ditheredCode(static_cast<uint8_t>(v), 6, x, y, false) == ditheredCode(static_cast<uint8_t>(v), 6, 0, 0, false));
      }
    }
  }
}
