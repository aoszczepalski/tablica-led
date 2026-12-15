// Mostek między rdzeniem a stroną. Sam niczego nie rysuje i nie decyduje: przekazuje wywołania.
// Układ tablicy wyników musi zgadzać się z sim/web/rdzen.js.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "aktualizacja.h"
#include "alarmy_zapis.h"
#include "calendar_data.h"
#include "civil_time.h"
#include "data_model.h"
#include "ekrany_pomocnicze.h"
#include "f8_data.h"
#include "heat_data.h"
#include "spolki_data.h"
#include "framebuffer.h"
#include "light.h"
#include "napis_zapis.h"
#include "panel_model.h"
#include "pilot.h"
#include "plan_zapis.h"
#include "power_estimate.h"
#include "remote.h"
#include "render.h"
#include "rysunki.h"
#include "samotest.h"
#include "scheduler.h"
#include "settings.h"
#include "sha256.h"
#include "wifi_wynik.h"

#define TL_EXPORT(name) extern "C" __attribute__((export_name(#name), used, visibility("default")))

using namespace tablica;

namespace {

constexpr int kPixels = kWidth * kHeight;
constexpr int kMaxSegments = 512;
constexpr int kResultSize = kMaxSegments * 3;

FrameBuffer frame;
uint8_t preview[kPixels * 4];  // RGBA do canvasa
double result[kResultSize];
Segment segments[kMaxSegments];
Settings settings;
Remote remote;  // ręczne sterowanie: te same polecenia co pilot z telefonu
BoardData board;  // ostatnio wczytany dane.json
LightController lightController;  // automatyczna jasność z suwaka "światło w pokoju"
bool lightAuto = false;
bool sunOn = true;  // jasność według Słońca
double sunDayAlt = 6, sunNightAlt = -6;
double lightLux = 100;
double lastShownBrightness = 0;
double lastRequestedBrightness = 0;  // jasność przed ogranicznikiem prądu (do stanu pilota)
int pinnedGroupSel = -1, pinnedViewSel = -1;  // wybór na stałe zapisany przez stronę (jak NVS na tablicy)
std::string choiceText;
int changePaletteSel = 0;  // kolory zmian z pilota (przeżywają tl_settings)
std::string pilotJson;  // ostatni stan pilota (JSON jak /api/stan tablicy)
std::string pilotDiagnosticsJson;  // jak /api/diagnostyka
bool limitPower = true;  // wyłączany tylko w symulatorze, żeby zobaczyć klatkę bez ogranicznika
constexpr int kDataCapacity = 1000000;
char dataText[kDataCapacity];  // tu strona wpisuje treść pliku
// Ekran F8: wybrane nagranie, trasy testowe i odtwarzanie.
F8Recording recording;
F8RouteList routes;
F8Playback playback;
bool recordingLoaded = false;
// Heat mapy: plik heatmapy.json wpisany pod tl_data_ptr i wybrana plansza (-1 rotacja).
HeatBoards heatBoards;
// WIG20 i MAG 7: plik spolki.json wpisany pod tl_data_ptr.
SpolkiData spolkiData;
int heatBoardSelected = -1;
// Kalendarz: plik kalendarz.json wpisany pod tl_data_ptr i wybrany widok (0 dzień, 1 tydzień, 2 miesiąc).
CalendarData calendarData;
int calendarViewSelected = 0;

// Rysowanie z telefonu (C11): ta sama usługa co na tablicy (firmware/logika/rysunki.cpp), pamięć plików w zwykłych tablicach
// (rysunki giną po odświeżeniu strony). Strona pilota dostaje ją przez przejściówkę (sim/web/pilot_adapter.js).
class SimFiles : public fw::RysFiles {
 public:
  int32_t size(int slot) override { return valid(slot) && present_[slot] ? static_cast<int32_t>(data_[slot].size()) : -1; }
  bool read(int slot, uint32_t offset, uint8_t* dst, size_t count) override {
    if (!valid(slot) || !present_[slot] || static_cast<size_t>(offset) + count > data_[slot].size()) return false;
    std::memcpy(dst, data_[slot].data() + offset, count);
    return true;
  }
  bool writeBegin(int) override { tmp_.clear(); writing_ = true; return true; }
  bool write(const uint8_t* data, size_t count) override {
    if (!writing_) return false;
    tmp_.insert(tmp_.end(), data, data + count);
    return true;
  }
  bool writeCommit(int slot) override {
    if (!writing_ || !valid(slot)) return false;
    data_[slot] = tmp_;
    present_[slot] = true;
    writing_ = false;
    return true;
  }
  void writeAbort() override { writing_ = false; tmp_.clear(); }
  bool remove(int slot) override {
    if (!valid(slot)) return false;
    data_[slot].clear();
    present_[slot] = false;
    return true;
  }
  uint32_t freeBytes() override { return 1u << 20; }

