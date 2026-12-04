// Test wytrzymałościowy rdzenia: plan doby w przyspieszonym czasie przez dwa okna po 14 dni (Sylwester oraz zmiana czasu
// 28.03.2027), z brakiem danych przez dobę, uszkodzonym i pustym dane.json, starymi danymi i nadpisaniami z pilota
// wygasającymi w trakcie. Sprawdza: brak awarii, stałą pamięć, poprawne przejścia ekranów i limit prądu w każdej klatce.
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <new>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "framebuffer.h"
#include "power_estimate.h"
#include "remote.h"
#include "render.h"
#include "scheduler.h"
#include "settings.h"
#include "testing.h"

// Licznik żywej pamięci (tylko dla tego programu testowego): każdy blok ma 16 bajtów nagłówka z rozmiarem.
namespace {
std::size_t liveBytes = 0;
constexpr std::size_t kHeader = 16;

void* allocate(std::size_t size) {
  void* raw = std::malloc(size + kHeader);
  if (raw == nullptr) std::abort();
  *static_cast<std::size_t*>(raw) = size;
  liveBytes += size;
  return static_cast<char*>(raw) + kHeader;
}

void release(void* p) {
  if (p == nullptr) return;
  void* raw = static_cast<char*>(p) - kHeader;
  liveBytes -= *static_cast<std::size_t*>(raw);
  std::free(raw);
}
}  // namespace

