// Ręczne sterowanie (pilot): nadpisanie planu, następny i poprzedni ekran, jasność, wygaszenie, paleta.
#include "civil_time.h"
#include "remote.h"
#include "testing.h"

using namespace tablica;

namespace {

Settings baseSettings() {
  Settings s;
  s.f8Enabled = false;
  return sanitized(s);
}

Command show(int screen, int minutes) { return Command{CommandKind::kShowScreen, screen, minutes}; }
Command simple(CommandKind kind) { return Command{kind, 0, 0}; }

}  // namespace

TEST(pilot_bez_polecen_pokazuje_plan) {
  const Settings s = baseSettings();
  const Remote r;
  const int64_t now = fromWarsaw(2026, 6, 15, 12, 10);
  const Shown shown = resolve(r, now, s);
  const Segment plan = segmentAt(now, s.schedule);
  CHECK(!shown.manual && !shown.blank);
  CHECK(shown.screen == plan.screen && shown.startMs == plan.startMs && shown.endMs == plan.endMs);
  CHECK(shown.brightness == brightnessAt(plan, now, s));
}

TEST(pilot_nadpisanie_ekranu_na_czas_i_powrot_do_planu) {
  const Settings s = baseSettings();
  Remote r;
  const int64_t now = fromWarsaw(2026, 6, 15, 12, 10);
  CHECK(applyCommand(r, show(static_cast<int>(Screen::kSolar), 15), now, s));
  Shown shown = resolve(r, now + 14 * kMinuteMs, s);
  CHECK(shown.manual && shown.screen == Screen::kSolar && shown.startMs == now);
  CHECK(shown.endMs == now + 15 * kMinuteMs);
  CHECK(shown.brightness == s.brightnessDay);  // w dzień jasność dzienna, mimo ekranu nocnego
  // Po 15 minutach resolve sam wraca do planu, a expireRemote zwalnia stan.
  const int64_t later = now + 15 * kMinuteMs;
  CHECK(!resolve(r, later, s).manual);
  expireRemote(r, later);
  CHECK(!r.screenSet);
}

TEST(pilot_do_odwolania_i_plan) {
  const Settings s = baseSettings();
  Remote r;
  const int64_t now = fromWarsaw(2026, 6, 15, 12, 10);
  CHECK(applyCommand(r, show(static_cast<int>(Screen::kMap), 0), now, s));
  const int64_t week = now + 6 * kDayMs;
  expireRemote(r, week);
  Shown shown = resolve(r, week, s);
  CHECK(shown.manual && shown.screen == Screen::kMap && shown.endMs == kUntilCancelled);
  CHECK(applyCommand(r, simple(CommandKind::kDimmer), week, s));
  CHECK(applyCommand(r, simple(CommandKind::kBlank), week, s));
  CHECK(applyCommand(r, simple(CommandKind::kResume), week, s));
  shown = resolve(r, week, s);
  CHECK(!shown.manual && !shown.blank && r.brightnessDelta == 0);
}

TEST(pilot_bledne_polecenia_nie_zmieniaja_stanu) {
  const Settings s = baseSettings();
  Remote r;
  const int64_t now = fromWarsaw(2026, 6, 15, 12, 10);
  CHECK(!applyCommand(r, show(-1, 15), now, s));
  CHECK(!applyCommand(r, show(kScreenCount, 15), now, s));
  CHECK(!applyCommand(r, show(0, kMaxManualMin + 1), now, s));
  CHECK(!applyCommand(r, Command{CommandKind::kPalette, 3, 0}, now, s));
  CHECK(!r.screenSet && r.palette == -1);
}

TEST(pilot_jasnosc_wedlug_slonca_przelacznik_i_powrot_do_planu) {
  Settings s = baseSettings();
  s.sunBrightness = true;
  Remote r;
  const int64_t now = fromWarsaw(2026, 6, 15, 12, 10);
  CHECK(sunBrightnessOn(r, s));
  CHECK(applyCommand(r, Command{CommandKind::kSunBrightness, 0, 0}, now, s));
  CHECK(!sunBrightnessOn(r, s));  // wyłączona: obowiązuje plan godzinowy
  const double planned = resolve(r, now, s).brightness;
  Settings off = s;
  off.sunBrightness = false;
  CHECK(planned == resolve(Remote{}, now, off).brightness);
  CHECK(applyCommand(r, Command{CommandKind::kSunBrightness, 1, 0}, now, s) && sunBrightnessOn(r, s));
  CHECK(!applyCommand(r, Command{CommandKind::kSunBrightness, 2, 0}, now, s));
  CHECK(applyCommand(r, Command{CommandKind::kSunBrightness, 0, 0}, now, s));
  CHECK(applyCommand(r, Command{CommandKind::kResume, 0, 0}, now, s) && r.sunMode == -1 && sunBrightnessOn(r, s));
  Settings plan = s;
  plan.sunBrightness = false;
  CHECK(!sunBrightnessOn(r, plan) && applyCommand(r, Command{CommandKind::kSunBrightness, 1, 0}, now, plan) && sunBrightnessOn(r, plan));
  Command parsed;
  CHECK(parseCommand("slonce", 1, 0, parsed) && parsed.kind == CommandKind::kSunBrightness && parsed.value == 1);
}