 private:
  static bool valid(int slot) { return slot >= 0 && slot <= fw::kDrawSlots; }
  std::vector<uint8_t> data_[fw::kDrawSlots + 1];
  bool present_[fw::kDrawSlots + 1] = {};
  std::vector<uint8_t> tmp_;
  bool writing_ = false;
};
SimFiles simFiles;
fw::DrawingService drawingService(simFiles);
bool drawingLiveShown = false;  // ostatnia klatka pokazywała bieżące płótno (wybór na czas)
int drawingSlotOut = 0;
std::string drawingJson;

// Własny napis i odliczania (C5): jak pamięć nieulotna tablicy, ale giną po odświeżeniu strony.
CustomContent simContent;
// Alarmy cen (C6): progi i stany tylko w pamięci strony; ocena jak na tablicy, przed rysowaniem.
AlarmConfig simAlarms;
AlarmState simAlarmState;
AlarmBanners simBanners;
std::string simAlarmJson;
int64_t simNowMs = 0;  // ostatni czas z rysowania albo polecenia (odliczania liczą się od niego)

// Dostępność wyboru jak na tablicy: rysowanie ma pamięć, a "na stałe" wymaga zapisanego rysunku w buforze do pokazania.
ChoiceAvailability simAvailability() {
  ChoiceAvailability avail = choiceAvailability(board, true);
  avail.customPages = customPages(simContent, simNowMs);
  avail.drawingReady = true;
  avail.drawingPinned = drawingService.pinnedSlot() >= 0 ? 1 : 0;
  return avail;
}

// Plan własny doby: jak zapis w pamięci tablicy, ale ginie po odświeżeniu strony.
UserPlan simPlan;
uint32_t simPlanVersion = 0;
int64_t simPlanSaveMs = -1000000;
std::string simPlanJson;

// Udawana aktualizacja programu (C2): ten sam sterownik i przebieg co na tablicy (firmware/logika/aktualizacja), ale
// "wydanie" i "plik programu" powstają tutaj. Nic nie jest pobierane ani instalowane; strona pokazuje napis SYMULACJA.
constexpr uint32_t kSimImageBytes = 256 * 1024;   // udawany plik programu
constexpr int kSimStepsPerPoll = 8;               // kroków przebiegu na jedno zapytanie strony
constexpr int64_t kSimRestartMs = 3000;
constexpr int64_t kSimConfirmMs = 30 * 1000;      // skrócone "czeka na potwierdzenie" (na tablicy 5 minut)
constexpr const char* kSimNewVersion = "udawana";

bool simInstalled = false;
int64_t simBootMs = 0;
int64_t simRestartAtMs = 0;
int64_t simConfirmUntilMs = 0;

class SimUpdatePort : public fw::UpdatePort {
 public:
  int64_t now = 0;

  int64_t nowMs() override { return now; }
  bool online() override { return true; }
  bool pendingVerify() override { return now < simConfirmUntilMs; }
  size_t largestInternalBlock() override { return 2 * fw::kOtaMinInternalBlock; }
  uint8_t* allocate(size_t bytes, bool) override { return static_cast<uint8_t*>(std::malloc(bytes)); }
  void release(uint8_t* buffer) override { std::free(buffer); }
  bool open(const char* url, int64_t& contentLength) override {
    at_ = 0;
    image_ = std::strstr(url, "wersja.json") == nullptr;
    if (!image_) describe();
    contentLength = image_ ? static_cast<int64_t>(kSimImageBytes) : static_cast<int64_t>(std::strlen(text_));
    return true;
  }
  int read(uint8_t* dst, size_t capacity) override {
    const size_t total = image_ ? kSimImageBytes : std::strlen(text_);
    size_t count = total - at_;
    if (count > capacity) count = capacity;
    for (size_t i = 0; i < count; ++i) dst[i] = image_ ? imageByte(at_ + i) : static_cast<uint8_t>(text_[at_ + i]);
    at_ += count;
    return static_cast<int>(count);
  }
  void close() override {}
  uint32_t slotBytes() override { return fw::kOtaMaxImageBytes; }
  bool otaBegin() override { return true; }
  bool otaWrite(const uint8_t*, size_t) override { return true; }
  bool otaEnd() override { return true; }
  void otaAbort() override {}
  bool otaActivate() override { return true; }

 private:
  static uint8_t imageByte(size_t i) { return static_cast<uint8_t>(i * 31 + (i >> 8)); }
  void describe() {
    fw::Sha256 sha;
    for (size_t i = 0; i < kSimImageBytes; ++i) {
      const uint8_t byte = imageByte(i);
      sha.update(&byte, 1);
    }
    uint8_t digest[fw::kSha256Bytes] = {};
    sha.finish(digest);
    char hex[2 * fw::kSha256Bytes + 1] = {};
    for (size_t i = 0; i < fw::kSha256Bytes; ++i) std::snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    std::snprintf(text_, sizeof text_,
                  "{\"wersja\":\"%s\",\"numer\":2,\"rozmiar\":%u,\"sha256\":\"%s\","
                  "\"opis\":\"SYMULACJA: udawane wydanie, nic nie jest pobierane.\"}",
                  kSimNewVersion, static_cast<unsigned>(kSimImageBytes), hex);
  }
  char text_[320] = {};
  size_t at_ = 0;
  bool image_ = false;
};

SimUpdatePort simPort;
fw::UpdateController simUpdate;
fw::UpdateRun* simRun = nullptr;
std::string simAktText;

const char* simVersion() { return simInstalled ? kSimNewVersion : "symulator"; }

// Udawany restart po udanej instalacji.
void simUpdateTick(int64_t now) {
  if (simBootMs == 0) simBootMs = now;
  simPort.now = now;
  if (simRestartAtMs > 0 && now >= simRestartAtMs) {
    simRestartAtMs = 0;
    simInstalled = true;
    simBootMs = now;
    simConfirmUntilMs = now + kSimConfirmMs;
    simUpdate = fw::UpdateController();
  }
}

void simUpdateSteps(int64_t now) {
  if (simRun == nullptr && simUpdate.hasJob()) {
    simRun = new fw::UpdateRun(simUpdate, simPort, simInstalled ? 2 : 1, simVersion());
  }
  for (int i = 0; i < kSimStepsPerPoll && simRun != nullptr; ++i) {
    if (simRun->step()) continue;
    if (simRun->restartWanted()) simRestartAtMs = now + kSimRestartMs;
    delete simRun;
    simRun = nullptr;
  }
}

}  // namespace

TL_EXPORT(tl_frame_ptr) const uint8_t* tl_frame_ptr() { return reinterpret_cast<const uint8_t*>(frame.data()); }
TL_EXPORT(tl_preview_ptr) const uint8_t* tl_preview_ptr() { return preview; }
TL_EXPORT(tl_result_ptr) const double* tl_result_ptr() { return result; }
TL_EXPORT(tl_warn_amps) double tl_warn_amps() { return kWarnAmps; }
TL_EXPORT(tl_fuse_amps) double tl_fuse_amps() { return kFuseAmps; }

