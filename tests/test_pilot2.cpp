// Pilot 2.0: kolory zmian, wygaszenie z czasem, tryb kino, suwak jasności z blokadą i twardy limit prądu.
#include <cmath>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "power_estimate.h"
#include "remote.h"
#include "render.h"
#include "testing.h"

using namespace tablica;

namespace {

Settings baseSettings() {
  Settings s;
  s.f8Enabled = false;
  return sanitized(s);
}

Command cmd(CommandKind kind, int value = 0, int minutes = 0) { return Command{kind, value, minutes}; }

BoardData mockData() {
  std::ifstream in("mock/dane.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  BoardData data;
  CHECK(parseBoardData(text, data) == ParseStatus::kOk);
  return data;
}

int countColor(const FrameBuffer& frame, Rgb color) {
  int n = 0;
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const Rgb p = frame.get(x, y);
      if (p.r == color.r && p.g == color.g && p.b == color.b) ++n;
    }
  }
  return n;
}

}  // namespace

TEST(pilot2_kolory_zmian_zielony_czerwony_albo_cyjan_pomarancz) {
  const BoardData data = mockData();
  const int64_t now = fromWarsaw(2026, 11, 30, 12, 0);
  FrameBuffer classic, alt;
  Settings s = baseSettings();
  renderScreen(classic, Screen::kDay, now, 0, data, s);
  s.changePalette = 1;
  renderScreen(alt, Screen::kDay, now, 0, data, s);
  constexpr Rgb kCyan = rgb(0x8ff0ff);
  constexpr Rgb kOrange = rgb(0xff8a1a);
  CHECK(countColor(classic, kCyan) == 0);
  CHECK(countColor(alt, kCyan) > 0);   // wzrosty w wierszach krajów i na pasku
  CHECK(countColor(alt, kOrange) > 0);  // spadki
  // Zielony i czerwony zostają tam, gdzie nie chodzi o zmianę (stan rynku, ostrzeżenia): nie znikają całkiem.
  CHECK(countColor(alt, color::kGreen) + countColor(alt, color::kRed) > 0);
  CHECK(countColor(classic, color::kGreen) > countColor(alt, color::kGreen));
  // Wartość z pilota (Remote) zastępuje ustawienie i nie znika po "wróć do planu": to wybór trwały.
  Remote r;
  const Settings base = baseSettings();
  CHECK(withRemote(base, r).changePalette == 0);
  CHECK(applyCommand(r, cmd(CommandKind::kChangeColors, 1), now, base));
  CHECK(withRemote(base, r).changePalette == 1);
  CHECK(applyCommand(r, cmd(CommandKind::kResume), now, base));
  CHECK(withRemote(base, r).changePalette == 1);
  CHECK(!applyCommand(r, cmd(CommandKind::kChangeColors, 2), now, base));
  CHECK(sanitized([] { Settings x; x.changePalette = 7; return x; }()).changePalette == 1);
}

TEST(pilot2_wygaszenie_z_czasem_i_tryb_kino) {
  const Settings s = baseSettings();
  Remote r;
  const int64_t now = fromWarsaw(2026, 6, 15, 12, 10);
  CHECK(applyCommand(r, cmd(CommandKind::kBlank, 0, 15), now, s));
  CHECK(resolve(r, now + 14 * kMinuteMs, s).blank && resolve(r, now + 14 * kMinuteMs, s).brightness == 0);
  expireRemote(r, now + 14 * kMinuteMs);
  CHECK(r.blank);
  expireRemote(r, now + 15 * kMinuteMs);
  CHECK(!r.blank && !resolve(r, now + 15 * kMinuteMs, s).blank);
  // Bez czasu: do włączenia.
  CHECK(applyCommand(r, cmd(CommandKind::kBlank), now, s));
  expireRemote(r, now + 30 * 24 * 60 * kMinuteMs);
  CHECK(r.blank);
  CHECK(applyCommand(r, cmd(CommandKind::kUnblank), now, s) && !r.blank);
  // Kino: 5% przez 2 godziny, potem plan.
  CHECK(resolve(r, now, s).brightness > kCinemaPercent);
  CHECK(applyCommand(r, cmd(CommandKind::kCinema, 1), now, s));
  CHECK(resolve(r, now, s).brightness == kCinemaPercent && resolve(r, now, s).cinema);
  expireRemote(r, now + 119 * kMinuteMs);
  CHECK(resolve(r, now + 119 * kMinuteMs, s).cinema);
  expireRemote(r, now + 120 * kMinuteMs);
  CHECK(!resolve(r, now + 120 * kMinuteMs, s).cinema && resolve(r, now + 120 * kMinuteMs, s).brightness > kCinemaPercent);
  CHECK(applyCommand(r, cmd(CommandKind::kCinema, 1), now, s));
  CHECK(applyCommand(r, cmd(CommandKind::kCinema, 0), now, s) && !resolve(r, now, s).cinema);
  CHECK(applyCommand(r, cmd(CommandKind::kCinema, 1), now, s) && applyCommand(r, cmd(CommandKind::kResume), now, s));
  CHECK(!resolve(r, now, s).cinema);
  CHECK(!applyCommand(r, cmd(CommandKind::kCinema, 5), now, s));
  // Kino działa i przy jasności z suwaka: nigdy powyżej 5%.
  CHECK(applyCommand(r, cmd(CommandKind::kSetBrightness, 60), now, s) && applyCommand(r, cmd(CommandKind::kCinema, 1), now, s));
  CHECK(resolve(r, now, s).brightness == kCinemaPercent);
}