TEST(pilot_nastepny_i_poprzedni_przechodza_liste_po_okregu) {
  Settings s = baseSettings();
  const int64_t now = fromWarsaw(2026, 6, 15, 12, 10);  // poza sezonem świątecznym
  Screen list[kScreenCount];
  const int count = cycleScreens(now, s, list);
  CHECK(count == 5);  // dzień, mapa, niebo, układ, Mandelbrot: bez F5 poza sezonem, bez F8 i wzornika
  for (int i = 0; i < count; ++i) CHECK(list[i] != Screen::kTest && list[i] != Screen::kXmas && list[i] != Screen::kWarsaw);

  Remote r;
  CHECK(applyCommand(r, show(static_cast<int>(list[count - 1]), 0), now, s));
  CHECK(applyCommand(r, simple(CommandKind::kNext), now, s));
  CHECK(resolve(r, now, s).screen == list[0]);
  CHECK(r.untilMs == kUntilCancelled);  // trwające nadpisanie zachowuje swój koniec
  CHECK(applyCommand(r, simple(CommandKind::kPrevious), now, s));
  CHECK(resolve(r, now, s).screen == list[count - 1]);

  // Bez nadpisania "następny" startuje od ekranu z planu i trwa godzinę.
  Remote fresh;
  const Screen planned = segmentAt(now, s.schedule).screen;
  CHECK(applyCommand(fresh, simple(CommandKind::kNext), now, s));
  Screen expected = list[0];
  for (int i = 0; i < count; ++i) {
    if (list[i] == planned) expected = list[(i + 1) % count];
  }
  CHECK(resolve(fresh, now, s).screen == expected);
  CHECK(fresh.untilMs == now + kDefaultManualMin * kMinuteMs);

  // Wzornik i inne ekrany spoza listy: "następny" od początku, "poprzedni" od końca.
  Remote odd;
  CHECK(applyCommand(odd, show(static_cast<int>(Screen::kTest), 0), now, s));
  CHECK(applyCommand(odd, simple(CommandKind::kNext), now, s));
  CHECK(resolve(odd, now, s).screen == list[0]);
  CHECK(applyCommand(odd, show(static_cast<int>(Screen::kTest), 0), now, s));
  CHECK(applyCommand(odd, simple(CommandKind::kPrevious), now, s));
  CHECK(resolve(odd, now, s).screen == list[count - 1]);
}

TEST(pilot_lista_ekranow_zalezy_od_sezonu_i_f8) {
  Settings s = baseSettings();
  Screen list[kScreenCount];
  const int64_t winter = fromWarsaw(2026, 12, 20, 12, 0);
  CHECK(cycleScreens(winter, s, list) == 6);  // dochodzi świąteczny
  s.f8Enabled = true;
  CHECK(cycleScreens(winter, s, list) == 7);
  CHECK(list[6] == Screen::kWarsaw);
}

TEST(pilot_jasnosc_krokami_wygaszenie_i_wlaczenie) {
  const Settings s = baseSettings();
  Remote r;
  const int64_t now = fromWarsaw(2026, 6, 15, 12, 10);  // dzień, jasność 100: nie ma dokąd rosnąć
  CHECK(applyCommand(r, simple(CommandKind::kBrighter), now, s));
  CHECK(resolve(r, now, s).brightness == 100);
  CHECK(applyCommand(r, simple(CommandKind::kDimmer), now, s));
  CHECK(applyCommand(r, simple(CommandKind::kDimmer), now, s));
  CHECK(r.brightnessDelta == -kBrightnessStep);
  CHECK(resolve(r, now, s).brightness == 100 - kBrightnessStep);

  for (int i = 0; i < 30; ++i) applyCommand(r, simple(CommandKind::kDimmer), now, s);
  CHECK(r.brightnessDelta == -100 && resolve(r, now, s).brightness == 0);

  Remote night;
  const int64_t late = fromWarsaw(2026, 6, 15, 23, 30);  // noc, jasność 25
  CHECK(applyCommand(night, simple(CommandKind::kBrighter), late, s));
  CHECK(resolve(night, late, s).brightness == s.brightnessNight + kBrightnessStep);

  Remote dark;
  CHECK(applyCommand(dark, simple(CommandKind::kBlank), now, s));
  Shown shown = resolve(dark, now, s);
  CHECK(shown.blank && shown.brightness == 0);
  CHECK(applyCommand(dark, simple(CommandKind::kUnblank), now, s));
  shown = resolve(dark, now, s);
  CHECK(!shown.blank && shown.brightness == s.brightnessDay);
}

