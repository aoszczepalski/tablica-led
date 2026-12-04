#include "remote.h"

#include "civil_time.h"

namespace tablica {
namespace {

int clampInt(int v, int low, int high) { return v < low ? low : (v > high ? high : v); }

bool selectable(int screen) { return screen >= 0 && screen < kScreenCount; }

// Lista dla "następny" i "poprzedni", w kolejności numerów ekranów.
int indexIn(const Screen* list, int count, Screen screen) {
  for (int i = 0; i < count; ++i) {
    if (list[i] == screen) return i;
  }
  return -1;
}

}  // namespace

int cycleScreens(int64_t nowMs, const Settings& settings, Screen* out) {
  const LocalTime t = toWarsaw(nowMs);
  int count = 0;
  for (int i = 0; i < kScreenCount; ++i) {
    const Screen screen = static_cast<Screen>(i);
    if (screen == Screen::kTest) continue;
    if (screen == Screen::kXmas && !isHolidaySeason(t.month, t.day)) continue;
    if (screen == Screen::kWarsaw && !settings.f8Enabled) continue;
    out[count++] = screen;
  }
  return count;
}

bool applyCommand(Remote& remote, const Command& command, int64_t nowMs, const Settings& settings) {
  const auto startOverride = [&](Screen screen, int minutes) {
    remote.screenSet = true;
    remote.screen = screen;
    remote.startMs = nowMs;
    remote.untilMs = minutes > 0 ? nowMs + static_cast<int64_t>(minutes) * kMinuteMs : kUntilCancelled;
  };
  switch (command.kind) {
    case CommandKind::kShowScreen:
      if (!selectable(command.value) || command.minutes > kMaxManualMin) return false;
      startOverride(static_cast<Screen>(command.value), command.minutes);
      return true;
    case CommandKind::kResume:
      remote.screenSet = false;
      remote.brightnessDelta = 0;
      remote.blank = false;
      remote.sunMode = -1;
      return true;
    case CommandKind::kNext:
    case CommandKind::kPrevious: {
      Screen list[kScreenCount];
      const int count = cycleScreens(nowMs, settings, list);
      if (count == 0) return false;
      const Screen current = resolve(remote, nowMs, settings).screen;
      int at = indexIn(list, count, current);
      const int step = command.kind == CommandKind::kNext ? 1 : count - 1;
      // Ekran spoza listy (np. wzornik): "następny" idzie od początku, "poprzedni" od końca.
      at = at < 0 ? (step == 1 ? 0 : count - 1) : (at + step) % count;
      // Trwające nadpisanie zachowuje swój koniec, inaczej startuje na kDefaultManualMin.
      const int64_t until = remote.screenSet ? remote.untilMs : nowMs + kDefaultManualMin * kMinuteMs;
      remote.screenSet = true;
      remote.screen = list[at];
      remote.startMs = nowMs;
      remote.untilMs = until;
      return true;
    }
    case CommandKind::kBrighter:
      remote.brightnessDelta = clampInt(remote.brightnessDelta + kBrightnessStep, -100, 100);
      return true;
    case CommandKind::kDimmer:
      remote.brightnessDelta = clampInt(remote.brightnessDelta - kBrightnessStep, -100, 100);
      return true;
    case CommandKind::kBlank:
      remote.blank = true;
      return true;
    case CommandKind::kUnblank:
      remote.blank = false;
      return true;
    case CommandKind::kPalette:
      if (command.value < 0 || command.value > 2) return false;
      remote.palette = command.value;
      return true;
    case CommandKind::kSunBrightness:
      if (command.value != 0 && command.value != 1) return false;
      remote.sunMode = command.value;
      return true;
    case CommandKind::kF8Trial:
      startOverride(Screen::kWarsaw, kF8TrialMin);
      return true;
  }
  return false;
}

void expireRemote(Remote& remote, int64_t nowMs) {
  if (remote.screenSet && remote.untilMs != kUntilCancelled && nowMs >= remote.untilMs) remote.screenSet = false;
}

bool sunBrightnessOn(const Remote& remote, const Settings& settings) {
  return remote.sunMode >= 0 ? remote.sunMode != 0 : settings.sunBrightness;
}

Shown resolve(const Remote& remote, int64_t nowMs, const Settings& settings, const AutoLight& light) {
  const Segment segment = segmentAt(nowMs, settings.schedule);
  Shown shown;
  shown.planned = segment.screen;
  shown.night = segment.night;
  shown.manual = remote.screenSet && (remote.untilMs == kUntilCancelled || nowMs < remote.untilMs);
  shown.screen = shown.manual ? remote.screen : segment.screen;
  shown.startMs = shown.manual ? remote.startMs : segment.startMs;
  shown.endMs = shown.manual ? remote.untilMs : segment.endMs;
  // Z planu jasność ma wygaszenie na brzegach odcinka; nadpisany ekran dostaje jasność pory doby.
  double base = shown.manual ? (segment.night ? settings.brightnessNight : settings.brightnessDay)
                             : brightnessAt(segment, nowMs, settings);
  if (sunBrightnessOn(remote, settings)) {
    const double planBase = segment.night ? settings.brightnessNight : settings.brightnessDay;
    const double edge = !shown.manual && planBase > 0 ? brightnessAt(segment, nowMs, settings) / planBase : 1;
    base = sunBrightnessPercent(nowMs, settings) * edge;
  }
  if (settings.autoBrightness && light.valid) {
    const double planBase = segment.night ? settings.brightnessNight : settings.brightnessDay;
    const double edge = !shown.manual && planBase > 0 ? brightnessAt(segment, nowMs, settings) / planBase : 1;
    base = light.percent * edge;
  }
  base += remote.brightnessDelta;
  shown.brightness = base < 0 ? 0 : (base > 100 ? 100 : base);
  shown.blank = remote.blank;
  if (remote.blank) shown.brightness = 0;
  shown.palette = remote.palette >= 0 ? remote.palette : settings.mandelbrotPalette;
  return shown;
}

Settings withRemote(const Settings& settings, const Remote& remote) {
  Settings s = settings;
  if (remote.palette >= 0) s.mandelbrotPalette = clampInt(remote.palette, 0, 2);
  return s;
}

bool parseCommand(std::string_view name, int value, int minutes, Command& out) {
  struct Entry {
    std::string_view name;
    CommandKind kind;
  };
  static constexpr Entry kEntries[] = {
      {"ekran", CommandKind::kShowScreen}, {"plan", CommandKind::kResume},      {"nastepny", CommandKind::kNext},
      {"poprzedni", CommandKind::kPrevious}, {"jasniej", CommandKind::kBrighter}, {"ciemniej", CommandKind::kDimmer},
      {"wygas", CommandKind::kBlank},        {"wlacz", CommandKind::kUnblank},    {"paleta", CommandKind::kPalette},
      {"f8", CommandKind::kF8Trial},         {"slonce", CommandKind::kSunBrightness},
  };
  for (const Entry& e : kEntries) {
    if (e.name == name) {
      out.kind = e.kind;
      out.value = value;
      out.minutes = minutes;
      return true;
    }
  }
  return false;
}

}  // namespace tablica
