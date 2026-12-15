// Rownomierny ruch paska na ekranach Notowania, WIG20 i MAG 7 (zadanie 1, 11.12.2026): wlasciciel widzial szarpanie
// na WIG20 i MAG 7. Przyczyna: te ekrany rysowaly 10 klatek/s, a pasek idzie 22 diody/s, wiec krok mial 2-3 diody
// naraz. Test odtwarza petle klatek tablicy (rysowanie z szumem czasu, sen z frameWaitMs, spoznienie obudzenia)
// przez 60 s i sprawdza polozenia paska w kolejnych klatkach.
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "civil_time.h"
#include "data_model.h"
#include "framebuffer.h"
#include "render.h"
#include "screens/day_screen.h"
#include "screens/spolki_screen.h"
#include "screens/text_screen.h"
#include "text.h"
#include "fonts/fonts_gen.h"
#include "spolki_data.h"
#include "strip_motion.h"
#include "testing.h"

using namespace tablica;

namespace {

std::string readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Prosty generator pseudolosowy (ten sam wynik na kazdej platformie).
uint32_t nextRandom(uint32_t& state) {
  state = state * 1664525u + 1013904223u;
  return state >> 8;
}

struct Result {
  int frames = 0;
  int steps0 = 0;
  int steps1 = 0;
  int stepsMore = 0;   // skoki o 2 diody i wiecej
  int64_t minGap = 1 << 30, maxGap = 0;  // odstep miedzy kolejnymi klatkami (ms)
  int64_t longestStill = 0;              // najdluzszy czas bez ruchu paska (ms)
};

// Petla klatek jak w firmware/src/tablica/main.cpp: renderScreen z zegarem animacji, potem sen do nastepnej diody.
template <typename OffsetFn, typename LengthFn>
Result runLoop(Screen screen, const BoardData& data, const Settings& settings, int64_t durationMs, OffsetFn offsetOf,
               LengthFn lengthOf) {
  static FrameBuffer frame;
  const int64_t base = fromWarsaw(2026, 12, 4, 12, 0);
  uint32_t rng = 12345;
  Result r;
  int64_t t = 0;  // zegar animacji, ms od wejscia na ekran
  int prevOffset = -1;
  int64_t prevT = -1, lastMoveT = 0;
  while (t <= durationMs) {
    renderScreen(frame, screen, base + t, t, data, settings, nullptr);
    const int offset = offsetOf();
    const int length = lengthOf();
    if (prevOffset >= 0 && length > 2) {
      const int step = ((offset - prevOffset) % length + length) % length;
      if (step == 0) ++r.steps0;
      else if (step == 1) ++r.steps1;
      else ++r.stepsMore;
      if (step != 0) {
        const int64_t still = t - lastMoveT;
        if (still > r.longestStill) r.longestStill = still;
        lastMoveT = t;
      }
    }
    if (prevT >= 0) {
      const int64_t gap = t - prevT;
      if (gap < r.minGap) r.minGap = gap;
      if (gap > r.maxGap) r.maxGap = gap;
    }
    ++r.frames;
    prevOffset = offset;
    prevT = t;
    // Koszt klatki 23-36 ms (pomiar z tablicy: WIG20 28 ms sr., 36 max), potem sen od chwili probkowania zegara.
    const int64_t spent = 23 + static_cast<int64_t>(nextRandom(rng) % 14);
    const int64_t wait = frameWaitMs(screen, settings, t);
    const int64_t sleep = wait > spent ? wait - spent : 1;
    const int64_t late = static_cast<int64_t>(nextRandom(rng) % 2);  // delay() budzi sie najwyzej 1 ms pozniej
    t += spent + sleep + late;
  }
  return r;
}

void checkEven(const Result& r, int speed, const char* name) {
  const int64_t period = 1000 / speed;  // 45 ms przy 22/s, 35 ms przy 28/s
  std::printf("  %s: %d klatek, kroki 0/1/2+: %d/%d/%d, odstep %lld-%lld ms, najdluzszy postoj %lld ms\n", name, r.frames, r.steps0, r.steps1,
              r.stepsMore, static_cast<long long>(r.minGap), static_cast<long long>(r.maxGap), static_cast<long long>(r.longestStill));
  CHECK(r.stepsMore == 0);                                  // bez skokow o 2 diody
  CHECK(r.steps0 * 100 <= r.frames);                        // zatrzymania: najwyzej 1% klatek (obudzenie 1 ms za wczesnie)
  CHECK(r.frames >= 60 * speed * 95 / 100);                 // pasek naprawde idzie z zadana predkoscia
  CHECK(r.frames <= 60 * speed * 105 / 100 + 2);
  CHECK(r.minGap >= 1);
  CHECK(r.maxGap <= period + 4);                            // rowne odstepy: najwyzej o kilka ms ponad okres
  CHECK(r.longestStill <= 2 * period + 6);                  // nigdy nie stoi dluzej niz jedna klatka
}

}  // namespace