TL_EXPORT(tl_settings)
void tl_settings(int dayStartMin, int nightStartMin, int brightnessDay, int brightnessNight, int colorBits,
                 int fadeMs, int powerLimitOn, double wattsBlack, double wattsGray, int mandelbrotPalette) {
  limitPower = powerLimitOn != 0;
  Settings s;
  s.schedule.dayStartMin = dayStartMin;
  s.schedule.nightStartMin = nightStartMin;
  s.brightnessDay = brightnessDay;
  s.brightnessNight = brightnessNight;
  s.colorBits = colorBits;
  s.fadeMs = fadeMs;
  s.mandelbrotPalette = mandelbrotPalette;
  s.changePalette = changePaletteSel;
  s.pinnedGroup = pinnedGroupSel;
  s.pinnedView = pinnedViewSel;
  s.custom = simContent;
  s.schedule.plan = simPlan;
  s.f8Enabled = true;  // symulator ma nagrania samolotów, więc F8 jest na liście "następny"
  s.heatEnabled = true;
  s.heatBoard = heatBoardSelected;
  s.calendarView = calendarViewSelected;
  // Kalibracja watomierzem (0 = model domyślny).
  s.power = calibratedPower(wattsBlack, wattsGray, s.colorBits);
  s.autoBrightness = lightAuto;
  s.sunBrightness = sunOn;
  s.sunDayAltitude = sunDayAlt;
  s.sunNightAltitude = sunNightAlt;
  settings = sanitized(s);
}

// Automatyczna jasność: włącznik i odczyt "czujnika" w luksach (suwak na stronie). Wołać po tl_settings.
// Jasność według Słońca: włącznik i progi wysokości Słońca (stopnie). Wołać po tl_settings.
TL_EXPORT(tl_sun)
void tl_sun(int on, double dayAltitude, double nightAltitude) {
  sunOn = on != 0;
  sunDayAlt = dayAltitude;
  sunNightAlt = nightAltitude;
  settings.sunBrightness = sunOn;
  settings.sunDayAltitude = dayAltitude;
  settings.sunNightAltitude = nightAltitude;
  settings = sanitized(settings);
}

TL_EXPORT(tl_light)
void tl_light(int autoOn, double lux) {
  if (autoOn != 0 && !lightAuto) lightController.reset();
  lightAuto = autoOn != 0;
  lightLux = lux;
  settings.autoBrightness = lightAuto;
}

TL_EXPORT(tl_data_ptr) char* tl_data_ptr() { return dataText; }
TL_EXPORT(tl_data_capacity) int tl_data_capacity() { return kDataCapacity; }

// Heat mapy: treść heatmapy.json wpisana pod tl_data_ptr. 1 = wczytane (wynik[0] = liczba plansz), 0 = plik zły.
TL_EXPORT(tl_heat_data)
int tl_heat_data(int length) {
  if (length < 0 || length > kDataCapacity ||
      parseHeatBoards(std::string_view(dataText, static_cast<std::size_t>(length)), heatBoards) != ParseStatus::kOk) {
    return 0;
  }
  board.heat = &heatBoards;
  result[0] = static_cast<double>(heatBoards.boards.size());
  return 1;
}

// WIG20 i MAG 7: treść spolki.json wpisana pod tl_data_ptr. 1 = wczytane (wynik[0] = pozycje WIG20, wynik[1] = MAG 7), 0 = plik zły.
TL_EXPORT(tl_spolki_data)
int tl_spolki_data(int length) {
  if (length < 0 || length > kDataCapacity ||
      parseSpolki(std::string_view(dataText, static_cast<std::size_t>(length)), spolkiData) != ParseStatus::kOk) {
    return 0;
  }
  board.spolki = &spolkiData;
  result[0] = static_cast<double>(spolkiData.wig20.items.size());
  result[1] = static_cast<double>(spolkiData.mag7.items.size());
  return 1;
}

// Kalendarz: treść kalendarz.json wpisana pod tl_data_ptr. 1 = wczytane (wynik[0] = liczba wpisów), 0 = plik zły.
TL_EXPORT(tl_calendar_data)
int tl_calendar_data(int length) {
  if (length < 0 || length > kDataCapacity ||
      parseCalendar(std::string_view(dataText, static_cast<std::size_t>(length)), calendarData) != ParseStatus::kOk) {
    return 0;
  }
  board.calendar = &calendarData;
  result[0] = static_cast<double>(calendarData.events.size());
  return 1;
}

// Widok kalendarza: 0 dzień, 1 tydzień, 2 miesiąc. Działa od następnego tl_settings.
TL_EXPORT(tl_calendar_view)
void tl_calendar_view(int view) {
  calendarViewSelected = view;
  settings.calendarView = view;
  settings = sanitized(settings);
}

// Wybór planszy heat map: 0-3 albo -1 (rotacja). Działa od następnego tl_settings.
TL_EXPORT(tl_heat_board)
void tl_heat_board(int index) {
  heatBoardSelected = index;
  settings.heatBoard = index;
  settings = sanitized(settings);
}

// Nagranie samolotów wpisane pod tl_data_ptr. 1 = wczytane (zwraca też długość w sekundach).
TL_EXPORT(tl_f8_recording)
int tl_f8_recording(int length) {
  recordingLoaded = false;
  if (length < 0 || length > kDataCapacity ||
      !parseF8Recording(std::string_view(dataText, static_cast<std::size_t>(length)), recording)) {
    return 0;
  }
  playback.start(&recording);
  recordingLoaded = true;
  result[0] = static_cast<double>(recording.lengthMs()) / 1000;
  result[1] = static_cast<double>(recording.startMs);
  return 1;
}

// Trasy testowe (zmyślone) do nagrań, wpisane pod tl_data_ptr.
TL_EXPORT(tl_f8_routes)
int tl_f8_routes(int length) {
  if (length < 0 || length > kDataCapacity) return 0;
  return parseF8Routes(std::string_view(dataText, static_cast<std::size_t>(length)), routes) ? 1 : 0;
}