TEST(pilot_paleta_i_proba_f8) {
  const Settings s = baseSettings();
  Remote r;
  const int64_t now = fromWarsaw(2026, 6, 15, 12, 10);
  CHECK(resolve(r, now, s).palette == 0 && withRemote(s, r).mandelbrotPalette == 0);
  CHECK(applyCommand(r, Command{CommandKind::kPalette, 2, 0}, now, s));
  CHECK(resolve(r, now, s).palette == 2 && withRemote(s, r).mandelbrotPalette == 2);
  CHECK(applyCommand(r, simple(CommandKind::kF8Trial), now, s));
  const Shown shown = resolve(r, now + 4 * kMinuteMs, s);
  CHECK(shown.manual && shown.screen == Screen::kWarsaw);
  CHECK(!resolve(r, now + kF8TrialMin * kMinuteMs, s).manual);  // po 5 minutach plan
}

TEST(pilot_nazwy_polecen_z_adresu) {
  Command c;
  CHECK(parseCommand("ekran", 3, 60, c) && c.kind == CommandKind::kShowScreen && c.value == 3 && c.minutes == 60);
  CHECK(parseCommand("plan", 0, 0, c) && c.kind == CommandKind::kResume);
  CHECK(parseCommand("nastepny", 0, 0, c) && c.kind == CommandKind::kNext);
  CHECK(parseCommand("poprzedni", 0, 0, c) && c.kind == CommandKind::kPrevious);
  CHECK(parseCommand("jasniej", 0, 0, c) && c.kind == CommandKind::kBrighter);
  CHECK(parseCommand("ciemniej", 0, 0, c) && c.kind == CommandKind::kDimmer);
  CHECK(parseCommand("wygas", 0, 0, c) && c.kind == CommandKind::kBlank);
  CHECK(parseCommand("wlacz", 0, 0, c) && c.kind == CommandKind::kUnblank);
  CHECK(parseCommand("paleta", 1, 0, c) && c.kind == CommandKind::kPalette && c.value == 1);
  CHECK(parseCommand("f8", 0, 0, c) && c.kind == CommandKind::kF8Trial);
  CHECK(parseCommand("heat", 2, 30, c) && c.kind == CommandKind::kHeatBoard && c.value == 2 && c.minutes == 30);
  CHECK(!parseCommand("restart", 0, 0, c) && !parseCommand("", 0, 0, c));
}

TEST(pilot_wybiera_konkretna_plansze_heat_map) {
  Remote r;
  Settings s;
  s.heatEnabled = true;
  const int64_t now = fromWarsaw(2026, 12, 5, 12, 0);
  CHECK(!applyCommand(r, Command{CommandKind::kHeatBoard, 4, 15}, now, s));
  CHECK(!applyCommand(r, Command{CommandKind::kHeatBoard, -2, 15}, now, s));
  CHECK(!r.screenSet && r.heatBoard == -2);
  CHECK(applyCommand(r, Command{CommandKind::kHeatBoard, 3, 15}, now, s));
  const Shown shown = resolve(r, now + 1000, s);
  CHECK(shown.manual && shown.screen == Screen::kHeat && shown.heatBoard == 3);
  CHECK(withRemote(s, r).heatBoard == 3);
  CHECK(applyCommand(r, Command{CommandKind::kHeatBoard, -1, 0}, now, s));
  CHECK(withRemote(s, r).heatBoard == -1);
  CHECK(applyCommand(r, Command{CommandKind::kResume, 0, 0}, now, s));
  CHECK(withRemote(s, r).heatBoard == s.heatBoard && resolve(r, now, s).heatBoard == s.heatBoard);
}

TEST(pilot_odrzuca_heat_gdy_heat_mapy_wylaczone) {
  Remote r;
  Settings s;
  const int64_t now = fromWarsaw(2026, 12, 5, 12, 0);
  CHECK(!s.heatEnabled);
  CHECK(!applyCommand(r, Command{CommandKind::kHeatBoard, 1, 15}, now, s));
  CHECK(!applyCommand(r, Command{CommandKind::kShowScreen, static_cast<int>(Screen::kHeat), 15}, now, s));
  CHECK(!r.screenSet && r.heatBoard == -2);
  CHECK(applyCommand(r, Command{CommandKind::kShowScreen, static_cast<int>(Screen::kMap), 15}, now, s));
  s.heatEnabled = true;
  CHECK(applyCommand(r, Command{CommandKind::kShowScreen, static_cast<int>(Screen::kHeat), 15}, now, s));
}