TEST(pilot2_suwak_jasnosci_miekka_blokada_i_powrot_do_planu) {
  Settings s = baseSettings();
  s.sunBrightness = false;
  Remote r;
  const int64_t now = fromWarsaw(2026, 6, 15, 12, 10);
  const double planned = resolve(r, now, s).brightness;
  CHECK(applyCommand(r, cmd(CommandKind::kSetBrightness, 35), now, s));
  CHECK(resolve(r, now, s).sliderOn && resolve(r, now, s).brightness == 35);
  // Powyżej progu bez odblokowania: zatrzymuje się na kBrightnessSoftMax.
  CHECK(applyCommand(r, cmd(CommandKind::kSetBrightness, 100), now, s));
  CHECK(resolve(r, now, s).brightness == kBrightnessSoftMax);
  CHECK(!brightnessUnlocked(r, now));
  CHECK(applyCommand(r, cmd(CommandKind::kUnlockBrightness, 1), now, s) && brightnessUnlocked(r, now));
  CHECK(applyCommand(r, cmd(CommandKind::kSetBrightness, 100), now, s) && resolve(r, now, s).brightness == 100);
  // Odblokowanie wygasa po godzinie: jasność wraca do progu.
  expireRemote(r, now + 59 * kMinuteMs);
  CHECK(brightnessUnlocked(r, now + 59 * kMinuteMs) && r.brightnessSet == 100);
  expireRemote(r, now + 60 * kMinuteMs);
  CHECK(!brightnessUnlocked(r, now + 60 * kMinuteMs));
  CHECK(r.brightnessSet == -1);  // suwak też wygasa po godzinie (od ostatniej zmiany): plan
  CHECK(resolve(r, now + 60 * kMinuteMs, s).brightness == planned);
  // Zablokowanie ręczne obcina jasność powyżej progu.
  CHECK(applyCommand(r, cmd(CommandKind::kUnlockBrightness, 1), now, s));
  CHECK(applyCommand(r, cmd(CommandKind::kSetBrightness, 90), now, s));
  CHECK(applyCommand(r, cmd(CommandKind::kUnlockBrightness, 0), now, s) && r.brightnessSet == kBrightnessSoftMax);
  CHECK(!applyCommand(r, cmd(CommandKind::kUnlockBrightness, 2), now, s));
  CHECK(!applyCommand(r, cmd(CommandKind::kSetBrightness, 101), now, s) && !applyCommand(r, cmd(CommandKind::kSetBrightness, -1), now, s));
  // Suwak zastępuje Słońce i plan; "Wróć do planu" czyści suwak i odblokowanie.
  Settings sun = s;
  sun.sunBrightness = true;
  CHECK(applyCommand(r, cmd(CommandKind::kSetBrightness, 20), now, sun) && resolve(r, now, sun).brightness == 20);
  CHECK(applyCommand(r, cmd(CommandKind::kUnlockBrightness, 1), now, sun));
  CHECK(applyCommand(r, cmd(CommandKind::kResume), now, sun));
  CHECK(r.brightnessSet == -1 && !brightnessUnlocked(r, now) && !resolve(r, now, sun).sliderOn);
  Command parsed;
  CHECK(parseCommand("jasnosc", 40, 0, parsed) && parsed.kind == CommandKind::kSetBrightness && parsed.value == 40);
  CHECK(parseCommand("odblokuj", 1, 0, parsed) && parsed.kind == CommandKind::kUnlockBrightness);
  CHECK(parseCommand("kino", 1, 0, parsed) && parseCommand("kolory", 1, 0, parsed));
}

