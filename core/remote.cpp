#include "remote.h"

#include "civil_time.h"
#include "user_plan.h"

namespace tablica {
namespace {

int clampInt(int v, int low, int high) { return v < low ? low : (v > high ? high : v); }

bool selectable(int screen) {
  // Rysunek i własny napis tylko przez wybór ekranu (sprawdza, czy jest co pokazać).
  return screen >= 0 && screen < kScreenCount && screen != static_cast<int>(Screen::kDrawing) &&
         screen != static_cast<int>(Screen::kText);
}

// Lista dla "następny" i "poprzedni", w kolejności numerów ekranów.
int indexIn(const Screen* list, int count, Screen screen) {
  for (int i = 0; i < count; ++i) {
    if (list[i] == screen) return i;
  }
  return -1;
}

int64_t clampTime(int64_t t) { return t < kTimeMinMs ? kTimeMinMs : (t > kTimeMaxMs ? kTimeMaxMs : t); }

int daysInMonth(int year, int month) {
  static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return month == 2 && leap ? 29 : days[month - 1];
}

}  // namespace

int64_t viewTimeMs(const Remote& remote, int64_t nowMs) {
  if (!remote.timeShifted) return nowMs;
  const int64_t elapsed = nowMs > remote.timeAnchorMs ? nowMs - remote.timeAnchorMs : 0;
  // Sekunda rzeczywista to kTimeRateSeconds sekund czasu wirtualnego (kierunek -1, 0, 1).
  const int rate = remote.timeRate >= 0 && remote.timeRate < kTimeRates ? remote.timeRate : 2;
  return clampTime(remote.timeBaseMs + remote.timeDirection * elapsed * kTimeRateSeconds[rate]);
}

int64_t screenTimeMs(const Remote& remote, Screen screen, int64_t nowMs) {
  const bool dated = screen == Screen::kMap || screen == Screen::kSky || screen == Screen::kSolar || screen == Screen::kXmas;
  return dated ? viewTimeMs(remote, nowMs) : nowMs;
}

int cycleScreens(int64_t nowMs, const Settings& settings, Screen* out) {
  const LocalTime t = toWarsaw(nowMs);
  int count = 0;
  for (int i = 0; i < kScreenCount; ++i) {
    const Screen screen = static_cast<Screen>(i);
    if (screen == Screen::kTest) continue;
    if (screen == Screen::kXmas && !isHolidaySeason(t.month, t.day)) continue;
    if (screen == Screen::kWarsaw && !settings.f8Enabled) continue;
    if (screen == Screen::kHeat && !settings.heatEnabled) continue;
    if (screen == Screen::kWig20 || screen == Screen::kMag7) continue;  // tylko z wyboru w pilocie (wymagają spolki.json)
    if (screen == Screen::kDrawing) continue;  // rysunek: poza pokazem i poza "następny" (tylko wybór ekranu w pilocie)
    if (screen == Screen::kCalendar) continue;  // kalendarz tylko z wyboru ekranu w pilocie (widok dnia, tygodnia albo miesiąca)
    if (screen == Screen::kText) continue;      // własny napis: poza pokazem i poza "następny"
    out[count++] = screen;
  }
  return count;
}

bool applyCommand(Remote& remote, const Command& command, int64_t nowMs, const Settings& settings,
                  const ChoiceAvailability& avail) {
  const auto startOverride = [&](Screen screen, int minutes) {
    remote.showStartMs = 0;
    remote.showUntilMs = 0;
    remote.screenSet = true;
    remote.screen = screen;
    remote.startMs = nowMs;
    remote.untilMs = minutes > 0 ? nowMs + static_cast<int64_t>(minutes) * kMinuteMs : kUntilCancelled;
  };
  // Polecenia czasu: przestawiają czas wirtualny od chwili nowMs i przedłużają powrót do "teraz".
  const auto reanchor = [&](int64_t virtualNow) {
    remote.timeShifted = true;
    remote.timeBaseMs = clampTime(virtualNow);
    remote.timeAnchorMs = nowMs;
    remote.timeUntilMs = nowMs + static_cast<int64_t>(kTimeMachineMin) * kMinuteMs;
  };
  switch (command.kind) {
    case CommandKind::kShowScreen:
      if (!selectable(command.value) || command.minutes > kMaxManualMin) return false;
      // Heat bez wlaczonych heat map pokazalby BRAK DANYCH (audyt R4).
      if (command.value == static_cast<int>(Screen::kHeat) && !settings.heatEnabled) return false;
      // WIG20 i MAG 7 tylko przez wybór ekranu (sprawdza dane), inaczej pokazałyby BRAK DANYCH.
      if (command.value == static_cast<int>(Screen::kWig20) || command.value == static_cast<int>(Screen::kMag7)) return false;
      startOverride(static_cast<Screen>(command.value), command.minutes);
      return true;
    case CommandKind::kResume:
      remote.pinCountry = -1;
      remote.pinUntilMs = 0;
      remote.tickerPaused = false;
      remote.tickerSpeed = 1;
      remote.tickerUntilMs = 0;
      remote.screenSet = false;
      remote.showStartMs = 0;
      remote.showUntilMs = 0;
      remote.brightnessDelta = 0;
      remote.blank = false;
      remote.blankUntilMs = 0;
      remote.cinemaUntilMs = 0;
      remote.brightnessSet = -1;
      remote.brightnessUntilMs = 0;
      remote.unlockUntilMs = 0;
      remote.timeShifted = false;
      remote.timeDirection = 0;
      remote.timeUntilMs = 0;
      remote.sunMode = -1;
      remote.heatBoard = -2;
      remote.choice = -1;  // "wróć do planu" kończy też wybór ekranu z pilota
      remote.timedChoice = -1;
      remote.timedSinceMs = 0;
      remote.timedUntilMs = 0;
      remote.choiceSinceMs = 0;
      remote.choiceLost = 0;
      remote.choiceLostEntry = -1;
      remote.textStripUntilMs = 0;
      return true;
    case CommandKind::kTextStrip:
      if (command.minutes == 0) {
        remote.textStripUntilMs = 0;
        return true;
      }
      if (command.minutes != 15 && command.minutes != 60 && command.minutes != 180 && command.minutes != 1440) return false;
      if (settings.custom.text.text[0] == '\0') return false;
      remote.textStripUntilMs = nowMs + static_cast<int64_t>(command.minutes) * kMinuteMs;
      return true;
    case CommandKind::kNext:
    case CommandKind::kPrevious: {
      Screen list[kScreenCount];
      const int count = cycleScreens(nowMs, settings, list);
      if (count == 0) return false;
      const Screen current = resolve(remote, nowMs, settings, AutoLight(), avail).screen;
      int at = indexIn(list, count, current);
      const int step = command.kind == CommandKind::kNext ? 1 : count - 1;
      // Ekran spoza listy (np. wzornik): "następny" idzie od początku, "poprzedni" od końca.
      at = at < 0 ? (step == 1 ? 0 : count - 1) : (at + step) % count;
      // Trwające nadpisanie zachowuje swój koniec, inaczej startuje na kDefaultManualMin.
      const int64_t until = remote.screenSet ? remote.untilMs : nowMs + kDefaultManualMin * kMinuteMs;
      remote.showStartMs = 0;
      remote.showUntilMs = 0;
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
    case CommandKind::kBlank:  // minutes: na ile minut (0 i mniej: do włączenia)
      if (command.minutes > kMaxManualMin) return false;
      remote.blank = true;
      remote.blankUntilMs = command.minutes > 0 ? nowMs + static_cast<int64_t>(command.minutes) * kMinuteMs : kUntilCancelled;
      return true;
    case CommandKind::kUnblank:
      remote.blank = false;
      remote.blankUntilMs = 0;
      return true;
    case CommandKind::kHeatBoard:
      if (command.value < -1 || command.value > 3 || command.minutes > kMaxManualMin) return false;
      if (!settings.heatEnabled) return false;
      remote.heatBoard = command.value;
      if (command.minutes >= 0) startOverride(Screen::kHeat, command.minutes);
      return true;
    case CommandKind::kPinScreen: {
      if (command.value < 0 || command.value >= kChoiceEntries || command.minutes > kMaxManualMin) return false;
      const ChoiceEntry& entry = choiceEntry(command.value);
      const bool timed = command.minutes > 0;
      // Wiersz tylko na czas (F8) bez czasu: odrzucone (stałe odpytywanie adsb.fi poza zgodą).
      if (entry.timedOnly && !timed) return false;
      // Nieaktywny przycisk nie przełącza (brak ekranu, dane albo ustawienie): stan bez zmian.
      if (entry.group != ChoiceGroup::kQuotes && choiceStatus(command.value, settings, avail) != ChoiceStatus::kAvailable) {
        return false;
      }
      // Rysowanie na stałe: tylko zapisany rysunek (po restarcie tablica musi mieć co pokazać).
      if (entry.need == ChoiceNeed::kDrawing && !timed && avail.drawingPinned <= 0) return false;
      // Wybór zastępuje czasowe nadpisanie i pokaz (właściciel wybrał to właśnie teraz). NOTOWANIA czyści wybór.
      remote.screenSet = false;
      remote.showStartMs = 0;
      remote.showUntilMs = 0;
      remote.choiceLost = 0;
      remote.choiceLostEntry = -1;
      if (timed) {  // wybór na czas nie rusza wyboru na stałe: po upływie czasu tablica do niego wraca
        remote.timedChoice = command.value;
        remote.timedSinceMs = nowMs;
        remote.timedUntilMs = nowMs + static_cast<int64_t>(command.minutes) * kMinuteMs;
        return true;
      }
      remote.timedChoice = -1;  // wybór na stałe kończy trwający wybór na czas
      remote.timedSinceMs = 0;
      remote.timedUntilMs = 0;
      if (entry.group == ChoiceGroup::kQuotes) {
        remote.choice = -1;
        remote.choiceSinceMs = 0;
      } else {
        remote.choice = command.value;
        remote.choiceSinceMs = nowMs;
      }
      return true;
    }
    case CommandKind::kPalette:
      if (command.value < 0 || command.value > 2) return false;
      remote.palette = command.value;
      return true;
    case CommandKind::kSunBrightness:
      if (command.value != 0 && command.value != 1) return false;
      remote.sunMode = command.value;
      return true;
    case CommandKind::kCinema:
      if (command.value != 0 && command.value != 1) return false;
      remote.cinemaUntilMs = command.value == 1 ? nowMs + static_cast<int64_t>(kCinemaMin) * kMinuteMs : 0;
      return true;
    case CommandKind::kSetBrightness: {
      if (command.value < 0 || command.value > 100) return false;
      // Bez odblokowania suwak zatrzymuje się na kBrightnessSoftMax (miękka blokada).
      const int allowed = brightnessUnlocked(remote, nowMs) ? 100 : kBrightnessSoftMax;
      remote.brightnessSet = command.value < allowed ? command.value : allowed;
      remote.brightnessUntilMs = nowMs + static_cast<int64_t>(kBrightnessOverrideMin) * kMinuteMs;
      return true;
    }
    case CommandKind::kUnlockBrightness:
      if (command.value != 0 && command.value != 1) return false;
      if (command.value == 1) {
        remote.unlockUntilMs = nowMs + static_cast<int64_t>(kBrightnessUnlockMin) * kMinuteMs;
      } else {
        remote.unlockUntilMs = 0;
        if (remote.brightnessSet > kBrightnessSoftMax) remote.brightnessSet = kBrightnessSoftMax;
      }
      return true;
    case CommandKind::kChangeColors:
      if (command.value != 0 && command.value != 1) return false;
      remote.changeColors = command.value;
      return true;
    case CommandKind::kTimeSet: {
      if (command.minutes < 0 || command.minutes >= 24 * 60) return false;
      int year = 0, month = 0, day = 0;
      civilFromDays(command.value, year, month, day);
      if (year < 2000 || year > 2101) return false;
      reanchor(fromWarsaw(year, month, day, command.minutes / 60, command.minutes % 60));
      remote.timeDirection = 0;  // ustawienie daty zatrzymuje bieg
      return true;
    }
    case CommandKind::kTimeJump: {
      if (command.value < -1200 || command.value > 1200) return false;
      const LocalTime t = toWarsaw(viewTimeMs(remote, nowMs));
      const int total = t.year * 12 + (t.month - 1) + command.value;
      const int year = total / 12, month = total % 12 + 1;
      if (year < 2000 || year > 2101) return false;
      const int day = t.day < daysInMonth(year, month) ? t.day : daysInMonth(year, month);
      reanchor(fromWarsaw(year, month, day, t.hour, t.minute));
      remote.timeDirection = 0;
      return true;
    }
    case CommandKind::kTimeNow:
      remote.timeShifted = false;
      remote.timeDirection = 0;
      remote.timeUntilMs = 0;
      return true;
    case CommandKind::kTimeRun:
      if (command.value < -1 || command.value > 1) return false;
      reanchor(viewTimeMs(remote, nowMs));
      remote.timeDirection = command.value;
      return true;
    case CommandKind::kTimeRate:
      if (command.value < 0 || command.value >= kTimeRates) return false;
      reanchor(viewTimeMs(remote, nowMs));
      remote.timeRate = command.value;
      return true;
    case CommandKind::kPinCountry:
      if (command.value < -1 || command.value >= 36) return false;  // 36: liczba krajów rotacji (kRotationCountries)
      remote.pinCountry = command.value;
      remote.pinUntilMs = command.value >= 0 ? nowMs + static_cast<int64_t>(kPinMin) * kMinuteMs : 0;
      return true;
    case CommandKind::kTickerPause:
      if (command.value != 0 && command.value != 1) return false;
      remote.tickerPaused = command.value == 1;
      remote.tickerUntilMs = nowMs + static_cast<int64_t>(kPinMin) * kMinuteMs;
      return true;
    case CommandKind::kTickerSpeed:
      if (command.value < 0 || command.value > 2) return false;
      remote.tickerSpeed = command.value;
      remote.tickerUntilMs = nowMs + static_cast<int64_t>(kPinMin) * kMinuteMs;
      return true;
    case CommandKind::kShow:
      if (command.value != 0 && command.value != 1) return false;
      remote.screenSet = false;
      remote.showStartMs = command.value == 1 ? nowMs : 0;
      remote.showUntilMs = command.value == 1 ? nowMs + static_cast<int64_t>(kShowMin) * kMinuteMs : 0;
      return true;
    case CommandKind::kF8Trial:
      startOverride(Screen::kWarsaw, kF8TrialMin);
      return true;
  }
  return false;
}

void restoreChoice(Remote& remote, const Settings& settings) {
  const int index = choiceIndex(settings.pinnedGroup, settings.pinnedView);
  remote.choice = choicePersistable(index) ? index : -1;  // wiersz tylko na czas nie wraca po restarcie
  remote.timedChoice = -1;
  remote.timedSinceMs = 0;
  remote.timedUntilMs = 0;
  remote.choiceSinceMs = 0;
  remote.choiceLost = 0;
  remote.choiceLostEntry = -1;
}

bool validateChoice(Remote& remote, const Settings& settings, const ChoiceAvailability& avail) {
  if (remote.timedChoice >= 0) {  // wybór na czas, który stracił dane albo został wyłączony: kończy się bez śladu
    const ChoiceStatus timedStatus = choiceStatus(remote.timedChoice, settings, avail);
    if (timedStatus != ChoiceStatus::kAvailable && timedStatus != ChoiceStatus::kWaiting) {
      remote.timedChoice = -1;
      remote.timedSinceMs = 0;
      remote.timedUntilMs = 0;
    }
  }
  if (remote.choice < 0) return false;
  ChoiceStatus status = choiceStatus(remote.choice, settings, avail);
  // Rysowanie na stałe straciło zapisany rysunek (usunięty, plik uszkodzony): wraca NOTOWANIA.
  if (status == ChoiceStatus::kAvailable && choiceEntry(remote.choice).need == ChoiceNeed::kDrawing && avail.drawingPinned <= 0) {
    status = ChoiceStatus::kNoData;
  }
  if (status == ChoiceStatus::kAvailable || status == ChoiceStatus::kWaiting) return false;
  remote.choiceLostEntry = remote.choice;
  remote.choiceLost = static_cast<int>(status);
  remote.choice = -1;
  remote.choiceSinceMs = 0;
  return true;
}

void expireRemote(Remote& remote, int64_t nowMs) {
  if (remote.timedChoice >= 0 && nowMs >= remote.timedUntilMs) {  // czas minął: wraca wybór na stałe albo plan
    remote.timedChoice = -1;
    remote.timedSinceMs = 0;
    remote.timedUntilMs = 0;
  }
  if (remote.pinCountry >= 0 && nowMs >= remote.pinUntilMs) {
    remote.pinCountry = -1;
    remote.pinUntilMs = 0;
  }
  if (remote.tickerUntilMs != 0 && nowMs >= remote.tickerUntilMs) {
    remote.tickerPaused = false;
    remote.tickerSpeed = 1;
    remote.tickerUntilMs = 0;
  }
  if (remote.showStartMs != 0 && nowMs >= remote.showUntilMs) {
    remote.showStartMs = 0;
    remote.showUntilMs = 0;
  }
  if (remote.screenSet && remote.untilMs != kUntilCancelled && nowMs >= remote.untilMs) remote.screenSet = false;
  if (remote.blank && remote.blankUntilMs != kUntilCancelled && remote.blankUntilMs != 0 && nowMs >= remote.blankUntilMs) {
    remote.blank = false;
    remote.blankUntilMs = 0;
  }
  if (remote.cinemaUntilMs != 0 && nowMs >= remote.cinemaUntilMs) remote.cinemaUntilMs = 0;
  if (remote.textStripUntilMs != 0 && nowMs >= remote.textStripUntilMs) remote.textStripUntilMs = 0;
  if (remote.brightnessSet >= 0 && nowMs >= remote.brightnessUntilMs) {
    remote.brightnessSet = -1;
    remote.brightnessUntilMs = 0;
  }
  if (remote.timeShifted) {
    if (remote.timeUntilMs != 0 && nowMs >= remote.timeUntilMs) {  // bez poleceń przez godzinę: z powrotem do "teraz"
      remote.timeShifted = false;
      remote.timeDirection = 0;
      remote.timeUntilMs = 0;
    } else if (remote.timeDirection != 0) {
      const int64_t t = viewTimeMs(remote, nowMs);
      if (t <= kTimeMinMs || t >= kTimeMaxMs) {  // bieg doszedł do granicy zakresu: zatrzymuje się
        remote.timeBaseMs = t;
        remote.timeAnchorMs = nowMs;
        remote.timeDirection = 0;
      }
    }
  }
  if (remote.unlockUntilMs != 0 && nowMs >= remote.unlockUntilMs) {
    remote.unlockUntilMs = 0;
    if (remote.brightnessSet > kBrightnessSoftMax) remote.brightnessSet = kBrightnessSoftMax;
  }
}

bool brightnessUnlocked(const Remote& remote, int64_t nowMs) {
  return remote.unlockUntilMs != 0 && nowMs < remote.unlockUntilMs;
}

bool sunBrightnessOn(const Remote& remote, const Settings& settings) {
  return remote.sunMode >= 0 ? remote.sunMode != 0 : settings.sunBrightness;
}

Shown resolve(const Remote& remote, int64_t nowMs, const Settings& settings, const AutoLight& light,
              const ChoiceAvailability& avail) {
  // Plan własny: ekran zależny od danych bez danych to NOTOWANIA (planAvailable); pozostałe odcinki bez zmian.
  const Segment segment = planAvailable(segmentAt(nowMs, settings.schedule), settings, avail);
  Shown shown;
  shown.planned = segment.screen;
  shown.night = segment.night;
  shown.manual = remote.screenSet && (remote.untilMs == kUntilCancelled || nowMs < remote.untilMs);
  shown.screen = shown.manual ? remote.screen : segment.screen;
  shown.startMs = shown.manual ? remote.startMs : segment.startMs;
  shown.endMs = shown.manual ? remote.untilMs : segment.endMs;
  // Pokaz: kolejne ekrany z listy, każdy kShowSlotMs; zegar animacji ekranu liczy się od początku jego okienka.
  shown.show = !shown.manual && remote.showStartMs != 0 && nowMs >= remote.showStartMs && nowMs < remote.showUntilMs;
  if (shown.show) {
    Screen list[kScreenCount];
    const int count = cycleScreens(nowMs, settings, list);
    if (count > 0) {
      const int64_t slot = (nowMs - remote.showStartMs) / kShowSlotMs;
      shown.screen = list[slot % count];
      shown.startMs = remote.showStartMs + slot * kShowSlotMs;
      shown.endMs = shown.startMs + kShowSlotMs;
    } else {
      shown.show = false;
    }
  }
  // Wybór ekranu w pilocie: pod czasowym nadpisaniem i pokazem, nad planem. Bez dostępnego ekranu (dane, ustawienie)
  // zostaje plan, nigdy pusty ekran.
  // Wybór na czas (póki trwa i jest dostępny) jest nad wyborem na stałe.
  int chosen = remote.choice;
  bool timed = false;
  if (remote.timedChoice >= 0 && nowMs < remote.timedUntilMs &&
      choiceStatus(remote.timedChoice, settings, avail) == ChoiceStatus::kAvailable) {
    chosen = remote.timedChoice;
    timed = true;
  }
  const bool pinned = !shown.manual && !shown.show && chosen >= 0 &&
                      choiceStatus(chosen, settings, avail) == ChoiceStatus::kAvailable;
  shown.pinned = pinned;
  shown.timed = pinned && timed;
  if (pinned) {
    shown.screen = choiceEntry(chosen).screen;
    shown.startMs = timed ? remote.timedSinceMs : remote.choiceSinceMs;
    shown.endMs = timed ? remote.timedUntilMs : kUntilCancelled;
  }
  // Z planu jasność ma wygaszenie na brzegach odcinka; nadpisany ekran dostaje jasność pory doby.
  const bool fixedScreen = shown.manual || shown.pinned;  // bez wygaszenia na brzegach odcinka planu
  double base = fixedScreen ? (segment.night ? settings.brightnessNight : settings.brightnessDay)
                             : brightnessAt(segment, nowMs, settings);
  if (sunBrightnessOn(remote, settings)) {
    const double planBase = segment.night ? settings.brightnessNight : settings.brightnessDay;
    const double edge = !fixedScreen && planBase > 0 ? brightnessAt(segment, nowMs, settings) / planBase : 1;
    base = sunBrightnessPercent(nowMs, settings) * edge;
  }
  if (settings.autoBrightness && light.valid) {
    const double planBase = segment.night ? settings.brightnessNight : settings.brightnessDay;
    const double edge = !fixedScreen && planBase > 0 ? brightnessAt(segment, nowMs, settings) / planBase : 1;
    base = light.percent * edge;
  }
  // Suwak pilota zastępuje jasność z planu, Słońca i czujnika do "Wróć do planu" albo do upływu godziny.
  shown.sliderOn = remote.brightnessSet >= 0 && nowMs < remote.brightnessUntilMs;
  if (shown.sliderOn) base = remote.brightnessSet;
  else base += remote.brightnessDelta;
  shown.brightness = base < 0 ? 0 : (base > 100 ? 100 : base);
  shown.cinema = remote.cinemaUntilMs != 0 && nowMs < remote.cinemaUntilMs;
  if (shown.cinema && shown.brightness > kCinemaPercent) shown.brightness = kCinemaPercent;
  shown.blank = remote.blank;
  if (remote.blank) shown.brightness = 0;
  shown.palette = remote.palette >= 0 ? remote.palette : settings.mandelbrotPalette;
  shown.heatBoard = remote.heatBoard >= -1 ? remote.heatBoard : settings.heatBoard;
  if (shown.pinned && choiceEntry(chosen).board >= 0) shown.heatBoard = choiceEntry(chosen).board;
  if (!shown.manual && !shown.show && !shown.pinned) {  // ekran z planu własnego z widokiem (heat, kalendarz)
    shown.planBoard = planViewBoard(segment);
    shown.planCalendarView = planViewCalendar(segment);
    if (shown.planBoard >= 0) shown.heatBoard = shown.planBoard;
  }
  return shown;
}

Settings withRemote(const Settings& settings, const Remote& remote) {
  Settings s = settings;
  if (remote.palette >= 0) s.mandelbrotPalette = clampInt(remote.palette, 0, 2);
  if (remote.heatBoard >= -1) s.heatBoard = clampInt(remote.heatBoard, -1, 3);
  // Widok kalendarza z wyboru ekranu: numer widoku w grupie KALENDARZ (0 dzień, 1 tydzień, 2 miesiąc).
  const int chosen = remote.timedChoice >= 0 ? remote.timedChoice : remote.choice;  // wygasły wybór czasowy czyści expireRemote
  if (chosen >= 0 && !remote.screenSet && choiceEntry(chosen).screen == Screen::kCalendar) {
    s.calendarView = choiceEntry(chosen).view;
  }
  // Wybrana plansza heat map wygrywa z planszą z dawnego nadpisania, o ile nic czasowego nie jest teraz ustawione.
  if (chosen >= 0 && !remote.screenSet && choiceEntry(chosen).board >= 0) {
    s.heatBoard = clampInt(choiceEntry(chosen).board, -1, 3);
  }
  if (remote.changeColors >= 0) s.changePalette = clampInt(remote.changeColors, 0, 1);
  s.timeShifted = remote.timeShifted;
  s.pinnedCountry = remote.pinCountry;
  s.tickerPaused = remote.tickerPaused;
  s.tickerSpeed = remote.tickerSpeed;
  s.textOnStrip = remote.textStripUntilMs != 0 && s.custom.text.text[0] != '\0';  // wygasłe czyści expireRemote
  return s;
}

void applyPlanView(Settings& settings, const Shown& shown) {
  settings.viewEndMs = shown.timed ? shown.endMs : 0;  // "WRACA ZA N MIN" na ekranie napisu
  if (shown.planBoard >= 0) settings.heatBoard = clampInt(shown.planBoard, -1, 3);
  if (shown.planCalendarView >= 0) settings.calendarView = clampInt(shown.planCalendarView, 0, 2);
}

bool parseCommand(std::string_view name, int value, int minutes, Command& out) {
  struct Entry {
    std::string_view name;
    CommandKind kind;
  };
  static constexpr Entry kEntries[] = {
      {"ekran", CommandKind::kShowScreen}, {"plan", CommandKind::kResume},      {"nastepny", CommandKind::kNext},
      {"poprzedni", CommandKind::kPrevious}, {"jasniej", CommandKind::kBrighter}, {"ciemniej", CommandKind::kDimmer},
      {"wygas", CommandKind::kBlank},        {"wlacz", CommandKind::kUnblank},    {"paleta", CommandKind::kPalette}, {"heat", CommandKind::kHeatBoard},
      {"f8", CommandKind::kF8Trial},         {"slonce", CommandKind::kSunBrightness},
      {"kino", CommandKind::kCinema},        {"jasnosc", CommandKind::kSetBrightness},
      {"odblokuj", CommandKind::kUnlockBrightness}, {"kolory", CommandKind::kChangeColors},
      {"czas", CommandKind::kTimeSet},       {"skok", CommandKind::kTimeJump},   {"teraz", CommandKind::kTimeNow},
      {"bieg", CommandKind::kTimeRun},       {"tempo", CommandKind::kTimeRate},
      {"pokaz", CommandKind::kShow},       {"kraj", CommandKind::kPinCountry},
      {"tasma", CommandKind::kTickerPause}, {"tasmatempo", CommandKind::kTickerSpeed},
      {"wybor", CommandKind::kPinScreen},     {"napispasek", CommandKind::kTextStrip},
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