TEST(pasek_notowan_idzie_rownym_krokiem_przez_60_s) {
  BoardData data;
  CHECK(parseBoardData(readFile("mock/dane.json"), data) == ParseStatus::kOk);
  data.generatedMs = fromWarsaw(2026, 12, 4, 12, 0) - 5 * kMinuteMs;
  Settings settings;
  const Result r = runLoop(Screen::kDay, data, settings, 60000, [] { return tickerOffsetNow(); },
                           [] { return tickerLengthNow(); });
  checkEven(r, kTickerSpeed, "Notowania");
}

TEST(pasek_wig20_i_mag7_ida_rownym_krokiem_przez_60_s) {
  SpolkiData spolki;
  CHECK(parseSpolki(readFile("mock/spolki.json"), spolki) == ParseStatus::kOk);
  BoardData data;
  data.spolki = &spolki;
  Settings settings;
  const Result wig = runLoop(Screen::kWig20, data, settings, 60000, [] { return spolkiStrip(false).offset(); },
                             [] { return spolkiStrip(false).length(); });
  checkEven(wig, kSpolkiTickerSpeed, "WIG20");
  const Result mag = runLoop(Screen::kMag7, data, settings, 60000, [] { return spolkiStrip(true).offset(); },
                             [] { return spolkiStrip(true).length(); });
  checkEven(mag, kSpolkiTickerSpeed, "MAG 7");
}

TEST(pasek_przy_pauzie_i_tempie_notowan_zachowuje_dawny_odstep_klatek) {
  Settings s;
  CHECK(frameWaitMs(Screen::kDay, s, 1000) <= 40);  // tempo 1x: granice diod
  s.tickerPaused = true;
  CHECK(frameWaitMs(Screen::kDay, s, 1000) == 33);
  s.tickerPaused = false;
  s.tickerSpeed = 2;
  CHECK(frameWaitMs(Screen::kDay, s, 1000) == 33);
  CHECK(frameWaitMs(Screen::kXmas, s, 1000) == 50);
  CHECK(frameWaitMs(Screen::kMandelbrot, s, 1000) == 50);
  CHECK(frameWaitMs(Screen::kMap, s, 1000) == 100);
}

TEST(sen_do_nastepnej_diody_trafia_w_granice_wzoru) {
  for (const int speed : {22, 28}) {
    for (int64_t ms = 0; ms < 5000; ++ms) {
      const int64_t wait = stripStepWaitMs(ms, speed);
      CHECK(wait >= 1);
      // Po tym czasie wzor daje o diode wiecej, a o milisekunde wczesniej jeszcze nie.
      CHECK((ms + wait) * speed / 1000 == ms * speed / 1000 + 1);
      CHECK(wait == 1 || (ms + wait - 1) * speed / 1000 == ms * speed / 1000);
    }
  }
}

// Własny napis na pasku (wspólny StripMotion, 12.12.2026): przez 60 s pętli klatek Notowań każda klatka to przesunięcie
// o 0 albo 1 diodę (porównanie obrazów), a położenie jest to samo co ze starego wzoru.
TEST(napis_na_pasku_idzie_o_jedna_diode_przez_60_s_i_zgodnie_ze_wzorem) {
  CustomText text;
  const char* long_text = "DLUGI WLASNY NAPIS KTORY SIE PRZEWIJA";
  for (int i = 0; long_text[i] != '\0'; ++i) text.text[i] = long_text[i];
  const Settings settings;
  static FrameBuffer now, before, reference;
  uint32_t rng = 7;
  int64_t t = 0;
  int frames = 0, moved = 0, jumps = 0, formulaDiff = 0;
  const int width = textWidth(text.text, kF5, 1);
  while (t <= 60000) {
    now.clear();
    drawStripText(now, t, text, kTickerSpeed);
    reference.clear();
    const int offset = static_cast<int>(t * kTickerSpeed / 1000 % (width + 128));
    drawText(reference, 128 - offset, 55, text.text, kF5, customColor(text.color), 1);
    bool same = frames > 0, shifted = frames > 0;
    for (int y = 53; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        formulaDiff += now.get(x, y) != reference.get(x, y);
        if (now.get(x, y) != before.get(x, y)) same = false;
        if (x < kWidth - 1 && now.get(x, y) != before.get(x + 1, y)) shifted = false;
      }
    }
    // Początek nowego okrążenia: napis wraca na prawą krawędź z pustego paska, obraz pusty w obu klatkach.
    if (frames > 0 && !same && !shifted) ++jumps;
    if (shifted && !same) ++moved;
    before.copy(now);
    ++frames;
    const int64_t spent = 23 + static_cast<int64_t>(nextRandom(rng) % 9);
    const int64_t wait = frameWaitMs(Screen::kDay, settings, t);
    t += spent + (wait > spent ? wait - spent : 1) + static_cast<int64_t>(nextRandom(rng) % 2);
  }
  std::printf("  napis: %d klatek, z ruchem %d, skoki %d\n", frames, moved, jumps);
  CHECK(jumps == 0);
  CHECK(formulaDiff == 0);
  CHECK(moved > frames / 2);
}