TEST(pilot2_twardy_limit_pradu_4_A_bez_wzgledu_na_ustawienia_i_suwak) {
  CHECK(kHardCurrentLimitAmps == 4.0);
  CHECK(effectiveLimitAmps(3.5) == 3.5 && effectiveLimitAmps(10) == 4.0 && effectiveLimitAmps(1000) == 4.0);
  CHECK(effectiveLimitAmps(std::numeric_limits<double>::quiet_NaN()) == 4.0);
  CHECK(effectiveLimitAmps(std::numeric_limits<double>::infinity()) == 4.0);
  FrameBuffer white;
  white.clear(rgb(0xffffff));
  FrameBuffer bright;  // jasny rysunek: kolorowe pasy o pełnych kanałach
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) bright.set(x, y, rgb(((x / 8) % 2 ? 0xff0000u : 0u) | (y % 2 ? 0x00ff00u : 0u) | ((x + y) % 3 == 0 ? 0x0000ffu : 0u)));
  }
  const PowerModel models[] = {PowerModel{}, calibratedPower(5.15, 11.4, 8), PowerModel{0.4, 8.0}, PowerModel{1.6, 24.0}};
  for (const PowerModel& model : models) {
    for (const int bits : {6, 7, 8}) {
      for (const double limitSetting : {3.5, 4.0, 5.0, 10.0, 1e9}) {
        for (const FrameBuffer* frame : {&white, &bright}) {
          for (const double requested : {100.0, 70.0, 50.0}) {
            const double applied = limitedBrightness(*frame, bits, requested, limitSetting, model);
            CHECK(applied <= requested && applied >= 0);
            CHECK(estimateAmps(*frame, bits, applied, model) <= kHardCurrentLimitAmps + 1e-9);
          }
        }
      }
    }
  }
  // Pełna biel na 100% przy modelu domyślnym jest mocno przyciemniona (16 A pełnej bieli).
  CHECK(limitedBrightness(white, 8, 100, 10, PowerModel{}) < 25);
  // Obraz niewymagający dużo prądu nie jest ruszany.
  FrameBuffer dark;
  CHECK(limitedBrightness(dark, 8, 100, 10, PowerModel{}) == 100);
}