TL_EXPORT(tl_data_clear)
void tl_data_clear() {
  board = BoardData{};
  board.heat = heatBoards.boards.empty() ? nullptr : &heatBoards;
  board.spolki = spolkiData.wig20.items.empty() && spolkiData.mag7.items.empty() ? nullptr : &spolkiData;
  board.calendar = calendarData.events.empty() ? nullptr : &calendarData;
}

// Ostatnie pobranie odrzucone (token): dane zostają, tablica pokazuje je jako stare.
TL_EXPORT(tl_access_denied)
void tl_access_denied(int denied) { board.accessDenied = denied != 0; }

// Czyta dane.json wpisany pod tl_data_ptr. Wynik jak ParseStatus (0 = w porządku); wtedy w tablicy
// wyników: czy mock, liczba krajów, liczba notowań, czas wygenerowania (0 = brak).
TL_EXPORT(tl_data_load)
int tl_data_load(int length) {
  if (length < 0 || length > kDataCapacity) return static_cast<int>(ParseStatus::kNotData);
  const ParseStatus status = parseBoardData(std::string_view(dataText, static_cast<std::size_t>(length)), board);
  if (status == ParseStatus::kOk) {
    result[0] = board.mock ? 1.0 : 0.0;
    result[1] = static_cast<double>(board.countries.size());
    result[2] = static_cast<double>(board.ticker.size());
    result[3] = board.generatedMs == kNoTime ? 0.0 : static_cast<double>(board.generatedMs);
  }
  return static_cast<int>(status);
}

TL_EXPORT(tl_local_to_utc)
double tl_local_to_utc(int year, int month, int day, int hour, int minute) {
  return static_cast<double>(fromWarsaw(year, month, day, hour, minute));
}

// Polecenie pilota (core/remote): kind 0-9 jak CommandKind, value i minutes jak w Command, nowMs czas symulacji.
// Zwraca 1, gdy polecenie jest poprawne.
TL_EXPORT(tl_remote)
int tl_remote(int kind, int value, int minutes, double nowMs) {
  if (kind < 0 || kind > static_cast<int>(CommandKind::kF8Trial)) return 0;
  const Command command{static_cast<CommandKind>(kind), value, minutes};
  return applyCommand(remote, command, static_cast<int64_t>(nowMs), settings) ? 1 : 0;
}

// Wybór ekranu z pilota (core/screen_choice): numer wiersza tabeli, 0 (NOTOWANIA) czyści wybór. Zwraca 1, gdy przyjęty;
// nieaktywny wiersz (brak ekranu, dane, ustawienie) zwraca 0 i niczego nie zmienia.
TL_EXPORT(tl_choice)
int tl_choice(int entry, double nowMs) {
  const Command command{CommandKind::kPinScreen, entry, 0};
  return applyCommand(remote, command, static_cast<int64_t>(nowMs), settings, simAvailability()) ? 1 : 0;
}

// Status wiersza tabeli wyboru (ChoiceStatus: 0 dostępny, 1 niezaprogramowany, 2 wyłączony, 3 brak danych, 4 czekam).
TL_EXPORT(tl_choice_status)
int tl_choice_status(int entry) {
  return static_cast<int>(choiceStatus(entry, settings, simAvailability()));
}

// Wybór ekranu z pilota z czasem (kPinScreen): minutes 0 na stałe, więcej: na tyle minut. 1 = przyjęty.
TL_EXPORT(tl_choice_timed)
int tl_choice_timed(int entry, int minutes, double nowMs) {
  const Command command{CommandKind::kPinScreen, entry, minutes};
  return applyCommand(remote, command, static_cast<int64_t>(nowMs), settings, simAvailability()) ? 1 : 0;
}

// Wybór na stałe do zapisu w przeglądarce (jak klucz "wybor" w NVS tablicy): tekst "1:identyfikator" albo pusty. Tryby
// czasowe i F8 nie są zapisywane. Zwraca długość, wskaźnik: tl_choice_text_ptr.
TL_EXPORT(tl_choice_text)
int tl_choice_text() {
  choiceText = remote.choice >= 0 && choicePersistable(remote.choice) ? pinnedChoiceText(remote.choice) : std::string();
  return static_cast<int>(choiceText.size());
}
TL_EXPORT(tl_choice_text_ptr) const char* tl_choice_text_ptr() { return choiceText.data(); }

// "Start tablicy": odtwarza zapisany wybór (tekst pod tl_data_ptr), tak jak restoreChoice po starcie. Przepada wszystko poza
// wyborem na stałe (wybór na czas znika). 1 = wybór odtworzony.
TL_EXPORT(tl_choice_restore)
int tl_choice_restore(int length) {
  const int index = length > 0 && length < 100
      ? pinnedChoiceFromText(std::string_view(dataText, static_cast<std::size_t>(length))) : -1;
  if (index >= 0) {
    pinnedGroupSel = static_cast<int>(choiceEntry(index).group);
    pinnedViewSel = choiceEntry(index).view;
  } else {
    pinnedGroupSel = pinnedViewSel = -1;
  }
  settings.pinnedGroup = pinnedGroupSel;
  settings.pinnedView = pinnedViewSel;
  restoreChoice(remote, settings);
  return remote.choice >= 0 ? 1 : 0;
}

// Identyfikator wiersza tabeli wyboru (np. "kalendarz.tydzien") i liczba wierszy: strona nie ma własnej listy ekranów.
TL_EXPORT(tl_choice_count) int tl_choice_count() { return kChoiceEntries; }
TL_EXPORT(tl_choice_id) const char* tl_choice_id(int entry) { return choiceEntry(entry).id; }
// 1: wiersz tylko na czas (F8).
TL_EXPORT(tl_choice_timed_only) int tl_choice_timed_only(int entry) { return choiceEntry(entry).timedOnly ? 1 : 0; }

