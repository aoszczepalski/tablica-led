// Test wytrzymałościowy rdzenia: plan doby w przyspieszonym czasie przez dwa okna po 14 dni (Sylwester oraz zmiana czasu
// 28.03.2027), z brakiem danych przez dobę, uszkodzonym i pustym dane.json, starymi danymi i nadpisaniami z pilota
// wygasającymi w trakcie. Sprawdza: brak awarii, stałą pamięć, poprawne przejścia ekranów i limit prądu w każdej klatce.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <new>
#include <string>

#include "akt_pomoc.h"
#include "aktualizacja.h"
#include "alarmy_zapis.h"
#include "civil_time.h"
#include "data_model.h"
#include "framebuffer.h"
#include "heat_data.h"
#include "napis_zapis.h"
#include "pilot_odpowiedz.h"
#include "odpowiedz_http.h"
#include "plan_zapis.h"
#include "pliki_dodatkowe.h"
#include "pobieranie.h"
#include "power_estimate.h"
#include "remote.h"
#include "render.h"
#include "rys_pomoc.h"
#include "rysunki.h"
#include "samotest.h"
#include "scheduler.h"
#include "screens/alarm_banner.h"
#include "screens/text_screen.h"
#include "settings.h"
#include "tekst_pierscien.h"
#include "testing.h"
#include "user_plan.h"