TEST(pilot2_maszyna_czasu_ustawienie_bieg_skoki_i_powrot) {
  const Settings s = baseSettings();
  Remote r;
  const int64_t now = fromWarsaw(2026, 12, 5, 10, 0);
  CHECK(viewTimeMs(r, now) == now && screenTimeMs(r, Screen::kMap, now) == now);
  // Ustawienie daty: 12.03.2031 18:00, czas stoi.
  const int64_t days = daysFromCivil(2031, 3, 12);
  CHECK(applyCommand(r, cmd(CommandKind::kTimeSet, static_cast<int>(days), 18 * 60), now, s));
  const int64_t target = fromWarsaw(2031, 3, 12, 18, 0);
  CHECK(r.timeShifted && viewTimeMs(r, now) == target && viewTimeMs(r, now + 5000) == target);
  // Tylko ekrany z datą widzą czas wirtualny; Dzień i F8 zawsze bieżący.
  CHECK(screenTimeMs(r, Screen::kMap, now) == target && screenTimeMs(r, Screen::kSky, now) == target);
  CHECK(screenTimeMs(r, Screen::kSolar, now) == target && screenTimeMs(r, Screen::kXmas, now) == target);
  CHECK(screenTimeMs(r, Screen::kDay, now) == now && screenTimeMs(r, Screen::kWarsaw, now) == now);
  CHECK(withRemote(s, r).timeShifted && !withRemote(s, Remote{}).timeShifted);
  // Bieg naprzód: dzień na sekundę (domyślne tempo).
  CHECK(applyCommand(r, cmd(CommandKind::kTimeRun, 1), now, s));
  CHECK(viewTimeMs(r, now + 10000) == target + 10 * kDayMs);
  // Zmiana tempa w biegu nie robi skoku: czas płynie dalej od dotychczasowego miejsca.
  const int64_t later = now + 10000;
  CHECK(applyCommand(r, cmd(CommandKind::kTimeRate, 0), later, s));
  CHECK(viewTimeMs(r, later) == target + 10 * kDayMs && viewTimeMs(r, later + 2000) == target + 10 * kDayMs + 2 * 60 * 1000);
  CHECK(applyCommand(r, cmd(CommandKind::kTimeRun, -1), later, s));
  CHECK(viewTimeMs(r, later + 2000) == target + 10 * kDayMs - 2 * 60 * 1000);
  CHECK(applyCommand(r, cmd(CommandKind::kTimeRun, 0), later + 2000, s));
  CHECK(viewTimeMs(r, later + 9000) == target + 10 * kDayMs - 2 * 60 * 1000);
  CHECK(!applyCommand(r, cmd(CommandKind::kTimeRate, kTimeRates), later, s) && !applyCommand(r, cmd(CommandKind::kTimeRun, 2), later, s));
  // Skoki o miesiące: koniec miesiąca przycina dzień, godzina zostaje.
  CHECK(applyCommand(r, cmd(CommandKind::kTimeSet, static_cast<int>(daysFromCivil(2027, 1, 31)), 8 * 60 + 15), now, s));
  CHECK(applyCommand(r, cmd(CommandKind::kTimeJump, 1), now, s) && viewTimeMs(r, now) == fromWarsaw(2027, 2, 28, 8, 15));
  CHECK(applyCommand(r, cmd(CommandKind::kTimeJump, -12), now, s) && viewTimeMs(r, now) == fromWarsaw(2026, 2, 28, 8, 15));
  CHECK(applyCommand(r, cmd(CommandKind::kTimeJump, 60), now, s) && viewTimeMs(r, now) == fromWarsaw(2031, 2, 28, 8, 15));
  CHECK(applyCommand(r, cmd(CommandKind::kTimeSet, static_cast<int>(daysFromCivil(2028, 2, 29)), 0), now, s));
  CHECK(applyCommand(r, cmd(CommandKind::kTimeJump, 12), now, s) && viewTimeMs(r, now) == fromWarsaw(2029, 2, 28, 0, 0));
  // Zakres: poza 2000-2101 polecenie jest odrzucone, stan bez zmian.
  CHECK(!applyCommand(r, cmd(CommandKind::kTimeSet, static_cast<int>(daysFromCivil(1999, 12, 31)), 0), now, s));
  CHECK(!applyCommand(r, cmd(CommandKind::kTimeSet, static_cast<int>(daysFromCivil(2102, 1, 1)), 0), now, s));
  CHECK(!applyCommand(r, cmd(CommandKind::kTimeSet, static_cast<int>(daysFromCivil(2030, 1, 1)), 24 * 60), now, s));
  CHECK(!applyCommand(r, cmd(CommandKind::kTimeJump, 5000), now, s));
  CHECK(viewTimeMs(r, now) == fromWarsaw(2029, 2, 28, 0, 0));
  // Bieg do granicy zatrzymuje się na niej i nie wychodzi poza zakres.
  CHECK(applyCommand(r, cmd(CommandKind::kTimeSet, static_cast<int>(daysFromCivil(2101, 12, 1)), 0), now, s));
  CHECK(applyCommand(r, cmd(CommandKind::kTimeRate, 5), now, s) && applyCommand(r, cmd(CommandKind::kTimeRun, 1), now, s));
  CHECK(viewTimeMs(r, now + 100000) == kTimeMaxMs);
  expireRemote(r, now + 100000);
  CHECK(r.timeDirection == 0 && viewTimeMs(r, now + 200000) == kTimeMaxMs);
  // Powrót: samoczynnie po godzinie bez poleceń, "teraz" i "wróć do planu" od razu.
  CHECK(applyCommand(r, cmd(CommandKind::kTimeSet, static_cast<int>(daysFromCivil(2031, 3, 12)), 0), now, s));
  expireRemote(r, now + 59 * kMinuteMs);
  CHECK(r.timeShifted);
  expireRemote(r, now + 60 * kMinuteMs);
  CHECK(!r.timeShifted && viewTimeMs(r, now + 60 * kMinuteMs) == now + 60 * kMinuteMs);
  CHECK(applyCommand(r, cmd(CommandKind::kTimeSet, static_cast<int>(daysFromCivil(2031, 3, 12)), 0), now, s));
  CHECK(applyCommand(r, cmd(CommandKind::kTimeNow), now, s) && !r.timeShifted && viewTimeMs(r, now) == now);
  CHECK(applyCommand(r, cmd(CommandKind::kTimeRun, 1), now, s) && r.timeShifted);  // bieg z "teraz" zaczyna od bieżącego czasu
  CHECK(viewTimeMs(r, now) == now);
  CHECK(applyCommand(r, cmd(CommandKind::kResume), now, s) && !r.timeShifted && r.timeDirection == 0);
  Command parsed;
  CHECK(parseCommand("czas", 20000, 60, parsed) && parsed.kind == CommandKind::kTimeSet);
  CHECK(parseCommand("skok", -1, 0, parsed) && parseCommand("teraz", 0, 0, parsed) && parseCommand("bieg", 1, 0, parsed) && parseCommand("tempo", 3, 0, parsed));
}