// Polecenie pilota tak, jak przychodzi z telefonu: nazwa, v i min jako teksty (tl_data_ptr: "nazwa\0v\0min\0", długości
// w argumentach), rozbiór ten sam co w firmware (fw::commandFromArgs). 1 = przyjęte, 0 = błędne.
TL_EXPORT(tl_pilot_command)
int tl_pilot_command(int nameLen, int valueLen, int minLen, double nowMs) {
  if (nameLen < 0 || valueLen < 0 || minLen < 0 || nameLen + valueLen + minLen + 3 > kDataCapacity) return 0;
  const char* name = dataText;
  const char* value = name + nameLen + 1;
  const char* minutes = value + valueLen + 1;
  Command command;
  if (!fw::commandFromArgs(std::string_view(name, static_cast<std::size_t>(nameLen)),
                           std::string_view(value, static_cast<std::size_t>(valueLen)),
                           std::string_view(minutes, static_cast<std::size_t>(minLen)), command)) {
    return 0;
  }
  const int64_t now = static_cast<int64_t>(nowMs);
  if (command.kind == CommandKind::kChangeColors) { changePaletteSel = command.value; settings.changePalette = command.value; }
  return applyCommand(remote, command, now, settings, simAvailability()) ? 1 : 0;
}

// Polecenie z treścią (napis zapytania pod tl_data_ptr): 0 to nie takie polecenie, 1 wykonane, -1 odrzucone.
TL_EXPORT(tl_content_command)
int tl_content_command(int length, double nowMs) {
  if (length < 0 || length > kDataCapacity) return -1;
  simNowMs = static_cast<int64_t>(nowMs);
  const char* error = "";
  const fw::ContentChange change = fw::applyContentCommand(std::string_view(dataText, static_cast<std::size_t>(length)), simNowMs,
                                                           simContent, error);
  if (change == fw::ContentChange::kNotMine) {
    const fw::AlarmCommand alarm = fw::applyAlarmCommand(std::string_view(dataText, static_cast<std::size_t>(length)), simAlarms,
                                                         simAlarmState, error);
    if (alarm == fw::AlarmCommand::kNotMine) return 0;
    return alarm == fw::AlarmCommand::kError ? -1 : 1;
  }
  if (change == fw::ContentChange::kError) return -1;
  settings.custom = simContent;
  if (simContent.text.text[0] == '\0') remote.textStripUntilMs = 0;
  return 1;
}

// Stan jako /api/stan tablicy: ten sam kod (fw::statusJsonInto), pola z rdzenia. Diagnostyka sprzętu zostaje pusta.
// Wołać po tl_render z tym samym czasem. Zwraca długość tekstu; wskaźnik: tl_pilot_json_ptr.
TL_EXPORT(tl_pilot_status)
int tl_pilot_status(double nowMs) {
  const int64_t now = static_cast<int64_t>(nowMs);
  const AutoLight autoLight = lightController.state(now, settings);
  const ChoiceAvailability avail = simAvailability();
  const Shown shown = resolve(remote, now, settings, autoLight, avail);
  fw::PilotStatus st;
  simUpdateTick(now);
  st.version = simVersion();
  st.updatePending = now < simConfirmUntilMs;
  st.confirmSeconds = st.updatePending ? static_cast<int>((simConfirmUntilMs - now) / 1000) : 0;
  st.uptimeS = (now - simBootMs) / 1000;
  st.planOwn = settings.schedule.plan.enabled;
  st.planVersion = simPlanVersion;
  // Dwie znane sieci w Diagnostyce: nazwy udawane, symulator nie ma WiFi.
  st.ip = "symulacja";
  st.wifiNetCount = 2;
  st.wifiNetNumber = 1;
  st.wifiNetName = "SYMULACJA-DOM";
  st.wifiNet1 = "SYMULACJA-DOM";
  st.wifiNet2 = "SYMULACJA-TELEFON";
  st.wifiNetResult[0] = static_cast<int>(fw::WifiResult::kConnected);
  st.screen = static_cast<int>(shown.screen);
  st.manual = shown.manual;
  st.manualUntilMs = shown.manual && shown.endMs != kUntilCancelled ? shown.endMs : -1;
  st.brightness = lastShownBrightness;
  st.requestedBrightness = lastRequestedBrightness;
  st.brightnessDelta = remote.brightnessDelta;
  st.sunBrightness = sunBrightnessOn(remote, settings);
  st.sunMode = remote.sunMode;
  st.changeColors = settings.changePalette;
  st.blankUntilMs = remote.blank && remote.blankUntilMs != kUntilCancelled ? remote.blankUntilMs : 0;
  st.cinemaUntilMs = remote.cinemaUntilMs;
  st.showUntilMs = shown.show ? remote.showUntilMs : 0;
  st.pinnedCountry = remote.pinCountry;
  st.pinUntilMs = remote.pinCountry >= 0 ? remote.pinUntilMs : 0;
  st.tickerPaused = remote.tickerPaused;
  st.tickerSpeed = remote.tickerSpeed;
  st.tickerUntilMs = remote.tickerUntilMs;
  st.sliderPercent = remote.brightnessSet;
  st.sliderUntilMs = remote.brightnessSet >= 0 ? remote.brightnessUntilMs : 0;
  st.unlockUntilMs = remote.unlockUntilMs;
  st.currentLimitAmps = effectiveLimitAmps(settings.powerLimitAmps);
  st.timeShifted = remote.timeShifted;
  st.viewTimeMs = viewTimeMs(remote, now);
  st.timeDirection = remote.timeDirection;
  st.timeRate = remote.timeRate;
  st.timeUntilMs = remote.timeShifted ? remote.timeUntilMs : 0;
  st.ampsAt100 = estimateAmps(frame, settings.colorBits, 100, settings.power);
  st.idleAmps = settings.power.idleAmps;
  st.nowAmps = estimateAmps(frame, settings.colorBits, lastShownBrightness, settings.power);
  st.avgAmps = st.nowAmps;
  st.avgSeconds = 1;
  st.amps = st.nowAmps;
  st.blank = shown.blank;
  st.palette = shown.palette;
  st.heatBoard = shown.heatBoard;
  st.choice = remote.choice;
  st.choiceLost = remote.choiceLost;
  st.choiceLostEntry = remote.choiceLostEntry;
  st.timedChoice = remote.timedChoice;
  st.timedChoiceUntilMs = remote.timedChoice >= 0 ? remote.timedUntilMs : 0;
  for (int i = 0; i < kChoiceEntries; ++i) st.choiceState[i] = static_cast<int>(choiceStatus(i, settings, avail));
  st.nowMs = now;
  st.dataGeneratedMs = board.generatedMs == kNoTime ? 0 : board.generatedMs;
  st.accessDenied = board.accessDenied;
  st.f8Enabled = settings.f8Enabled;
  st.drawSession = drawingService.sessionActive();
  st.drawSaved = drawingService.savedCount();
  st.drawPinned = drawingService.pinnedSlot();
  st.drawUndo = drawingService.undoCount();
  st.custom = settings.custom;
  fw::fillAlarmStatus(simAlarms, simAlarmState, st.alarms);
  st.textStripUntilMs = remote.textStripUntilMs;
  st.lux = -1;
  st.autoPercent = autoLight.valid ? autoLight.percent : -1;
  fw::statusJsonInto(st, pilotJson);
  fw::diagnosticsJsonInto(st, pilotDiagnosticsJson);
  return static_cast<int>(pilotJson.size());
}
TL_EXPORT(tl_pilot_json_ptr) const char* tl_pilot_json_ptr() { return pilotJson.data(); }
// GET /api/diagnostyka: tekst z ostatniego tl_pilot_status (długość; wskaźnik: tl_pilot_diag_ptr).
TL_EXPORT(tl_pilot_diag) int tl_pilot_diag() { return static_cast<int>(pilotDiagnosticsJson.size()); }
TL_EXPORT(tl_pilot_diag_ptr) const char* tl_pilot_diag_ptr() { return pilotDiagnosticsJson.data(); }