void* operator new(std::size_t size) { return allocate(size); }
void* operator new[](std::size_t size) { return allocate(size); }
// Warianty bez wyjatkow (np. std::stable_sort bierze bufor przez new(nothrow)): bez nich nowy i stary
// operator mieszalyby sie z operatorami kontroli pamieci i zwalnianie trafialoby w zly naglowek.
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return allocate(size); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return allocate(size); }
void operator delete(void* p, const std::nothrow_t&) noexcept { release(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { release(p); }
void operator delete(void* p) noexcept { release(p); }
void operator delete[](void* p) noexcept { release(p); }
void operator delete(void* p, std::size_t) noexcept { release(p); }
void operator delete[](void* p, std::size_t) noexcept { release(p); }

using namespace tablica;

namespace {

std::string mockText() {
  std::ifstream in("mock/dane.json", std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

struct Random {
  uint32_t state = 2463534242u;
  uint32_t next() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
  }
  int below(int n) { return static_cast<int>(next() % static_cast<uint32_t>(n)); }
};

// Niezależne od scheduler.cpp wyliczenie ekranu z planu doby (domyślny plan: dzień 7-22, mapa co 30 minut na 2).
Screen expectedPlanScreen(int64_t nowMs, const Schedule& p) {
  const LocalTime t = toWarsaw(nowMs);
  const int minute = t.hour * 60 + t.minute;
  if (minute >= p.dayStartMin && minute < p.nightStartMin) {
    if (minute % p.mapEveryMin < p.mapDayMin) return isHolidaySeason(t.month, t.day) ? Screen::kXmas : Screen::kMap;
    return Screen::kDay;
  }
  const int evening = t.day - (minute < p.dayStartMin ? 1 : 0);
  const int64_t nightStart = fromWarsaw(t.year, t.month, evening, p.nightStartMin / 60, p.nightStartMin % 60);
  const int64_t elapsed = (nowMs - nightStart) / kMinuteMs;  // prawdziwe minuty, także w noc zmiany czasu
  if (elapsed < p.skyIntroMin) return Screen::kSky;
  const int64_t r = (elapsed - p.skyIntroMin) % (p.solarMin + p.mapNightMin + p.skyMin + p.mapNightMin);
  if (r < p.solarMin) return Screen::kSolar;
  if (r < p.solarMin + p.mapNightMin) return Screen::kMap;
  if (r < p.solarMin + p.mapNightMin + p.skyMin) return Screen::kSky;
  return Screen::kMap;
}

// Różne wersje zepsutego pliku: żadna nie może zmienić ostatnich dobrych danych ani wywrócić programu.
void feedBrokenFiles(BoardData& board, const std::string& good, Random& rnd) {
  const std::size_t countries = board.countries.size();
  const bool loaded = board.loaded;
  std::string junk(200, '\0');
  for (char& c : junk) c = static_cast<char>(rnd.below(256));
  std::string deep(5000, '[');
  const std::string broken[] = {
      "",
      " ",
      "{",
      "null",
      "{\"wersja\":2}",
      "{\"wersja\":99,\"stopy\":[]}",
      good.substr(0, good.size() / 2),
      good.substr(0, 10),
      good + good,  // dwa pliki sklejone
      junk,
      deep,
      std::string("{\"wersja\":2,\"stopy\":\"nie lista\"}"),
  };
  int index = 0;
  for (const std::string& text : broken) {
    const ParseStatus status = parseBoardData(text, board);
    if (status == ParseStatus::kOk) std::printf("  zepsuty plik nr %d przyjety jako dane\n", index);
    CHECK(status != ParseStatus::kOk);
    CHECK(board.loaded == loaded && board.countries.size() == countries);
    ++index;
  }
}

struct Stats {
  int frames = 0;
  int manualFrames = 0;
  int noDataFrames = 0;
  int maxScreenChanges = 0;
  double worstAmpsOverLimit = -1e9;
};

// Jedno okno czasu o długości `days` dni od północy (czasu warszawskiego) dnia startDay.
void runWindow(int year, int month, int startDay, int days, Stats& stats, std::size_t* liveAfterWarmup) {
  Settings plan;
  plan.sunBrightness = false;  // ten test sprawdza jasność z planu doby; jasność według Słońca ma tests/test_slonce.cpp
  const Settings settings = sanitized(plan);
  const std::string good = mockText();
  CHECK(!good.empty());
  BoardData board;
  FrameBuffer frame;
  Remote remote;
  Random rnd;
  const int64_t start = fromWarsaw(year, month, startDay, 0, 0);
  const int64_t end = fromWarsaw(year, month, startDay + days, 0, 0);
  const int64_t step = 60 * 1000;  // plan sprawdzany co minutę
  const int renderEvery = 7;       // klatki rysowane co 7 minut (i przy każdej zmianie ekranu)
  int64_t lastDay = -1;
  Screen lastScreen = Screen::kDay;
  int64_t screenSince = start;
  int64_t nextCommand = start + 90 * kMinuteMs;
  int stepIndex = 0;

  for (int64_t now = start; now < end; now += step, ++stepIndex) {
    const LocalTime t = toWarsaw(now);
    const int dayIndex = static_cast<int>((now - start) / kDayMs);
    if (now / kDayMs != lastDay) {  // nowy dzień UTC: zmiana stanu danych
      lastDay = now / kDayMs;
      feedBrokenFiles(board, good, rnd);  // ostatnie dobre dane (albo żadne) muszą przetrwać zepsute pliki
      if (dayIndex % 7 == 2) {
        board = BoardData{};  // doba bez żadnych danych (np. po wyczyszczeniu pamięci)
      } else if (!board.loaded || dayIndex % 7 == 4) {
        CHECK(parseBoardData(good, board) == ParseStatus::kOk);  // dane z mocka są starsze niż tydzień
      }
      if (liveAfterWarmup != nullptr && dayIndex == 1 && *liveAfterWarmup == 0) *liveAfterWarmup = liveBytes;
    }

    // Pilot: losowe polecenia (także błędne), nadpisania wygasają same.
    if (now >= nextCommand) {
      nextCommand = now + (30 + rnd.below(180)) * kMinuteMs;
      Command c;
      c.kind = static_cast<CommandKind>(rnd.below(12));  // dwa ostatnie numery nie istnieją: ignorowane
      c.value = rnd.below(12) - 2;
      static const int kMinutes[] = {0, 15, 60, 5, 1, 99999};
      c.minutes = kMinutes[rnd.below(6)];
      if (static_cast<int>(c.kind) <= static_cast<int>(CommandKind::kF8Trial)) applyCommand(remote, c, now, settings);
    }
    expireRemote(remote, now);
    const Shown shown = resolve(remote, now, settings);

    // Plan: odcinek obejmuje chwilę, ekran zgadza się z niezależnym wyliczeniem.
    const Segment segment = segmentAt(now, settings.schedule);
    CHECK(segment.startMs <= now && now < segment.endMs);
    CHECK(shown.planned == segment.screen);
    if (!shown.manual) {
      CHECK(shown.screen == expectedPlanScreen(now, settings.schedule));
      double expected = brightnessAt(segment, now, settings) + remote.brightnessDelta;
      expected = expected < 0 ? 0 : (expected > 100 ? 100 : expected);
      CHECK(shown.brightness == (remote.blank ? 0.0 : expected));
    } else {
      CHECK(remote.screenSet && shown.screen == remote.screen && now < remote.untilMs);
      ++stats.manualFrames;
    }
    CHECK(shown.brightness >= 0 && shown.brightness <= 100);
    CHECK(!shown.blank || shown.brightness == 0);
    CHECK(!remote.screenSet || remote.untilMs == kUntilCancelled || now < remote.untilMs);
    if (t.hour >= 7 && t.hour < 22 && !shown.manual) {
      CHECK(shown.screen == Screen::kDay || shown.screen == Screen::kMap || shown.screen == Screen::kXmas);
    }

    const bool changed = stepIndex == 0 || shown.screen != lastScreen;
    if (changed) {
      lastScreen = shown.screen;
      screenSince = now;
    }
    if (!changed && stepIndex % renderEvery != 0) continue;

    // Klatka: rysowanie nie może się wywrócić, a limit prądu musi być dotrzymany (nawet bez danych).
    const Settings drawing = withRemote(settings, remote);
    renderScreen(frame, shown.screen, now, now - screenSince, board, drawing);
    const double limited =
        limitedBrightness(frame, settings.colorBits, shown.brightness, settings.powerLimitAmps, settings.power);
    const double amps = estimateAmps(frame, settings.colorBits, limited, settings.power);
    CHECK(limited >= 0 && limited <= shown.brightness + 1e-9);
    CHECK(amps <= settings.powerLimitAmps + 0.02);
    const double over = amps - settings.powerLimitAmps;
    if (over > stats.worstAmpsOverLimit) stats.worstAmpsOverLimit = over;
    ++stats.frames;
    if (!board.loaded) ++stats.noDataFrames;
  }
}

}  // namespace

TEST(wytrzymalosc_plan_doby_w_dwoch_oknach_po_14_dni) {
  Stats stats;
  std::size_t liveAfterWarmup = 0;
  // Sylwester i koniec sezonu świątecznego (6.01), potem zmiana czasu 28.03.2027 (doba 23-godzinna).
  runWindow(2026, 12, 25, 14, stats, &liveAfterWarmup);
  const std::size_t liveAfterFirst = liveBytes;
  runWindow(2027, 3, 22, 14, stats, nullptr);
  const std::size_t liveAfterSecond = liveBytes;

  CHECK(stats.frames > 5000);
  CHECK(stats.manualFrames > 0);   // nadpisania z pilota naprawdę się zdarzyły
  CHECK(stats.noDataFrames > 100);  // i doby bez danych też
  // Pamięć nie rośnie: po rozgrzewce (pierwsza doba) żywa pamięć może się różnić tylko o drobnicę.
  std::printf("  zywa pamiec: po rozgrzewce %zu B, po oknie 1 %zu B, po oknie 2 %zu B\n", liveAfterWarmup, liveAfterFirst, liveAfterSecond);
  CHECK(liveAfterWarmup != 0);
  CHECK(liveAfterFirst <= liveAfterWarmup + 65536);  // jednorazowe tablice ekranow pierwszy raz uzytych w oknie
  CHECK(liveAfterSecond <= liveAfterFirst + 4096);
  std::printf("  wytrzymalosc: %d klatek (w tym %d z nadpisaniem, %d bez danych), najwiekszy pobor %.2f A nad limitem\n",
              stats.frames, stats.manualFrames, stats.noDataFrames, stats.worstAmpsOverLimit);
}

TEST(wytrzymalosc_doby_ze_zmiana_czasu_maja_ciagly_plan) {
  const Settings settings = sanitized(Settings());
  struct Day {
    int year, month, day;
    int64_t hours;
  };
  // 28.03.2027 ma 23 godziny, 31.10.2027 ma 25, zwykła doba 24.
  const Day days[] = {{2027, 3, 27, 24}, {2027, 3, 28, 23}, {2027, 3, 29, 24}, {2027, 10, 30, 24},
                      {2027, 10, 31, 25}, {2027, 11, 1, 24}, {2026, 12, 31, 24}, {2027, 1, 1, 24}};
  for (const Day& d : days) {
    Segment parts[512];
    const int count = daySegments(d.year, d.month, d.day, settings.schedule, parts, 512);
    CHECK(count > 10 && count < 512);
    CHECK(parts[0].startMs == fromWarsaw(d.year, d.month, d.day, 0, 0));
    int64_t total = 0;
    for (int i = 0; i < count; ++i) {
      CHECK(parts[i].endMs > parts[i].startMs);                      // żadnego pustego odcinka
      if (i > 0) CHECK(parts[i].startMs == parts[i - 1].endMs);      // bez dziur i nakładania
      total += parts[i].endMs - parts[i].startMs;
    }
    CHECK(parts[count - 1].endMs == fromWarsaw(d.year, d.month, d.day + 1, 0, 0));
    CHECK(total == d.hours * 60 * kMinuteMs);
  }
}

TEST(wytrzymalosc_zepsute_i_puste_pliki_nie_zmieniaja_danych) {
  Random rnd;
  BoardData board;
  const std::string good = mockText();
  CHECK(parseBoardData(good, board) == ParseStatus::kOk && board.loaded);
  for (int i = 0; i < 20; ++i) feedBrokenFiles(board, good, rnd);
  // Przecięcie pliku w każdym miejscu (co 97 bajtów) też zostawia dane w spokoju.
  for (std::size_t n = 0; n < good.size(); n += 97) {
    const ParseStatus status = parseBoardData(std::string_view(good).substr(0, n), board);
    CHECK(status != ParseStatus::kOk);
    CHECK(board.loaded);
  }
  // I wciąż da się narysować wszystkie ekrany z tych danych.
  FrameBuffer frame;
  const Settings settings = sanitized(Settings());
  const int64_t now = fromWarsaw(2027, 1, 5, 12, 0);
  for (int s = 0; s < kScreenCount; ++s) renderScreen(frame, static_cast<Screen>(s), now, 1000, board, settings);
}

// Wiele kolejnych pobrań: dane.json parsowany do nowego obiektu i podmieniany (jak fetchTask w main.cpp). Po każdym
// obiegu żywa pamięć musi wrócić do tej samej wartości; wyciek na pobranie byłby tu widoczny.
TEST(pobieranie_50_razy_bez_wzrostu_pamieci) {
  const std::string text = mockText();
  CHECK(!text.empty());
  BoardData board;
  CHECK(parseBoardData(text, board) == ParseStatus::kOk);
  {
    std::unique_ptr<BoardData> warm(new BoardData());  // rozgrzewka: pierwsze obiegi mogą zająć pamięć na stałe
    CHECK(parseBoardData(text, *warm) == ParseStatus::kOk);
    board = std::move(*warm);
  }
  const std::size_t base = liveBytes;
  std::size_t worst = base;
  for (int i = 0; i < 50; ++i) {
    std::unique_ptr<BoardData> fresh(new BoardData());
    CHECK(parseBoardData(text, *fresh) == ParseStatus::kOk);
    board = std::move(*fresh);
    fresh.reset();
    if (liveBytes > worst) worst = liveBytes;
    CHECK(liveBytes == base);
  }
  std::printf("  pamiec zywa po pobraniu: %zu B, najwiecej %zu B\n", base, worst);
}