TEST(pilot2_uklad_sloneczny_przy_maszynie_czasu_pokazuje_date_zamiast_zegara) {
  const BoardData data = mockData();
  const int64_t at = fromWarsaw(2031, 3, 12, 18, 0);
  FrameBuffer clock, date;
  Settings s = baseSettings();
  renderScreen(clock, Screen::kSolar, at, 0, data, s);
  s.timeShifted = true;
  renderScreen(date, Screen::kSolar, at, 0, data, s);
  int different = 0;
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const Rgb a = clock.get(x, y), b = date.get(x, y);
      if (a.r != b.r || a.g != b.g || a.b != b.b) ++different;
    }
  }
  CHECK(different > 20);
  // Różnica tylko w dolnym pasku z zegarem (wiersze od 59).
  for (int y = 0; y < 59; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const Rgb a = clock.get(x, y), b = date.get(x, y);
      CHECK(a.r == b.r && a.g == b.g && a.b == b.b);
    }
  }
}

TEST(pilot2_pokaz_wszystkich_ekranow_po_20_s_i_powrot) {
  const Settings s = baseSettings();
  Remote remote;
  const int64_t t0 = 1764851400000LL;  // 4.12.2026, dzień roboczy
  Screen list[kScreenCount];
  const int count = cycleScreens(t0, s, list);
  CHECK(count >= 4);
  CHECK(applyCommand(remote, cmd(CommandKind::kShow, 1), t0, s));
  for (int i = 0; i < count + 2; ++i) {
    const int64_t now = t0 + static_cast<int64_t>(i) * kShowSlotMs + 5000;
    const Shown shown = resolve(remote, now, s);
    CHECK(shown.show && !shown.manual);
    CHECK(shown.screen == list[i % count]);
    CHECK(shown.startMs == t0 + static_cast<int64_t>(i) * kShowSlotMs);  // zegar animacji od początku okienka
    CHECK(shown.endMs == shown.startMs + kShowSlotMs);
  }
  // Ręczny wybór ekranu przerywa pokaz, "plan" też, a godzina bez poleceń kończy go sama.
  Remote a = remote;
  CHECK(applyCommand(a, cmd(CommandKind::kShowScreen, 2, 15), t0 + 1000, s));
  CHECK(!resolve(a, t0 + 2000, s).show && resolve(a, t0 + 2000, s).manual);
  Remote b = remote;
  CHECK(applyCommand(b, cmd(CommandKind::kResume), t0 + 1000, s));
  CHECK(!resolve(b, t0 + 2000, s).show);
  Remote c = remote;
  expireRemote(c, t0 + static_cast<int64_t>(kShowMin) * kMinuteMs + 1);
  CHECK(!resolve(c, t0 + static_cast<int64_t>(kShowMin) * kMinuteMs + 2, s).show);
  Remote d = remote;
  CHECK(applyCommand(d, cmd(CommandKind::kShow, 0), t0 + 3000, s));
  CHECK(!resolve(d, t0 + 4000, s).show);
  CHECK(!applyCommand(d, cmd(CommandKind::kShow, 2), t0, s));
  Command parsed;
  CHECK(parseCommand("pokaz", 1, 0, parsed) && parsed.kind == CommandKind::kShow);
}