// GET /api/alarmy: zwraca długość tekstu; wskaźnik: tl_alarms_json_ptr.
TL_EXPORT(tl_alarms_json)
int tl_alarms_json() {
  fw::alarmsJsonInto(simAlarmJson, simAlarms, simAlarmState);
  return static_cast<int>(simAlarmJson.size());
}
TL_EXPORT(tl_alarms_json_ptr) const char* tl_alarms_json_ptr() { return simAlarmJson.data(); }

// screen: -1 ekran z planu albo z pilota (tl_remote), inaczej wymuszony numer ekranu (testy).
// brightnessMode: 0 jasność z planu i pilota, 1 dzień, 2 noc.
// panelLook: 1 = podgląd z gammą i jasnością, 0 = surowe kolory z makiet.
TL_EXPORT(tl_render)
void tl_render(double nowMs, double screenMs, int screen, int brightnessMode, int panelLook) {
  const auto now = static_cast<int64_t>(nowMs);
  simNowMs = now;
  expireRemote(remote, now);
  validateChoice(remote, settings, simAvailability());  // jak tablica: wybór bez danych wraca do NOTOWAN
  evaluateAlarms(board, simAlarms, simAlarmState, now);
  alarmBanners(simAlarms, simAlarmState, simBanners);
  board.alarms = &simBanners;
  const Segment segment = segmentAt(now, settings.schedule);
  const bool forced = screen >= 0 && screen < kScreenCount;
  if (settings.autoBrightness) {
    lightController.update(now, lightLux, estimateSelfLux(frame, lastShownBrightness, settings), settings);
  }
  const AutoLight autoLight = lightController.state(now, settings);
  Shown shown = resolve(remote, now, settings, autoLight, simAvailability());
  if (forced) {  // wymuszenie z testów: jasność pory doby bez wygaszenia na brzegach planu
    shown.screen = static_cast<Screen>(screen);
    double base = segment.night ? settings.brightnessNight : settings.brightnessDay;
    base += remote.brightnessDelta;
    shown.brightness = remote.blank ? 0 : (base < 0 ? 0 : (base > 100 ? 100 : base));
  }
  Settings drawing = withRemote(settings, remote);
  applyPlanView(drawing, shown);
  if (shown.screen == Screen::kWarsaw && recordingLoaded) {
    static F8Layers* const layers = createF8Layers(nullptr);
    const F8Home home = settings.homeShown ? f8HomeAt(settings.homeLatitude, settings.homeLongitude) : F8Home();
    frame.clear();
    if (layers != nullptr) {
      drawF8Recording(frame, static_cast<int64_t>(screenMs), board, home, playback, routes, *layers);
    }
  } else {
    board.drawingPixels = shown.timed ? drawingService.livePixels() : drawingService.pinnedPixels();
    renderScreen(frame, shown.screen, screenTimeMs(remote, shown.screen, now), static_cast<int64_t>(screenMs), board, drawing);
    board.drawingPixels = nullptr;
  }
  drawingLiveShown = shown.screen == Screen::kDrawing && shown.timed;
  drawingService.tick(now, now > 0 ? static_cast<uint32_t>(now / 1000) : 0, drawingLiveShown);

  double brightness = shown.brightness;
  if (brightnessMode == 1) brightness = settings.brightnessDay;
  else if (brightnessMode == 2) brightness = settings.brightnessNight;
  // Udawana aktualizacja: kod na tablicy i czarne panele w trakcie zapisu, jak firmware/src/tablica/main.cpp.
  simUpdateTick(now);
  if (simUpdate.blanking()) {
    frame.clear();
    brightness = 0;
  } else if (simUpdate.codeToShow(now)[0] != '\0') {
    char line[16];
    std::snprintf(line, sizeof line, "KOD %.4s", simUpdate.codeToShow(now));
    fw::drawMessage(frame, "AKTUALIZACJA", line, "WPISZ GO W TELEFONIE", "SYMULACJA");
    if (brightness < 40) brightness = 40;
  }
  const double requested = brightness;
  lastRequestedBrightness = requested;
  lastShownBrightness = brightness;
  if (limitPower) {
    brightness = limitedBrightness(frame, settings.colorBits, requested, settings.powerLimitAmps, settings.power);
  }

  uint8_t lookup[256];
  for (int v = 0; v < 256; ++v) {
    lookup[v] = panelLook ? previewChannel(static_cast<uint8_t>(v), settings.colorBits, brightness)
                          : static_cast<uint8_t>(v);
  }
  const Rgb* p = frame.data();
  for (int i = 0; i < kPixels; ++i) {
    if (panelLook && settings.colorBits < 8) {  // jak tablica: dithering 4x4 przy mniejszej głębi koloru
      const int x = i % kWidth, y = i / kWidth;
      const bool dither = shown.screen == Screen::kXmas || shown.screen == Screen::kSky;  // jak tablica
      preview[i * 4] = previewChannelDithered(p[i].r, settings.colorBits, brightness, x, y, dither);
      preview[i * 4 + 1] = previewChannelDithered(p[i].g, settings.colorBits, brightness, x, y, dither);
      preview[i * 4 + 2] = previewChannelDithered(p[i].b, settings.colorBits, brightness, x, y, dither);
    } else {
      preview[i * 4] = lookup[p[i].r];
      preview[i * 4 + 1] = lookup[p[i].g];
      preview[i * 4 + 2] = lookup[p[i].b];
    }
    preview[i * 4 + 3] = 255;
  }

  const LocalTime t = toWarsaw(now);
  const double info[] = {static_cast<double>(shown.screen),
                         static_cast<double>(segment.screen),
                         segment.night ? 1.0 : 0.0,
                         static_cast<double>(segment.startMs),
                         static_cast<double>(segment.endMs),
                         brightness,
                         estimateAmps(frame, settings.colorBits, brightness, settings.power),
                         static_cast<double>(t.year),
                         static_cast<double>(t.month),
                         static_cast<double>(t.day),
                         static_cast<double>(t.hour),
                         static_cast<double>(t.minute),
                         static_cast<double>(t.second),
                         static_cast<double>(t.offsetMinutes),
                         static_cast<double>(t.weekday),
                         requested,
                         estimateAmps(frame, settings.colorBits, requested, settings.power),
                         shown.manual ? 1.0 : 0.0,
                         static_cast<double>(remote.startMs),
                         shown.manual && shown.endMs != kUntilCancelled ? static_cast<double>(shown.endMs) : -1.0,
                         shown.blank ? 1.0 : 0.0,
                         static_cast<double>(remote.brightnessDelta),
                         autoLight.valid ? 1.0 : 0.0,
                         autoLight.percent,
                         lightController.ambientLux(),
                         static_cast<double>(remote.choice),
                         static_cast<double>(remote.timedChoice),
                         remote.timedChoice >= 0 ? static_cast<double>(remote.timedUntilMs) : 0.0};
  for (unsigned i = 0; i < sizeof(info) / sizeof(info[0]); ++i) result[i] = info[i];
}