// Licznik żywej pamięci (tylko dla tego programu testowego): każdy blok ma 16 bajtów nagłówka z rozmiarem.
namespace {
std::size_t liveBytes = 0;
std::size_t liveBlocks = 0;   // zywe alokacje
std::size_t totalAllocs = 0;  // wszystkie alokacje od startu programu
constexpr std::size_t kHeader = 16;
// Podział jak na tablicy (main.cpp): alokacje od progu trafiają do PSRAM, mniejsze zostają w pamięci wewnętrznej. Domyślny próg
// to 2048 B (setup: heap_caps_malloc_extmem_enable(2048)); na czas wczytywania pliku modelu ModelInPsram obniża go do 16 B.
std::size_t psramThreshold = 2048;
std::size_t liveInternal = 0, livePsram = 0, blocksInternal = 0, blocksPsram = 0;

void* allocate(std::size_t size) {
  void* raw = std::malloc(size + kHeader);
  if (raw == nullptr) std::abort();
  const bool psram = size >= psramThreshold;
  static_cast<std::size_t*>(raw)[0] = size;
  static_cast<std::size_t*>(raw)[1] = psram ? 1 : 0;
  liveBytes += size;
  ++liveBlocks;
  ++totalAllocs;
  (psram ? livePsram : liveInternal) += size;
  ++(psram ? blocksPsram : blocksInternal);
  return static_cast<char*>(raw) + kHeader;
}

void release(void* p) {
  if (p == nullptr) return;
  void* raw = static_cast<char*>(p) - kHeader;
  const std::size_t size = static_cast<std::size_t*>(raw)[0];
  const bool psram = static_cast<std::size_t*>(raw)[1] != 0;
  liveBytes -= size;
  --liveBlocks;
  (psram ? livePsram : liveInternal) -= size;
  --(psram ? blocksPsram : blocksInternal);
  std::free(raw);
}

// Odpowiednik ModelInPsram z firmware/src/tablica/main.cpp: w tym zakresie od 16 B w górę wszystko idzie do PSRAM.
struct ModelInPsram {
  ModelInPsram() { psramThreshold = 16; }
  ~ModelInPsram() { psramThreshold = 2048; }
};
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

// Niezależne od scheduler.cpp wyliczenie ekranu dla planu użytkownika z makePlanOwn(): dni robocze 6:00 NOTOWANIA z okienkami
// mapy, 12:00 niebo, 18:00 mapa, 22:00 cykl nocny (przed 6:00 ciąg nocy od 22:00 poprzedniego dnia); weekend cały dzień niebo.
Screen expectedOwnScreen(int64_t nowMs, const Schedule& p) {
  const LocalTime t = toWarsaw(nowMs);
  if (t.weekday >= 5) return Screen::kSky;
  const int minute = t.hour * 60 + t.minute;
  if (minute >= 6 * 60 && minute < 12 * 60) {
    if (minute % 30 < 2) return isHolidaySeason(t.month, t.day) ? Screen::kXmas : Screen::kMap;
    return Screen::kDay;
  }
  if (minute >= 12 * 60 && minute < 18 * 60) return Screen::kSky;
  if (minute >= 18 * 60 && minute < 22 * 60) return Screen::kMap;
  const int evening = t.day - (minute < 6 * 60 ? 1 : 0);
  const int64_t nightStart = fromWarsaw(t.year, t.month, evening, 22, 0);
  const int64_t elapsed = (nowMs - nightStart) / kMinuteMs;
  if (elapsed < p.skyIntroMin) return Screen::kSky;
  const int64_t r = (elapsed - p.skyIntroMin) % (p.solarMin + p.mapNightMin + p.skyMin + p.mapNightMin);
  if (r < p.solarMin) return Screen::kSolar;
  if (r < p.solarMin + p.mapNightMin) return Screen::kMap;
  if (r < p.solarMin + p.mapNightMin + p.skyMin) return Screen::kSky;
  return Screen::kMap;
}

UserPlan makePlanOwn() {
  UserPlan plan;
  plan.enabled = true;
  plan.count[0] = 4;
  plan.entries[0][0] = {6 * 4, 0, kPlanFlagMapWindows};
  plan.entries[0][1] = {12 * 4, 11, 0};
  plan.entries[0][2] = {18 * 4, 10, 0};
  plan.entries[0][3] = {22 * 4, kPlanCodeNight, 0};
  plan.count[1] = 1;
  plan.entries[1][0] = {0, 11, 0};
  return plan;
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
void runWindow(int year, int month, int startDay, int days, Stats& stats, std::size_t* liveAfterWarmup,
               const UserPlan* userPlan = nullptr) {
  Settings plan;
  if (userPlan != nullptr) plan.schedule.plan = *userPlan;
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
      CHECK(shown.screen == (userPlan != nullptr ? expectedOwnScreen(now, settings.schedule) : expectedPlanScreen(now, settings.schedule)));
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
    if (userPlan == nullptr && t.hour >= 7 && t.hour < 22 && !shown.manual) {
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

TEST(wytrzymalosc_plan_wlasny_uzytkownika_w_dwoch_oknach_po_14_dni) {
  const UserPlan own = makePlanOwn();
  CHECK(planValid(own));
  Stats stats;
  std::size_t liveAfterWarmup = 0;
  runWindow(2026, 12, 25, 14, stats, &liveAfterWarmup, &own);
  const std::size_t liveAfterFirst = liveBytes;
  runWindow(2027, 3, 22, 14, stats, nullptr, &own);
  runWindow(2027, 10, 25, 14, stats, nullptr, &own);  // doba 25-godzinna (31.10.2027)
  const std::size_t liveAfterThird = liveBytes;
  CHECK(stats.frames > 7000);
  CHECK(stats.manualFrames > 0 && stats.noDataFrames > 100);
  CHECK(liveAfterWarmup != 0 && liveAfterThird <= liveAfterFirst + 4096);
  std::printf("  plan wlasny: %d klatek, zywa pamiec po rozgrzewce %zu B, po oknie 1 %zu B, po oknie 3 %zu B, nad limitem %.2f A\n",
              stats.frames, liveAfterWarmup, liveAfterFirst, liveAfterThird, stats.worstAmpsOverLimit);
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

// ---------- heat mapy: plik heatmapy.json wczytywany wiele razy ----------
// Jak adoptExtra w main.cpp: nowy obiekt budowany pod ModelInPsram, podmiana, zwolnienie starego. Plik rozmiaru produkcyjnego
// (zmyslony, 7,6 KB: 170+65+131+14 kafelkow z `pipeline/testy/heatmapy/pelny_zmyslony.json`). Warunek wejscia do rdzenia: koszt w pamieci
// WEWNETRZNEJ ok. 0 (nie 12 KB jak przy podwajaniu wektorow), a w PSRAM tyle, ile kafelkow (18 B na kafelek) i nic ponad to.
TEST(heat_wczytywanie_50_razy_netto_zero_pamiec_wewnetrzna_okolo_zera) {
  std::ifstream in("pipeline/testy/heatmapy/pelny_zmyslony.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  CHECK(text.size() > 6000 && text.size() < 8192);
  std::unique_ptr<HeatBoards> held;
  const auto load = [&]() {
    std::unique_ptr<HeatBoards> fresh;
    {
      ModelInPsram inPsram;
      fresh.reset(new HeatBoards());
      CHECK(parseHeatBoards(text, *fresh) == ParseStatus::kOk);
    }
    held = std::move(fresh);  // stary obiekt zwalniany po podmianie
  };
  const std::size_t before_internal = liveInternal, before_psram = livePsram;  // reszta programu testowego ma swoje żywe bloki
  load();  // rozgrzewka
  const std::size_t baseInternal = liveInternal - before_internal, basePsram = livePsram - before_psram, baseBytes = liveBytes, baseBlocks = liveBlocks;
  std::size_t worstInternal = 0, worstPsram = 0;
  for (int i = 0; i < 50; ++i) {
    load();
    worstInternal = liveInternal - before_internal > worstInternal ? liveInternal - before_internal : worstInternal;
    worstPsram = livePsram - before_psram > worstPsram ? livePsram - before_psram : worstPsram;
    CHECK(liveBytes == baseBytes && liveBlocks == baseBlocks);
    CHECK(liveInternal - before_internal == baseInternal && livePsram - before_psram == basePsram);
  }
  std::size_t tiles = 0;
  for (const HeatBoard& b : held->boards) tiles += b.tiles.size();
  std::printf("  heat: %zu kafelkow, plik %zu B; trwale: wewnetrzna %zu B, PSRAM %zu B (%zu B na kafelek); szczyt przy podmianie: wewnetrzna %zu B, PSRAM %zu B\n",
              tiles, text.size(), baseInternal, basePsram, tiles ? basePsram / tiles : 0, worstInternal, worstPsram);
  CHECK(baseInternal == 0);                                     // pod ModelInPsram nic z modelu nie zostaje w pamieci wewnetrznej
  CHECK(basePsram <= tiles * sizeof(HeatTile) + 4 * sizeof(HeatBoard) + 64);  // dokladna rezerwacja, bez podwajania
  // Gdyby wczytywac bez ModelInPsram (prog 2048 B), wektory kafelkow (>= 2 KB) i tak ida do PSRAM; w wewnetrznej zostaje tylko reszta.
  held.reset();
  CHECK(liveBytes < baseBytes);
  {
    const std::size_t internal0 = liveInternal, psram0 = livePsram;
    std::unique_ptr<HeatBoards> plain(new HeatBoards());
    CHECK(parseHeatBoards(text, *plain) == ParseStatus::kOk);
    std::printf("  heat bez ModelInPsram (prog 2048 B): wewnetrzna %zu B, PSRAM %zu B\n", liveInternal - internal0, livePsram - psram0);
  }
}

// ---------- pilot: 500 zapytan o stan bez wzrostu pamieci ----------
// Ta sama sciezka, ktora dziala na tablicy (firmware/logika/pilot_odpowiedz): sprawdzenie zapytania, wartosci
// chwilowe, stan do pokazania (wypelniany co "sekunde" przez petle rysowania) i budowa JSON w stalym buforze.
// Nie da sie tu sprawdzic: sterty wewnetrznej ESP-IDF (fragmentacji), esp_http_server, lwIP i TLS.
namespace {

// Wypelnia stan tak, jak petla rysowania w main.cpp; dlugosci wierszy zmieniaja sie z numerem obiegu (jak na tablicy),
// a co 7. obieg jest najdluzszy, wiec po rozgrzewce kazdy napis ma juz pojemnosc na najdluzszy tekst.
std::string_view filler(char c, size_t length) {  // gotowe teksty: test sam nie alokuje przy wypelnianiu
  static const std::string text[4] = {std::string(400, 's'), std::string(400, 'm'), std::string(400, 'p'), std::string(400, 'h')};
  const size_t index = c == 's' ? 0 : c == 'm' ? 1 : c == 'p' ? 2 : 3;
  return std::string_view(text[index]).substr(0, length);
}

void fillLoopStatus(fw::PilotStatus& status, int tick) {
  status.recycle();
  status.version = "abc1234";
  status.slot = "app0";
  status.panelMode = "tryb 2, 6 bitow na kolor, 2 bufory";
  status.fetchTrace.assign(filler('h', static_cast<size_t>(60 + (tick % 7 == 0 ? 200 : tick % 5 * 20))));
  status.fetchFailure = tick % 3 == 0 ? "" : "blad polaczenia";
  status.tlsAllocStats = "wywolan 100, do PSRAM 90";
  status.screen = tick % 9;
  status.brightness = 40.5 + tick % 10;
  for (int i = 0; i < kChoiceEntries; ++i) status.choiceState[i] = (tick + i) % 3;
  const size_t longLine = tick % 7 == 0 ? 220 : static_cast<size_t>(80 + tick % 5 * 25);
  for (int i = 0; i < 5; ++i) status.stalls.push_back(filler('s', longLine));
  for (int i = 0; i < 18; ++i) status.memHistory.push_back(filler('m', longLine / 2));
  for (int i = 0; i < 12; ++i) status.memStages.push_back(filler('p', longLine / 2));
  for (int i = 0; i < 7; ++i) {
    char line[96];
    fw::taskStackLineInto(line, sizeof line, "zadanie", 4096 * (i + 1), static_cast<uint32_t>(2000 + tick * 3 + i));
    status.taskStacks.push_back(line);
  }
  for (int i = 0; i < 5; ++i) status.fetchHistory.push_back(filler('h', longLine));
  for (int i = 0; i < 6; ++i) {
    fw::ScreenTiming t;
    t.screen = i;
    t.frames = static_cast<uint32_t>(tick + 1);
    status.screenTimings.push_back(t);
  }
  if (tick % 10 == 0) {  // listy "wolne": odswiezane rzadziej, jak w main.cpp
    fw::QuarantineEntry q;
    q.name = "STOPA TR";
    q.hasValue = true;
    status.quarantine.clear();
    status.quarantine.push_back(q);
    status.spolkiDiag.clear();
    for (int i = 0; i < 6; ++i) status.spolkiDiag.push_back(filler('s', 90));
  }
}

fw::RequestVerdict oneRequest(fw::StatusBuffer& buffer, const fw::PilotAuth& auth, const char* cookie, const fw::LineList& crash,
                              const fw::LineList& memory, int i, const std::string** jsonOut) {
  fw::RequestVerdict verdict = fw::judgeRequest(auth, "192.168.1.50", "", false, cookie, false, true);
  if (verdict != fw::RequestVerdict::kOk) return verdict;
  fw::LiveFields live;
  live.nowMs = 1764670000000 + i * 1000;
  live.freeHeap = 200000 + static_cast<uint32_t>(i);
  live.minFreeInternal = 24000;
  live.wifiRssi = -60;
  live.ip = "192.168.1.50";
  live.serverRequests = static_cast<uint32_t>(i);
  live.uptimeS = 4000 + i;
  live.resetReason = "wlaczenie zasilania";
  live.crashLog = &crash;
  live.pilotMemory = &memory;
  *jsonOut = &buffer.build(live);
  return verdict;
}

}  // namespace

TEST(pilot_500_zapytan_o_stan_netto_zero_i_stale_bufory) {
  fw::StatusBuffer buffer;
  fw::PilotAuth auth;
  uint32_t random[4] = {1, 2, 3, 4};
  std::string token;
  const std::string pin = auth.beginPairing(1000, 123456);
  CHECK(auth.tryPin(pin, 2000, random, token) == fw::PairResult::kOk);
  const std::string cookie = "x=1; pilot=" + token;
  // Zle zapytania nie przechodza (ta sama funkcja, co na tablicy).
  CHECK(fw::judgeRequest(auth, "evil.example", "", false, cookie, false, true) == fw::RequestVerdict::kWrongHost);
  CHECK(fw::judgeRequest(auth, "192.168.1.50", "http://evil.example", true, cookie, true, true) == fw::RequestVerdict::kRejected);
  CHECK(fw::judgeRequest(auth, "192.168.1.50", "", false, "pilot=00", false, true) == fw::RequestVerdict::kNotPaired);

  fw::LineList crash;
  for (int i = 0; i < 10; ++i) crash.push_back(filler('s', 230));
  fw::LineList memory;
  for (int i = 0; i < 6; ++i) memory.push_back(filler('m', 100 + static_cast<size_t>(i) * 40));
  fw::PilotStatus loop;

  // Rozgrzewka: kazda lista i napis dostaje pojemnosc na najdluzszy tekst (obiegi z tick % 7 == 0).
  const std::string* json = nullptr;
  for (int i = 0; i < 70; ++i) {
    fillLoopStatus(loop, i);
    buffer.publish(loop);
    CHECK(oneRequest(buffer, auth, cookie.c_str(), crash, memory, i, &json) == fw::RequestVerdict::kOk);
  }
  const char* firstData = json->data();
  const std::size_t baseBytes = liveBytes, baseBlocks = liveBlocks;
  const std::size_t allocsBefore = totalAllocs;
  const uint32_t capacityBefore = buffer.stats().capacity;
  std::size_t worstBytes = baseBytes, worstBlocks = baseBlocks, requestAllocs = 0, loopAllocs = 0;
  for (int i = 70; i < 570; ++i) {
    if (i % 10 == 0) {  // petla rysowania co sekunde, zapytania co ok. 100 ms: 1 obieg na 10 zapytan
      const std::size_t a = totalAllocs;
      fillLoopStatus(loop, i);
      buffer.publish(loop);
      loopAllocs += totalAllocs - a;
    }
    const std::size_t a = totalAllocs;
    CHECK(oneRequest(buffer, auth, cookie.c_str(), crash, memory, i, &json) == fw::RequestVerdict::kOk);
    requestAllocs += totalAllocs - a;
    CHECK(json->data() == firstData);  // ten sam bufor, nie nowy napis
    if (i % 3 == 0) {  // rozwinięta Diagnostyka: druga odpowiedź z tego samego bufora, też bez alokacji
      const std::size_t b = totalAllocs;
      CHECK(buffer.buildDiagnostics(fw::LiveFields{}).data() == firstData);
      requestAllocs += totalAllocs - b;
    }
    if (liveBytes > worstBytes) worstBytes = liveBytes;
    if (liveBlocks > worstBlocks) worstBlocks = liveBlocks;
  }
  const fw::ResponseBufferStats stats = buffer.stats();
  std::printf("  500 zapytan: netto %lld B, zywych alokacji %lld, najwiecej w trakcie +%zu B i +%zu alokacji; "
              "alokacji w zapytaniach %zu, w obiegach petli %zu (razem %zu)\n",
              static_cast<long long>(liveBytes) - static_cast<long long>(baseBytes),
              static_cast<long long>(liveBlocks) - static_cast<long long>(baseBlocks), worstBytes - baseBytes, worstBlocks - baseBlocks,
              requestAllocs, loopAllocs, totalAllocs - allocsBefore);
  std::printf("  bufor odpowiedzi: pojemnosc %u B, szczyt odpowiedzi %u B, zmian pojemnosci %u, wiersze w rezerwie %u B\n",
              static_cast<unsigned>(stats.capacity), static_cast<unsigned>(stats.peakBytes),
              static_cast<unsigned>(stats.capacityChanges), static_cast<unsigned>(stats.linesReserved));
  CHECK(liveBytes == baseBytes);
  CHECK(liveBlocks == baseBlocks);
  CHECK(worstBlocks == baseBlocks);  // ani w trakcie nie rosnie liczba zywych alokacji
  CHECK(requestAllocs == 0);
  CHECK(loopAllocs == 0);
  CHECK(stats.capacity == capacityBefore && stats.capacity >= fw::kStatusJsonCapacity);
  CHECK(stats.capacityChanges == 0);
  CHECK(stats.peakBytes < fw::kStatusJsonCapacity);
  const std::string& diag = buffer.buildDiagnostics(fw::LiveFields{});
  CHECK(diag.find("\"pilotPamiec\":[") != std::string::npos && diag.find("bufor odpowiedzi stanu") != std::string::npos);
}

// Dla porownania: dawny sposob (nowy obiekt stanu co obieg, kopia do wspolnego stanu) alokuje na kazdy obieg dziesiatki
// blokow. Test pilnuje, ze licznik w ogole to widzi (inaczej wynik zerowy wyzej nic by nie dowodzil).
TEST(pilot_licznik_alokacji_widzi_dawny_sposob_budowania_stanu) {
  fw::PilotStatus shared;
  fw::PilotStatus loop;
  fillLoopStatus(loop, 0);
  shared = loop;
  const std::size_t before = totalAllocs;
  for (int i = 1; i <= 10; ++i) {
    fw::PilotStatus fresh;  // dawniej: lokalny obiekt w kazdym obiegu
    fillLoopStatus(fresh, i);
    shared = fresh;
  }
  const std::size_t perCycle = (totalAllocs - before) / 10;
  std::printf("  dawny sposob (nowy obiekt co obieg): %zu alokacji na obieg, nowy: 0\n", perCycle);
  CHECK(perCycle >= 20);
}

// ---------- plan doby: 500 zapytan GET /api/plan i 500 polecen plan bez wzrostu pamieci ----------
// Ta sama sciezka co w pilot_serwer.cpp: odpowiedz budowana w stalym buforze (planJsonInto), polecenie czytane z hex
// do obiektu na stosie (decodePlanHex) i wpisywane do Settings (zwykla kopia pol, bez alokacji).
TEST(plan_500_zapytan_i_polecen_netto_zero_bez_alokacji) {
  const UserPlan own = makePlanOwn();
  Settings settings;
  settings.schedule.plan = own;
  settings = sanitized(settings);
  ChoiceAvailability avail;
  avail.heatBoards = 4;
  avail.spolkiWig20 = 20;
  avail.spolkiMag7 = 7;
  avail.calendarEvents = 5;
  uint8_t payload[fw::kPlanPayloadMax];
  const size_t payloadSize = fw::encodePlanPayload(own, payload, sizeof payload);
  CHECK(payloadSize == 4 + 3 * 5);
  std::string hex;
  hex.reserve(fw::kPlanBodyMax);
  for (size_t i = 0; i < payloadSize; ++i) {
    static const char* digits = "0123456789abcdef";
    hex += digits[payload[i] >> 4];
    hex += digits[payload[i] & 15];
  }
  std::string json;
  json.reserve(fw::kPlanJsonCapacity);
  const char* firstData = json.data();
  for (int i = 0; i < 20; ++i) fw::planJsonInto(json, settings, i % 2 == 0, 1, 1764670000000LL, avail);  // rozgrzewka
  const std::size_t baseBytes = liveBytes, baseBlocks = liveBlocks, allocsBefore = totalAllocs;
  std::size_t worstBytes = baseBytes, worstBlocks = baseBlocks, maxJson = 0;
  for (int i = 0; i < 500; ++i) {
    fw::planJsonInto(json, settings, i % 2 == 0, static_cast<uint32_t>(i), 1764670000000LL + i * 60000LL, avail);
    CHECK(json.data() == firstData);
    if (json.size() > maxJson) maxJson = json.size();
    UserPlan decoded;
    CHECK(fw::decodePlanHex(hex, decoded) == fw::PlanDecode::kOk);
    settings.schedule.plan = decoded;  // jak applyPlan w pilot_serwer.cpp
    CHECK(planValid(settings.schedule.plan));
    const PlanMoment moment = planMomentAt(settings, 1764670000000LL + i * 60000LL, avail);
    CHECK(moment.endMs > moment.startMs);
    if (liveBytes > worstBytes) worstBytes = liveBytes;
    if (liveBlocks > worstBlocks) worstBlocks = liveBlocks;
  }
  std::printf("  plan, 500 zapytan i 500 polecen: netto %lld B, zywych alokacji %lld, najwiecej w trakcie +%zu B, alokacji razem %zu; "
              "najdluzsza odpowiedz %zu B z %zu B bufora\n",
              static_cast<long long>(liveBytes) - static_cast<long long>(baseBytes),
              static_cast<long long>(liveBlocks) - static_cast<long long>(baseBlocks), worstBytes - baseBytes,
              totalAllocs - allocsBefore, maxJson, fw::kPlanJsonCapacity);
  CHECK(liveBytes == baseBytes && liveBlocks == baseBlocks && worstBlocks == baseBlocks);
  CHECK(totalAllocs == allocsBefore);
  CHECK(maxJson < fw::kPlanJsonCapacity);
  // Najwiekszy plan (12 + 12 przedzialow): odpowiedz i podglad tez w stalym buforze, polecenie w limicie tresci.
  UserPlan big;
  big.enabled = true;
  big.count[0] = big.count[1] = 12;
  for (int k = 0; k < 2; ++k)
    for (int i = 0; i < 12; ++i) big.entries[k][i] = {static_cast<unsigned char>(i * 8), static_cast<unsigned char>(i % 2 == 0 ? 10 : 11), 0};
  CHECK(planValid(big));
  Settings bs;
  bs.schedule.plan = big;
  fw::planJsonInto(json, bs, true, 4000000000u, 1764670000000LL, avail);
  CHECK(json.data() == firstData && json.size() < fw::kPlanJsonCapacity);
  CHECK(fw::encodePlanPayload(big, payload, sizeof payload) * 2 <= fw::kPlanBodyMax);
  std::printf("  plan 12+12 przedzialow: odpowiedz %zu B, tresc polecenia %zu znakow, blob NVS %zu B\n", json.size(),
              fw::encodePlanPayload(big, payload, sizeof payload) * 2, static_cast<size_t>(fw::kPlanBlobMax));
  // Stan z dwoma polami planu mieści się w limicie (największy możliwy stan sprawdza test_wybor.cpp i test_wifi_sieci.cpp).
  fw::PilotStatus st;
  const size_t without = fw::statusJson(st).size();
  st.planOwn = true;
  st.planVersion = 4000000000u;
  std::printf("  pola planu w /api/stan: +%zu B\n", fw::statusJson(st).size() - without);
  CHECK(fw::statusJson(st).size() - without < 80);
}

// ---------- rysowanie (C11): 500 polecen /api/rysuj i cykle sesji bez wzrostu pamieci ----------
// Ta sama sciezka co w pilot_serwer.cpp: DrawingService (paczka, cofnij, ponow, wyczysc, zapis, otwarcie, lista). Duze bloki
// (plotno 24 576 B, kolejka 256 KB, bufor roboczy 8 KB, drugie plotno rysunku na stale) ida przez operator new i licznik
// uznaje je za PSRAM (>= 2048 B), tak jak prog PSRAM na tablicy. Warunek: pamiec WEWNETRZNA ani drgnie, w petli zero alokacji.
TEST(rysowanie_500_polecen_i_cykle_sesji_netto_zero_pamiec_wewnetrzna_bez_zmian) {
  static rystest::MemFiles mem;
  mem.reset();
  fw::DrawingService svc(mem);
  svc.refreshList();
  std::string json;
  json.reserve(fw::kDrawListJsonCapacity);
  const uint32_t owner = 0xA1B2C3D4u;
  const std::size_t internal0 = liveInternal, psram0 = livePsram, bytes0 = liveBytes, blocks0 = liveBlocks;
  CHECK(svc.start(owner, 0) == fw::DrawStatus::kOk);
  const std::size_t sessionInternal = liveInternal - internal0, sessionPsram = livePsram - psram0;
  CHECK(sessionInternal == 0);                                  // koszt pamieci wewnetrznej sesji: 0
  CHECK(sessionPsram == kDrawCanvasBytes + kDrawUndoBudget + kDrawWorkBytes);
  // Rysunek na stale: drugie plotno 24 KB w PSRAM, tez 0 w pamieci wewnetrznej.
  {
    uint8_t pkt[32];
    const uint8_t pt[2] = {30, 30};
    CHECK(svc.packet(owner, pkt, rystest::linePacket(pkt, 1, 1, 255, 0, 0, pt, 1), 10) == fw::DrawStatus::kOk);
    int slot = 0;
    CHECK(svc.save(owner, 0, "Start", 1700000000u, 20, &slot) == fw::DrawStatus::kOk && slot == 1);
    CHECK(svc.pin(1) == fw::DrawStatus::kOk);
  }
  const std::size_t pinnedPsram = livePsram - psram0 - sessionPsram;
  CHECK(liveInternal == internal0 && pinnedPsram == kDrawCanvasBytes);
  Random rng;
  uint16_t seq = 2;
  int64_t now = 1000;
  const std::size_t baseInternal = liveInternal, basePsram = livePsram, baseBytes = liveBytes, baseBlocks = liveBlocks;
  const std::size_t allocsBefore = totalAllocs;
  std::size_t worstInternal = 0, worstPsram = 0, ops = 0, saves = 0, opens = 0, lists = 0, maxList = 0;
  for (int i = 0; i < 500; ++i) {
    now += 100;  // 10 polecen na sekunde: pod limitem 20/s
    uint8_t pkt[256];
    size_t size;
    const int kind = rng.below(20);
    if (kind == 0) {
      size = rystest::simplePacket(pkt, 2, seq);
    } else if (kind == 1) {
      size = rystest::simplePacket(pkt, 3, seq);
    } else if (kind == 2) {
      size = rystest::simplePacket(pkt, 4, seq);
    } else {
      uint8_t pts[240];
      const int n = 1 + rng.below(120);
      for (int k = 0; k < n; ++k) {
        pts[2 * k] = static_cast<uint8_t>(rng.below(128));
        pts[2 * k + 1] = static_cast<uint8_t>(rng.below(64));
      }
      const uint8_t flags = static_cast<uint8_t>((rng.below(3) << 2) | (rng.below(8) == 0 ? 2 : 0) | (rng.below(4) == 0 ? 0 : 1));
      size = rystest::linePacket(pkt, seq, flags, static_cast<uint8_t>(rng.below(256)), static_cast<uint8_t>(rng.below(256)),
                                 static_cast<uint8_t>(rng.below(256)), pts, n);
    }
    CHECK(svc.packet(owner, pkt, size, now) == fw::DrawStatus::kOk);
    ++seq;
    ++ops;
    if (i % 50 == 25) {  // zapis i otwarcie (z kodowaniem i dekodowaniem strumieniowym) oraz lista
      int slot = 0;
      CHECK(svc.save(owner, 1 + rng.below(4), "Cykl", 1700000000u + static_cast<uint32_t>(i), now, &slot) == fw::DrawStatus::kOk);
      ++saves;
      CHECK(svc.open(owner, slot, now) == fw::DrawStatus::kOk);
      ++opens;
      svc.listJson(json);
      ++lists;
      if (json.size() > maxList) maxList = json.size();
    }
    if (liveInternal > worstInternal) worstInternal = liveInternal;
    if (livePsram > worstPsram) worstPsram = livePsram;
    CHECK(liveInternal == baseInternal && livePsram == basePsram && liveBytes == baseBytes && liveBlocks == baseBlocks);
  }
  std::printf("  rysowanie, 500 polecen (%zu paczek/cofniec, %zu zapisow, %zu otwarc, %zu list): netto %lld B, wewnetrzna %+lld B, PSRAM %+lld B, "
              "alokacji w petli %zu, najdluzsza lista %zu B z %zu B\n",
              ops, saves, opens, lists, static_cast<long long>(liveBytes) - static_cast<long long>(baseBytes),
              static_cast<long long>(liveInternal) - static_cast<long long>(baseInternal),
              static_cast<long long>(livePsram) - static_cast<long long>(basePsram), totalAllocs - allocsBefore, maxList,
              fw::kDrawListJsonCapacity);
  std::printf("  rysowanie, pamiec sesji: wewnetrzna %zu B, PSRAM %zu B (plotno %zu + kolejka %zu + bufor %zu), rysunek na stale w PSRAM %zu B\n",
              sessionInternal, sessionPsram, kDrawCanvasBytes, kDrawUndoBudget, kDrawWorkBytes, pinnedPsram);
  CHECK(totalAllocs == allocsBefore);            // zero alokacji w petli
  CHECK(worstInternal == baseInternal);          // pamiec wewnetrzna ani razu nie wzrosla
  CHECK(maxList < fw::kDrawListJsonCapacity);
  CHECK(svc.undoCount() <= kDrawUndoSteps && svc.sessionActive());
  // Cykl sesji: start, 100 polecen, stop (z autozapisem Szkicu), zwolnienie plotna: bloki wracaja do stanu sprzed sesji, 50 razy.
  svc.unpin();
  CHECK(svc.stop(owner, now, 5) == fw::DrawStatus::kOk);
  svc.tick(now, 5, false);
  CHECK(!svc.hasLiveCanvas() && liveInternal == internal0 && livePsram == psram0 && liveBytes == bytes0 && liveBlocks == blocks0);
  for (int cycle = 0; cycle < 50; ++cycle) {
    CHECK(svc.start(owner, now) == fw::DrawStatus::kOk);
    uint16_t s2 = 1;
    for (int k = 0; k < 100; ++k) {
      now += 100;
      uint8_t pkt[64];
      const uint8_t pts[4] = {static_cast<uint8_t>(rng.below(128)), static_cast<uint8_t>(rng.below(64)), static_cast<uint8_t>(rng.below(128)),
                              static_cast<uint8_t>(rng.below(64))};
      const size_t size = rystest::linePacket(pkt, s2++, 1, static_cast<uint8_t>(1 + rng.below(255)), 7, 9, pts, 2);
      CHECK(svc.packet(owner, pkt, size, now) == fw::DrawStatus::kOk);
    }
    CHECK(svc.stop(owner, now, 5) == fw::DrawStatus::kOk);
    svc.tick(now, 5, false);
    CHECK(liveInternal == internal0 && livePsram == psram0 && liveBytes == bytes0 && liveBlocks == blocks0);
  }
  std::printf("  rysowanie, 50 cykli sesji po 100 polecen: pamiec po cyklu wraca do stanu sprzed sesji (wewnetrzna %+lld B, PSRAM %+lld B)\n",
              static_cast<long long>(liveInternal) - static_cast<long long>(internal0), static_cast<long long>(livePsram) - static_cast<long long>(psram0));
}

// ---------- pobieranie: 200 cykli wszystkich plikow, netto zero w pamieci wewnetrznej ----------
// Jeden cykl to dokladnie to, co robi zadanie pobierania i petla rysowania na tablicy (main.cpp, siec.cpp): odpowiedzi
// HTTP zbierane kawalkami (BodyCollector), dane.json wczytywany do nowego obiektu pod ModelInPsram i podmieniany razem
// z przeniesieniem pogody, spolki.json, kalendarz.json i heatmapy.json przez te same funkcje oceny, plan pobran, wpisy
// Diagnostyki (pierscienie, stan petli, bufor pilota) i zbudowanie odpowiedzi stanu. Co 3. cykl serwer odpowiada 304.
// "Pamiec wewnetrzna" to tu alokacje ponizej progu PSRAM (2048 B, poza zakresem ModelInPsram). Nie da sie tu zmierzyc
// prawdziwego najwiekszego bloku sterty ESP-IDF, wiec pilnujemy jego warunku koniecznego: liczba i suma zywych
// alokacji wewnetrznych nie rosna (nic nowego nie zostaje miedzy starymi blokami) i szczyt chwilowy jest niewielki.
namespace {

std::string readFileText(const char* path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Odpowiedz serwera 200 w kawalkach po 1460 B (jak segment TCP), z naglowkami ETag i opcjonalnie Content-Length.
std::string receive(const std::string& body, std::size_t maxBody, bool withLength, const char* etag, bool* tooLong = nullptr) {
  fw::BodyCollector reply(maxBody);
  reply.header("ETag", etag);
  reply.header("X-RateLimit-Remaining", "4990");
  if (withLength) reply.header("Content-Length", std::to_string(body.size()));
  for (std::size_t at = 0; at < body.size(); at += 1460) {
    reply.data(body.data() + at, body.size() - at < 1460 ? body.size() - at : 1460);
  }
  CHECK(reply.rateRemaining == 4990);
  if (tooLong != nullptr) *tooLong = reply.tooLong;
  return std::move(reply.body);
}

struct FetchWorld {
  std::string dane = readFileText("mock/dane.json"), spolki = readFileText("mock/spolki.json"),
              calendar = readFileText("mock/kalendarz.json"), heat = readFileText("mock/heatmapy.json");
  BoardData board;
  std::unique_ptr<SpolkiData> spolkiHeld;
  std::unique_ptr<CalendarData> calendarHeld;
  std::unique_ptr<HeatBoards> heatHeld;
  fw::FetchQueue queue;
  fw::TextRing fetchHistory, memHistory;
  std::string fetchTrace, fetchFailure, etag;
  fw::StatusBuffer buffer;
  fw::PilotStatus loop;
  fw::LineList crash, memory;
  int cycle = 0;

  FetchWorld() {
    CHECK(!dane.empty() && !spolki.empty() && !calendar.empty() && !heat.empty());
    {
      ModelInPsram inPsram;  // jak setup(): rezerwacje Diagnostyki w PSRAM, raz
      fetchHistory.init(5, 256);
      memHistory.init(18, 200);
      fetchTrace.reserve(400);
      fetchFailure.reserve(500);
      loop.reserveDiagnostics();
    }
    for (int i = 0; i < 10; ++i) crash.push_back(filler('s', 230));
    for (int i = 0; i < 6; ++i) memory.push_back(filler('m', 100 + static_cast<std::size_t>(i) * 40));
    etag.assign("W/\"0123456789abcdef0123456789abcdef\"");
    CHECK(parseBoardData(dane, board) == ParseStatus::kOk);
  }

  // Jeden cykl: wszystkie cztery pliki. notModified: serwer odpowiada 304 (bez tresci).
  void run(bool notModified) {
    ++cycle;
    if (!notModified) {
      const std::string body = receive(dane, 200 * 1024, cycle % 2 == 0, etag.c_str());
      std::unique_ptr<BoardData> fresh;
      {
        ModelInPsram inPsram;
        fresh.reset(new BoardData());
        CHECK(parseBoardData(body, *fresh) == ParseStatus::kOk);
      }
      fresh->generatedMs = board.generatedMs + 20 * kMinuteMs;
      if (!std::isnan(fresh->weather.temp)) fresh->weather.observedMs = fresh->generatedMs;  // jak w parserze (tu czas pliku sztuczny)
      if (cycle % 4 == 0) fresh->weather = Weather();  // co 4. cykl nowy plik bez pogody: poprzednia zostaje
      {
        ModelInPsram inPsram;
        carryOverWeather(board.weather, fresh->generatedMs, fresh->weather);
      }
      fresh->heat = board.heat;
      fresh->spolki = board.spolki;
      fresh->calendar = board.calendar;
      board = std::move(*fresh);
    } else {
      fw::BodyCollector reply(200 * 1024);
      reply.header("etag", etag);
      CHECK(reply.body.empty());
    }
    // pliki dodatkowe: jak adoptExtra w main.cpp
    for (int f = 0; f < 3; ++f) {
      if (notModified && cycle % 2 == 0) continue;
      const std::string& text = f == 0 ? spolki : f == 1 ? calendar : heat;
      const std::string body = receive(text, fw::kExtraMaxBody, cycle % 2 == 1, etag.c_str());
      ModelInPsram inPsram;
      if (f == 0) {
        std::unique_ptr<SpolkiData> fresh(new SpolkiData());
        CHECK(fw::judgeSpolki(body, kNoTime, *fresh) == fw::LoadVerdict::kAccepted);
        spolkiHeld = std::move(fresh);
        board.spolki = spolkiHeld.get();
      } else if (f == 1) {
        std::unique_ptr<CalendarData> fresh(new CalendarData());
        CHECK(fw::judgeCalendar(body, kNoTime, *fresh) == fw::LoadVerdict::kAccepted);
        calendarHeld = std::move(fresh);
        board.calendar = calendarHeld.get();
      } else {
        std::unique_ptr<HeatBoards> fresh(new HeatBoards());
        CHECK(fw::judgeHeat(body, kNoTime, *fresh) == fw::LoadVerdict::kAccepted);
        heatHeld = std::move(fresh);
        board.heat = heatHeld.get();
      }
    }
    const int64_t now = 1764670000000 + static_cast<int64_t>(cycle) * 1800000;
    for (int f = 0; f < fw::kExtraFiles; ++f) {
      queue.extras().answered(static_cast<fw::ExtraFile>(f), notModified ? fw::FileResult::kNotModified : fw::FileResult::kNew,
                              notModified ? 304 : 200, 5900, now, now - 600000, nullptr);
    }
    // Diagnostyka: wpis o pobraniu, historia pamieci, napisy ostatniego pobrania, stan petli, bufor pilota
    char line[240];
    fw::FetchTrace trace;
    trace.valid = true;
    trace.before = {40000, 24000, 14000};
    trace.during = {29000, 9000, 14000};
    trace.after = {39000 - static_cast<uint32_t>(cycle % 3) * 100, 24000, 14000};
    fetchTrace.assign(fw::describeHeapTrace(trace));
    snprintf(line, sizeof line, "%d s od startu: wynik %d, WiFi %u, czas %u, pobranie %u, parsowanie %u, zapis %u ms; po pobraniu wolne %u KB",
             cycle * 1800, notModified ? 2 : 1, 900u + static_cast<unsigned>(cycle % 7), 300u, 1500u, 40u, 120u, 31u);
    fetchHistory.push(line);
    if (cycle % 3 == 0) {
      snprintf(line, sizeof line, "%d min od startu: %u KB / %u KB / %u / %u (najmniej 14 KB)", cycle * 30, 31u, 21u,
               600u + static_cast<unsigned>(cycle % 40), 25u);
      memHistory.push(line);
    }
    fetchFailure.assign(cycle % 5 == 0 ? "HTTP 503 (odpowiedz: blad); pamiec wewnetrzna wolna 31 KB, najwiekszy blok 21 KB" : "");
    loop.recycle();
    loop.version = "abc1234";
    loop.fetchTrace = fetchTrace;
    loop.fetchFailure = fetchFailure;
    for (std::size_t i = 0; i < world_size(fetchHistory); ++i) loop.fetchHistory.push_back(fetchHistory.at(i));
    for (std::size_t i = 0; i < world_size(memHistory); ++i) loop.memHistory.push_back(memHistory.at(i));
    buffer.publish(loop);
  }

  static std::size_t world_size(const fw::TextRing& ring) { return ring.size(); }
};

}  // namespace

TEST(pobieranie_200_cykli_wszystkich_plikow_netto_zero_w_pamieci_wewnetrznej) {
  static FetchWorld world;  // statyczny: jego pamiec nie wchodzi do pomiaru innych testow
  fw::PilotAuth auth;
  uint32_t random[4] = {1, 2, 3, 4};
  std::string token;
  const std::string pin = auth.beginPairing(1000, 123456);
  CHECK(auth.tryPin(pin, 2000, random, token) == fw::PairResult::kOk);
  const std::string cookie = "x=1; pilot=" + token;
  const std::string* json = nullptr;
  // Rozgrzewka: pelne pierscienie (18 wpisow historii pamieci), pojemnosci napisow, pierwsze obiegi bufora.
  for (int i = 0; i < 60; ++i) {
    world.run(i % 3 == 2);
    CHECK(oneRequest(world.buffer, auth, cookie.c_str(), world.crash, world.memory, i, &json) == fw::RequestVerdict::kOk);
  }
  const std::size_t baseInternal = liveInternal, baseBlocksInternal = blocksInternal;
  const std::size_t basePsram = livePsram;
  std::size_t peakInternal = baseInternal, peakBlocks = baseBlocksInternal;
  const std::size_t ringBytes = world.fetchHistory.capacityBytes() + world.memHistory.capacityBytes();
  for (int i = 60; i < 260; ++i) {  // 200 cykli
    world.run(i % 3 == 2);
    CHECK(oneRequest(world.buffer, auth, cookie.c_str(), world.crash, world.memory, i, &json) == fw::RequestVerdict::kOk);
    if (liveInternal > peakInternal) peakInternal = liveInternal;
    if (blocksInternal > peakBlocks) peakBlocks = blocksInternal;
    // Bez wzrostu. Nie "rowno": na g++ (jak na plytce) krotkie napisy powyzej 15 znakow maja wlasny blok i przy zmianie
    // tresci blok bywa o kilka bajtow mniejszy (CI: -6 B przy tej samej liczbie blokow). Spadek w dol to nie wyciek.
    CHECK(liveInternal <= baseInternal && liveInternal + 64 >= baseInternal);
    CHECK(blocksInternal == baseBlocksInternal);  // i zadnego nowego bloku miedzy starymi (liczba)
    CHECK(livePsram + 1024 >= basePsram && livePsram <= basePsram + 1024);  // PSRAM tez bez trendu (wahania o rozmiar napisow)
  }
  std::printf("  200 cykli: wewnetrzna netto %lld B (bloki %lld), po cyklu najwiecej +%zu B (+%zu blokow); PSRAM netto %lld B; pierscienie %zu B\n",
              static_cast<long long>(liveInternal) - static_cast<long long>(baseInternal),
              static_cast<long long>(blocksInternal) - static_cast<long long>(baseBlocksInternal), peakInternal - baseInternal,
              peakBlocks - baseBlocksInternal, static_cast<long long>(livePsram) - static_cast<long long>(basePsram), ringBytes);
  CHECK(world.fetchHistory.capacityBytes() + world.memHistory.capacityBytes() == ringBytes);  // pojemnosci slotow stale
  CHECK(world.fetchHistory.size() == 5 && world.memHistory.size() == 18);
  CHECK(world.board.weather.observedMs != kNoTime && !std::isnan(world.board.weather.temp));  // pogoda przetrwala braki
}

// Dla porownania: zbieranie odpowiedzi "po staremu" (append od pustego napisu) daje wiele malych realokacji w pamieci
// wewnetrznej, czego BodyCollector nie robi. Test pilnuje, ze pomiar to widzi.
TEST(pobieranie_dawne_zbieranie_tresci_rozdrabnialo_pamiec_wewnetrzna) {
  const std::string text = readFileText("mock/spolki.json");
  CHECK(text.size() > 4000);
  std::size_t oldAllocs = 0, newAllocs = 0, oldInternal = 0, newInternal = 0;
  {
    std::string body;
    const std::size_t start = totalAllocs, startInternal = blocksInternal;
    for (std::size_t at = 0; at < text.size(); at += 1460) body.append(text, at, 1460);
    oldAllocs = totalAllocs - start;
    oldInternal = blocksInternal - startInternal;  // zywe po zakonczeniu: 0 (PSRAM), wiec liczymy alokacje
  }
  {
    const std::size_t start = totalAllocs;
    fw::BodyCollector reply(fw::kExtraMaxBody);
    reply.header("Content-Length", std::to_string(text.size()));
    for (std::size_t at = 0; at < text.size(); at += 1460) reply.data(text.data() + at, text.size() - at < 1460 ? text.size() - at : 1460);
    newAllocs = totalAllocs - start;
    CHECK(reply.body == text);
  }
  (void)oldInternal;
  (void)newInternal;
  std::printf("  zbieranie tresci %zu B: dawniej %zu alokacji, teraz %zu\n", text.size(), oldAllocs, newAllocs);
  CHECK(oldAllocs >= 3 && newAllocs <= 2);
}

TEST(pobieranie_zbieranie_tresci_naglowki_limit_i_brak_dlugosci) {
  fw::BodyCollector a(1000);
  a.header("CONTENT-LENGTH", "5000");  // zapowiedz ponad limit
  CHECK(a.tooLong);
  fw::BodyCollector b(1000);
  b.header("etag", "W/\"x\"");
  b.header("X-RateLimit-Remaining", "0");
  b.data("abc", 3);
  b.data("def", 3);
  CHECK(b.body == "abcdef" && b.etag == "W/\"x\"" && b.rateRemaining == 0 && !b.tooLong && b.body.capacity() >= 1000);
  fw::BodyCollector c(10);
  c.data("0123456", 7);
  c.data("789ABC", 6);
  CHECK(c.tooLong && c.body == "0123456");
  bool tooLong = false;
  CHECK(receive(std::string(3000, 'x'), 2000, false, "e", &tooLong).size() <= 2000 && tooLong);
}

TEST(pierscien_tekstu_nie_alokuje_po_init_i_ciecie_utf8) {
  fw::TextRing ring;
  ring.init(3, 10);
  const std::size_t capacity = ring.capacityBytes();
  const std::size_t allocs = totalAllocs;
  for (int i = 0; i < 100; ++i) ring.push("zażółć gęślą jaźń");
  CHECK(totalAllocs == allocs);
  CHECK(ring.capacityBytes() == capacity && ring.size() == 3 && ring.total() == 100);
  // tekst skrocony do 10 B nie konczy sie w polowie znaku wielobajtowego
  for (std::size_t i = 0; i < ring.size(); ++i) {
    const std::string& s = ring.at(i);
    CHECK(s.size() <= 10 && !s.empty());
    CHECK((static_cast<unsigned char>(s.back()) & 0xC0) != 0xC0);  // nie zostal sam bajt wiodacy
  }
  ring.push("a");
  ring.push("b");
  ring.push("c");
  CHECK(ring.at(0) == "a" && ring.at(1) == "b" && ring.at(2) == "c");
}

TEST(wiersze_stanu_po_rezerwacji_nie_rosna_i_skracaja_dlugie) {
  fw::PilotStatus status;
  status.reserveDiagnostics();
  const std::size_t reserved = status.memHistory.reservedBytes() + status.fetchHistory.reservedBytes();
  const std::size_t allocs = totalAllocs;
  for (int round = 0; round < 50; ++round) {
    status.recycle();
    status.memHistory.push_back(filler('m', 400));  // ponad dlugosc wiersza: skrocone, bez nowych alokacji
    for (int i = 1; i < 18; ++i) status.memHistory.push_back(filler('m', 190));
    for (int i = 0; i < 5; ++i) status.fetchHistory.push_back(filler('h', 250));
  }
  CHECK(totalAllocs == allocs);
  CHECK(status.memHistory.reservedBytes() + status.fetchHistory.reservedBytes() == reserved);
  CHECK(status.memHistory[0].size() <= 200);
}

// ---------- C5: 500 polecen napisu i odliczan bez wzrostu pamieci ----------
// Ta sama sciezka co w pilot_serwer.cpp: polecenie czytane z adresu do struktur o stalym rozmiarze, blob do NVS na
// stosie, napis na pasku przez core/remote, rysowanie ekranu bez sterty. Nie da sie tu sprawdzic: NVS i serwera HTTP.
TEST(napis_500_polecen_netto_zero_bez_alokacji) {
  const int64_t now = 1796641200000LL;  // 7.12.2026 przed poludniem
  CustomContent content;
  Settings settings;
  Remote remote;
  static FrameBuffer frame;
  std::string json;
  json.reserve(1024);
  const char* queries[] = {"c=napis&kol=1&t=OBIAD%20NA%20STOLE%2C%20ZAPRASZAM%20WSZYSTKICH",
                           "c=odlicz&n=0&t=SWIETA&d=20261224&kol=0&pasek=1", "c=odlicz&n=1&t=URLOP%20W%20GORACH&d=20270215&kol=2",
                           "c=odlicz&n=2&t=ZLE&d=20200101", "c=odliczkasuj&n=1", "c=napis&t=zle", "c=napiskasuj", "c=jasniej"};
  int changes = 0;
  const auto once = [&](int i) {
    const char* error = "";
    const fw::ContentChange change = fw::applyContentCommand(queries[i % 8], now, content, error);
    uint8_t text[fw::kTextBlobMax] = {};
    uint8_t list[fw::kCountdownBlobMax] = {};
    if (change == fw::ContentChange::kText) changes += fw::encodeTextBlob(content.text, text, sizeof text) > 0 ? 1 : 0;
    if (change == fw::ContentChange::kCountdowns) changes += fw::encodeCountdownBlob(content, list, sizeof list) > 0 ? 1 : 0;
    settings.custom = content;
    Command strip;
    strip.kind = CommandKind::kTextStrip;
    strip.minutes = i % 2 == 0 ? 60 : 0;
    applyCommand(remote, strip, now, settings);
    json.clear();
    fw::appendContentStatus(json, content, remote.textStripUntilMs, now);
    drawTextScreen(frame, now, static_cast<int64_t>(i) * 1000, settings.custom, now + 60000);
    drawStripText(frame, static_cast<int64_t>(i) * 100, settings.custom.text, 28);
    drawStripCountdowns(frame, 0, 55, now, settings.custom);
  };
  for (int i = 0; i < 16; ++i) once(i);  // rozgrzewka
  const std::size_t baseBytes = liveBytes, baseBlocks = liveBlocks, allocsBefore = totalAllocs, internal0 = liveInternal;
  for (int i = 16; i < 516; ++i) once(i);
  std::printf("  napis i odliczania, 500 polecen: netto %lld B, wewnetrzna %+lld B, alokacji razem %zu\n",
              static_cast<long long>(liveBytes) - static_cast<long long>(baseBytes),
              static_cast<long long>(liveInternal) - static_cast<long long>(internal0), totalAllocs - allocsBefore);
  CHECK(liveBytes <= baseBytes && liveBlocks <= baseBlocks && liveInternal <= internal0);
  CHECK(totalAllocs == allocsBefore);
  CHECK(changes > 0);
}

// ---------- C6: 500 polecen alarmow i 100 kolejnych plikow bez wzrostu pamieci ----------
// Ta sama sciezka co na tablicy: polecenie z adresu, ocena progow z modelu danych, banery, pola stanu, odpowiedz
// /api/alarmy w zarezerwowanym buforze, blob do NVS na stosie, rysowanie banera. Nie da sie tu sprawdzic: NVS i HTTP.
TEST(alarmy_500_polecen_i_100_plikow_netto_zero_bez_alokacji) {
  BoardData data;
  data.mock = true;
  for (int i = 0; i < kAlarmItems; ++i) {
    TickerItem item;
    item.name = kAlarmNames[i];
    item.value = 100.0 + i;
    data.ticker.push_back(item);
  }
  AlarmConfig config;
  AlarmState state;
  static AlarmBanners banners;
  fw::AlarmStatus status;
  static FrameBuffer frame;
  std::string json, fields;
  json.reserve(fw::kAlarmJsonCapacity);
  fields.reserve(2048);
  const char* firstData = json.data();
  const char* queries[] = {"c=alarm&n=0&g=101&d=99&zap=1", "c=alarm&n=11&g=112.5&d=&zap=0", "c=alarm&n=19&g=&d=118",
                           "c=alarm&n=5&g=1&d=2", "c=alarmkasuj&n=0", "c=alarmusun&n=11", "c=alarm&n=99&g=1", "c=jasniej"};
  int64_t now = 1796641200000LL;
  int shown = 0;
  const auto once = [&](int i) {
    if (i % 5 == 0) {  // nowy plik: ceny chodza w gore i w dol przez progi
      now += 15 * 60000LL;
      data.generatedMs = now;
      for (int k = 0; k < kAlarmItems; ++k) data.ticker[static_cast<size_t>(k)].value = 100.0 + k + ((i / 5) % 4 < 2 ? 3.0 : -3.0);
    }
    const char* error = "";
    if (fw::applyAlarmCommand(queries[i % 8], config, state, error) == fw::AlarmCommand::kSave) {
      uint8_t blob[fw::kAlarmBlobMax] = {};
      fw::encodeAlarmBlob(config, blob, sizeof blob);
    }
    evaluateAlarms(data, config, state, now);
    alarmBanners(config, state, banners);
    shown += banners.count;
    fw::fillAlarmStatus(config, state, status);
    fields.clear();
    fw::appendAlarmStatus(fields, status);
    fw::alarmsJsonInto(json, config, state);
    drawAlarmBanner(frame, static_cast<int64_t>(i) * 700, banners);
  };
  for (int i = 0; i < 40; ++i) once(i);  // rozgrzewka
  const std::size_t baseBytes = liveBytes, baseBlocks = liveBlocks, allocsBefore = totalAllocs, internal0 = liveInternal;
  for (int i = 40; i < 540; ++i) once(i);
  std::printf("  alarmy, 500 polecen i 100 plikow: netto %lld B, wewnetrzna %+lld B, alokacji razem %zu, banerow razem %d\n",
              static_cast<long long>(liveBytes) - static_cast<long long>(baseBytes),
              static_cast<long long>(liveInternal) - static_cast<long long>(internal0), totalAllocs - allocsBefore, shown);
  CHECK(liveBytes <= baseBytes && liveBlocks <= baseBlocks && liveInternal <= internal0);
  CHECK(totalAllocs == allocsBefore);
  CHECK(shown > 0 && json.data() == firstData);
}

// ---------- C2: 500 polecen aktualizacji z pelnymi przebiegami bez wzrostu pamieci ----------
// Ta sama sciezka co na tablicy: polecenie z adresu, stan, przebieg (sprawdzenie, instalacje udane, zle sumy, zerwana siec,
// za malo pamieci, przerwania) i odpowiedz /api/akt w zarezerwowanym buforze. Parser wersja.json alokuje chwilowo, wiec
// warunkiem jest netto zero. Nie da sie tu sprawdzic: esp_http_client, TLS i esp_ota_* (pamiec tylko na sprzecie).
TEST(aktualizacja_500_polecen_netto_zero_bez_wzrostu_pamieci) {
  static akt_test::FakePort port;
  port.imageSize = 12000;
  fw::UpdateController controller;
  std::string json;
  json.reserve(fw::kOtaJsonCapacity);
  const char* firstData = json.data();
  int installs = 0, restarts = 0, failures = 0;
  int64_t number = 100;
  const auto once = [&](int i) {
    port.now += 11 * 60000LL;  // za wszystkimi przerwami miedzy probami
    const int scenario = i % 5;
    port.corruptAt = scenario == 1 ? 6000u : 0xffffffffu;
    port.dropAt = scenario == 2 ? 5000u : 0xffffffffu;
    port.block = scenario == 3 ? 1000u : 40000u;
    ++number;
    port.publish("def5678", number);
    fw::UpdateController& c = controller;
    c = fw::UpdateController();  // po udanej instalacji tablica sie restartuje
    fw::UpdateReply reply = fw::UpdateReply::kOk;
    fw::UpdateRun run(c, port, 10, "abc1234");
    fw::applyUpdateCommand("c=aktsprawdz", c, port.now, 1, false, reply);
    while (run.step()) {
    }
    char query[80] = {};
    std::snprintf(query, sizeof query, "c=aktkod&v=%lld", static_cast<long long>(number));
    fw::applyUpdateCommand(query, c, port.now, 4821, false, reply);
    std::snprintf(query, sizeof query, "c=aktinstaluj&v=%lld&kod=0000", static_cast<long long>(number));
    fw::applyUpdateCommand(query, c, port.now, 1, false, reply);
    std::snprintf(query, sizeof query, "c=aktinstaluj&v=%lld&kod=4821", static_cast<long long>(number));
    fw::applyUpdateCommand(query, c, port.now, 1, false, reply);
    ++installs;
    int steps = 0;
    while (run.step()) {
      c.jsonInto(json, port.now);
      if (scenario == 4 && ++steps == 2) fw::applyUpdateCommand("c=aktprzerwij", c, port.now, 1, false, reply);
    }
    c.jsonInto(json, port.now);
    if (run.restartWanted()) ++restarts;
    else if (c.stage() == fw::UpdateStage::kFailed) ++failures;
  };
  for (int i = 0; i < 5; ++i) once(i);  // rozgrzewka
  const std::size_t baseBytes = liveBytes, baseBlocks = liveBlocks, internal0 = liveInternal;
  const int commands = 5;  // polecen z telefonu na obieg
  for (int i = 5; i < 105; ++i) once(i);
  std::printf("  aktualizacja, %d polecen i %d prob instalacji: netto %lld B, wewnetrzna %+lld B, restarty %d, nieudane %d, "
              "bufor w pamieci wewnetrznej najwiecej %zu B\n",
              commands * 100, installs, static_cast<long long>(liveBytes) - static_cast<long long>(baseBytes),
              static_cast<long long>(liveInternal) - static_cast<long long>(internal0), restarts, failures,
              port.peakInternalBytes);
  CHECK(liveBytes <= baseBytes && liveBlocks <= baseBlocks && liveInternal <= internal0);
  CHECK(port.liveBuffers == 0 && port.liveInternalBytes == 0 && port.peakInternalBytes == fw::kOtaBufferBytes);
  CHECK(restarts == 21 && failures == 84);  // co piaty obieg udany
  CHECK(json.data() == firstData);
}

// ---------- Test po wgraniu: 500 odpowiedzi /api/samotest bez alokacji, bez sekretow, mieszcza sie w buforze ----------
// Ta sama funkcja co na tablicy (pilot_serwer.cpp, handleSelfTest). Nie da sie tu sprawdzic: odczytow sterty i gniazd.
TEST(samotest_500_odpowiedzi_bez_alokacji_i_najwiekszy_stan_w_buforze) {
  fw::SelfTestSample s;
  s.freeInternal = s.largestBlock = s.minFreeInternal = s.bufferCapacity = s.bufferChanges = s.bufferPeak = 0xffffffffu;
  s.bufferBuilds = s.openSockets = s.peakSockets = s.closedByClient = s.closedByServer = s.closedOther = 0xffffffffu;
  s.requests = s.bootId = 0xffffffffu;
  s.uptimeS = 9223372036854775807LL;
  s.version = "0123456789abcdef0123456789\"}";
  s.resetReason = "spadek napiecia (brownout) i bardzo dlugi opis \\ z \"cudzyslowem\"";
  s.simulated = true;
  char text[fw::kSelfTestJsonCapacity];
  const std::size_t allocsBefore = totalAllocs;
  std::size_t length = 0;
  for (int i = 0; i < 500; ++i) length = fw::selfTestJson(text, sizeof text, s);
  CHECK(totalAllocs == allocsBefore);
  CHECK(length > 0 && length < sizeof text && std::strlen(text) == length);
  std::printf("  samotest: najwieksza odpowiedz %zu B z %zu B bufora na stosie\n", length, sizeof text);
  const std::string json = text;
  CHECK(json.front() == '{' && json.back() == '}');
  CHECK(json.find("\"wersja\":\"0123456789abcdef012345") != std::string::npos);
  CHECK(json.find('\\') == std::string::npos);  // znaki psujace JSON sa pominiete
  CHECK(json.find("cudzyslowem\"") == std::string::npos);
  for (const char* secret : {"\"ip\"", "\"pin\"", "token", "wifi", "siec", "ssid"}) CHECK(json.find(secret) == std::string::npos);
  char small[40];
  CHECK(fw::selfTestJson(small, sizeof small, s) == 0 && small[0] == '\0');
}