// Rysowanie z telefonu. op: 0 start sesji, 1 koniec, 2 paczka (bajty pod tl_data_ptr, size), 3 zapis (nazwa pod tl_data_ptr,
// size bajtów; slot 0: pierwszy wolny), 4 otwarcie, 5 usunięcie, 6 rysunek na stałe, 7 zwolnienie rysunku na stałe, 8 dotknięcie
// (odnawia czas). Zwraca fw::DrawStatus jako liczbę (0 = ok, 1 = powtórka paczki). Numer właściciela to liczba bez znaku.
TL_EXPORT(tl_draw)
int tl_draw(int op, double owner, int slot, int size, double nowMs) {
  const auto ownerId = static_cast<uint32_t>(owner);
  const auto now = static_cast<int64_t>(nowMs);
  const uint32_t epoch = now > 0 ? static_cast<uint32_t>(now / 1000) : 0;
  if (size < 0 || size > kDataCapacity) return static_cast<int>(fw::DrawStatus::kBadPacket);
  fw::DrawStatus status = fw::DrawStatus::kBadPacket;
  switch (op) {
    case 0: status = drawingService.start(ownerId, now); break;
    case 1: status = drawingService.stop(ownerId, now, epoch); break;
    case 2: status = drawingService.packet(ownerId, reinterpret_cast<const uint8_t*>(dataText), static_cast<size_t>(size), now); break;
    case 3: {
      char name[kRysNameBytes + 1];
      const size_t cleaned = rysNameClean(dataText, static_cast<size_t>(size), name, sizeof name);
      name[cleaned] = '\0';
      status = drawingService.save(ownerId, slot, name, epoch, now, &drawingSlotOut);
      break;
    }
    case 4: status = drawingService.open(ownerId, slot, now); break;
    case 5: status = drawingService.remove(ownerId, slot); break;
    case 6: status = drawingService.pin(slot); break;
    case 7: drawingService.unpin(); status = fw::DrawStatus::kOk; break;
    case 8: status = drawingService.touch(ownerId, now); break;
    default: break;
  }
  return static_cast<int>(status);
}
TL_EXPORT(tl_draw_seq) int tl_draw_seq() { return drawingService.lastSeq(); }
TL_EXPORT(tl_draw_slot) int tl_draw_slot() { return drawingSlotOut; }
// Bieżące płótno (24 576 B RGB) albo 0, gdy go nie ma.
TL_EXPORT(tl_draw_canvas_ptr) const uint8_t* tl_draw_canvas_ptr() { return reinterpret_cast<const uint8_t*>(drawingService.livePixels()); }
// Lista rysunków jak GET /api/rysunki; wskaźnik do tekstu: tl_draw_json_ptr.
TL_EXPORT(tl_draw_list)
int tl_draw_list() {
  drawingService.listJson(drawingJson);
  return static_cast<int>(drawingJson.size());
}
TL_EXPORT(tl_draw_json_ptr) const char* tl_draw_json_ptr() { return drawingJson.data(); }

// Edytor planu doby: te same odpowiedzi co /api/plan tablicy. op: 0 odczyt, 1 zapis, 2 podgląd, 3 plan domyślny; treść
// (ładunek szesnastkowy) pod tl_data_ptr. Zwraca kod HTTP, tekst: tl_plan_json_ptr i tl_plan_json_length.
TL_EXPORT(tl_plan)
int tl_plan(int op, int length, double nowMs) {
  const auto now = static_cast<int64_t>(nowMs);
  UserPlan draft;
  if (op == 1 || op == 2) {
    const bool fits = length > 0 && static_cast<size_t>(length) <= fw::kPlanBodyMax;
    const fw::PlanDecode decoded = fits ? fw::decodePlanHex(std::string_view(dataText, static_cast<std::size_t>(length)), draft)
                                        : fw::PlanDecode::kBadLength;
    if (decoded != fw::PlanDecode::kOk) {
      simPlanJson = "{\"blad\":\"zly plan\",\"powod\":\"";
      simPlanJson += fits ? fw::planDecodeText(decoded) : "brak tresci albo za dluga";
      simPlanJson += "\"}";
      return 400;
    }
  }
  if (op == 1) {
    if (now - simPlanSaveMs < 2000) {
      simPlanJson = "{\"blad\":\"za czesto\"}";
      return 429;
    }
    simPlanSaveMs = now;
  }
  if (op == 1 || op == 3) {
    simPlan = draft;  // przy op 3 pusty plan, czyli domyślny
    settings.schedule.plan = simPlan;
    ++simPlanVersion;
  }
  Settings shown = settings;
  if (op == 2) shown.schedule.plan = draft;
  fw::planJsonInto(simPlanJson, shown, op == 2, simPlanVersion, now, simAvailability());
  return 200;
}
TL_EXPORT(tl_plan_json_ptr) const char* tl_plan_json_ptr() { return simPlanJson.data(); }
TL_EXPORT(tl_plan_json_length) int tl_plan_json_length() { return static_cast<int>(simPlanJson.size()); }

// Polecenie udawanej aktualizacji (napis zapytania pod tl_data_ptr). 0: to nie ono, inaczej kod HTTP; tekst: tl_akt_ptr.
TL_EXPORT(tl_akt_command)
int tl_akt_command(int length, double nowMs, double random) {
  if (length < 0 || length > kDataCapacity) return 0;
  const auto now = static_cast<int64_t>(nowMs);
  simUpdateTick(now);
  fw::UpdateReply reply = fw::UpdateReply::kOk;
  if (!fw::applyUpdateCommand(std::string_view(dataText, static_cast<std::size_t>(length)), simUpdate, now,
                              static_cast<uint32_t>(random), now < simConfirmUntilMs, reply)) {
    return 0;
  }
  simAktText = reply == fw::UpdateReply::kOk ? "{\"ok\":true,\"kod\":\"" : "{\"ok\":false,\"kod\":\"";
  simAktText += fw::updateReplyCode(reply);
  simAktText += "\"}";
  return fw::updateReplyHttp(reply);
}
// GET /api/akt: każde zapytanie posuwa przebieg o kilka kroków. Zwraca długość tekstu (tl_akt_ptr).
TL_EXPORT(tl_akt_json)
int tl_akt_json(double nowMs) {
  const auto now = static_cast<int64_t>(nowMs);
  simUpdateTick(now);
  simUpdateSteps(now);
  simUpdate.jsonInto(simAktText, now, true);
  return static_cast<int>(simAktText.size());
}
TL_EXPORT(tl_akt_ptr) const char* tl_akt_ptr() { return simAktText.data(); }
TL_EXPORT(tl_akt_length) int tl_akt_length() { return static_cast<int>(simAktText.size()); }

// GET /api/samotest ("Test po wgraniu"): ta sama funkcja co na tablicy, ale liczby o pamięci i połączeniach są
// UDAWANE i stałe (przeglądarka nie ma sterty tablicy ani gniazd). Pole sym=1: strona skraca czasy i pisze SYMULACJA.
char simSelfTestText[fw::kSelfTestJsonCapacity];
uint32_t simSelfTestRequests = 0;
TL_EXPORT(tl_selftest_json)
int tl_selftest_json(double nowMs) {
  const auto now = static_cast<int64_t>(nowMs);
  simUpdateTick(now);
  fw::SelfTestSample sample;
  sample.freeInternal = 100000;
  sample.largestBlock = 50000;
  sample.minFreeInternal = 90000;
  sample.bufferCapacity = static_cast<uint32_t>(fw::kStatusJsonCapacity);
  sample.requests = ++simSelfTestRequests;
  sample.uptimeS = (now - simBootMs) / 1000;
  sample.bootId = simInstalled ? 2 : 1;
  sample.version = simVersion();
  sample.resetReason = "symulacja";
  sample.simulated = true;
  return static_cast<int>(fw::selfTestJson(simSelfTestText, sizeof simSelfTestText, sample));
}
TL_EXPORT(tl_selftest_ptr) const char* tl_selftest_ptr() { return simSelfTestText; }

// Plan doby warszawskiej: w tablicy wyników trójki (początek, koniec, ekran). Zwraca liczbę trójek.
TL_EXPORT(tl_day)
int tl_day(int year, int month, int day) {
  const int count = daySegments(year, month, day, settings.schedule, segments, kMaxSegments);
  for (int i = 0; i < count; ++i) {
    result[i * 3] = static_cast<double>(segments[i].startMs);
    result[i * 3 + 1] = static_cast<double>(segments[i].endMs);
    result[i * 3 + 2] = static_cast<double>(segments[i].screen);
  }
  return count;
}
