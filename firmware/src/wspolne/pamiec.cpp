#include "pamiec.h"

#include <Preferences.h>

#include "alarmy_zapis.h"
#include "dziennik_awarii.h"
#include "napis_zapis.h"
#include "plan_zapis.h"

#include "power_estimate.h"
#include "screen_choice.h"

using tablica::fw::DeviceConfig;

namespace {
constexpr const char* kSpace = "tablica";

String read(Preferences& p, const char* key, const std::string& fallback) {
  return p.isKey(key) ? p.getString(key) : String(fallback.c_str());
}
}  // namespace

void loadConfig(DeviceConfig& config) {
  config = DeviceConfig{};
  Preferences p;
  // Przy pierwszym uruchomieniu przestrzeni jeszcze nie ma: zostają wartości domyślne.
  if (!p.begin(kSpace, false)) return;
  // Sieć i token: jeden wpis "siec" (zapis atomowy); starsze osobne klucze tylko jako zapas.
  const std::string packed = p.isKey("siec") ? p.getString("siec").c_str() : "";
  if (!tablica::fw::unpackCredentials(packed, config.wifiName, config.wifiPassword, config.token)) {
    config.wifiName = read(p, "wifi", config.wifiName).c_str();
    config.wifiPassword = read(p, "haslo", config.wifiPassword).c_str();
    config.token = read(p, "token", config.token).c_str();
  }
  // Druga sieć (z wyprzedzeniem): osobny klucz; brak klucza (stary zapis) albo uszkodzony wpis to brak drugiej sieci.
  {
    const std::string packed2 = p.isKey("siec2") ? p.getString("siec2").c_str() : "";
    std::string unusedToken;
    if (!tablica::fw::unpackCredentials(packed2, config.wifi2Name, config.wifi2Password, unusedToken)) {
      config.wifi2Name.clear();
      config.wifi2Password.clear();
    }
    config.wifiPreferred = p.isKey("siecost") ? p.getInt("siecost", 0) : 0;
    if (config.wifiPreferred < 0 || config.wifiPreferred >= config.wifiCount()) config.wifiPreferred = 0;
  }
  tablica::Settings& s = config.settings;
  s.brightnessDay = p.getInt("jd", s.brightnessDay);
  s.brightnessNight = p.getInt("jn", s.brightnessNight);
  s.powerLimitAmps = p.getDouble("limit", s.powerLimitAmps);
  s.latitude = p.getDouble("lat", s.latitude);
  s.longitude = p.getDouble("lon", s.longitude);
  s.schedule.dayStartMin = p.getInt("dzien", s.schedule.dayStartMin);
  s.schedule.nightStartMin = p.getInt("noc", s.schedule.nightStartMin);
  config.fetchMinutes = p.getInt("co", config.fetchMinutes);
  s.schedule.onlyMandelbrot = p.getInt("mand", 0) != 0;
  s.schedule.onlyQuotes = p.getInt("tylkonot", 1) != 0;  // domyślnie sam ekran Notowania
  s.mandelbrotPalette = p.getInt("paleta", 0);
  s.f8Enabled = p.getInt("f8on", 0) != 0;
  s.heatEnabled = p.getInt("heaton", 0) != 0;
  s.remoteEnabled = p.getInt("pilot", 0) != 0;
  s.autoBrightness = p.getInt("autoj", 0) != 0;
  s.sunBrightness = p.getInt("sunj", 1) != 0;
  s.changePalette = p.getInt("zmiany", 0) == 1 ? 1 : 0;
  s.sunDayAltitude = p.getDouble("sunjd", s.sunDayAltitude);
  s.sunNightAltitude = p.getDouble("sunjn", s.sunNightAltitude);
  // Wybór ekranu z pilota: stare ustawienia nie mają klucza, uszkodzony napis daje brak wyboru.
  {
    const int choice = tablica::pinnedChoiceFromText(p.isKey("wybor") ? p.getString("wybor").c_str() : "");
    s.pinnedGroup = choice >= 0 ? static_cast<int>(tablica::choiceEntry(choice).group) : -1;
    s.pinnedView = choice >= 0 ? tablica::choiceEntry(choice).view : -1;
  }
  // Plan własny doby (edytor w pilocie): blob "planu" z sumą CRC16. Brak klucza, uszkodzony albo niepoprawny zapis daje plan
  // domyślny (jak dziś), nigdy pusty ekran. Klucza nie rusza saveConfig (portal nie kasuje planu).
  s.schedule.plan = tablica::UserPlan();
  if (p.isKey("planu")) {
    uint8_t blob[tablica::fw::kPlanBlobMax + 8];
    const size_t length = p.getBytesLength("planu");
    if (length >= 1 && length <= sizeof blob && p.getBytes("planu", blob, sizeof blob) == length) {
      tablica::UserPlan decoded;
      if (tablica::fw::decodePlanBlob(blob, length, decoded) == tablica::fw::PlanDecode::kOk) s.schedule.plan = decoded;
    }
  }
  // Własny napis i odliczania: brak klucza albo uszkodzony zapis to brak treści.
  s.custom = tablica::CustomContent();
  if (p.isKey("napis")) {
    uint8_t blob[tablica::fw::kTextBlobMax] = {};
    const size_t length = p.getBytesLength("napis");
    if (length >= 1 && length <= sizeof blob && p.getBytes("napis", blob, sizeof blob) == length) {
      tablica::fw::decodeTextBlob(blob, length, s.custom.text);
    }
  }
  if (p.isKey("odlicz")) {
    uint8_t blob[tablica::fw::kCountdownBlobMax] = {};
    const size_t length = p.getBytesLength("odlicz");
    if (length >= 1 && length <= sizeof blob && p.getBytes("odlicz", blob, sizeof blob) == length) {
      tablica::fw::decodeCountdownBlob(blob, length, s.custom);
    }
  }
  s.homeShown = p.getInt("dom", 0) != 0;
  s.homeLatitude = p.getDouble("domsz", 0);
  s.homeLongitude = p.getDouble("domdl", 0);
  config.wattsBlack = p.getDouble("wc", 0);
  config.wattsGray = p.getDouble("wg", 0);
  if (p.isKey("uklad")) {
    uint8_t raw[5] = {};
    if (p.getBytes("uklad", raw, sizeof raw) == sizeof raw) {
      tablica::fw::PanelLayout layout;
      for (int i = 0; i < 4; ++i) {
        layout.segment[i] = raw[i];
        layout.rotated[i] = (raw[4] >> i & 1) != 0;
      }
      if (tablica::fw::isValid(layout)) config.layout = layout;
    }
  }
  config.colorOrder = p.getInt("kolory", 0);
  config.driver = p.getInt("sterownik", 0);
  config.panelMemory = p.getInt("pamiecp2", 1);
  config.lastIp = p.isKey("ostatnieip") ? p.getString("ostatnieip").c_str() : "";
  p.end();
  if (config.fetchMinutes < 10 || config.fetchMinutes > 120) config.fetchMinutes = 30;
  if (config.panelMemory < 0 || config.panelMemory >= tablica::fw::kPanelMemoryModes) config.panelMemory = 1;
  if (config.driver < 0 || config.driver >= tablica::fw::kDriverVariants) config.driver = 0;
  if (config.colorOrder < 0 || config.colorOrder >= tablica::fw::kColorOrders) config.colorOrder = 0;
  s.power = tablica::calibratedPower(config.wattsBlack, config.wattsGray, s.colorBits);
  s = tablica::sanitized(s);
}

void saveConfig(const DeviceConfig& config) {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  p.putString("siec", tablica::fw::packCredentials(config.wifiName, config.wifiPassword, config.token).c_str());
  // Druga sieć: ten sam format i ta sama suma kontrolna co "siec", osobny klucz (zapis jednej sieci się nie zmienia).
  if (config.hasWifi2()) {
    p.putString("siec2", tablica::fw::packCredentials(config.wifi2Name, config.wifi2Password, "").c_str());
  } else if (p.isKey("siec2")) {
    p.remove("siec2");
  }
  // "siecost" (ostatnia działająca sieć) zapisuje portal po zmianie sieci i łączenie (saveLastNetwork), nie ten zapis.
  const tablica::Settings& s = config.settings;
  p.putInt("jd", s.brightnessDay);
  p.putInt("jn", s.brightnessNight);
  p.putDouble("limit", s.powerLimitAmps);
  p.putDouble("lat", s.latitude);
  p.putDouble("lon", s.longitude);
  p.putInt("dzien", s.schedule.dayStartMin);
  p.putInt("noc", s.schedule.nightStartMin);
  p.putInt("co", config.fetchMinutes);
  p.putInt("mand", s.schedule.onlyMandelbrot ? 1 : 0);
  p.putInt("tylkonot", s.schedule.onlyQuotes ? 1 : 0);
  p.putInt("paleta", s.mandelbrotPalette);
  p.putInt("f8on", s.f8Enabled ? 1 : 0);
  p.putInt("heaton", s.heatEnabled ? 1 : 0);
  p.putInt("pilot", s.remoteEnabled ? 1 : 0);
  p.putInt("autoj", s.autoBrightness ? 1 : 0);
  p.putInt("sunj", s.sunBrightness ? 1 : 0);
  p.putInt("zmiany", s.changePalette);
  p.putDouble("sunjd", s.sunDayAltitude);
  p.putDouble("sunjn", s.sunNightAltitude);
  p.putInt("dom", s.homeShown ? 1 : 0);
  p.putDouble("domsz", s.homeLatitude);
  p.putDouble("domdl", s.homeLongitude);
  p.putDouble("wc", config.wattsBlack);
  p.putDouble("wg", config.wattsGray);
  uint8_t raw[5] = {};
  for (int i = 0; i < 4; ++i) {
    raw[i] = config.layout.segment[i];
    if (config.layout.rotated[i]) raw[4] = static_cast<uint8_t>(raw[4] | 1 << i);
  }
  p.putBytes("uklad", raw, sizeof raw);
  p.putInt("kolory", config.colorOrder);
  p.putInt("sterownik", config.driver);
  p.putInt("pamiecp2", config.panelMemory);  // nowy klucz: stara wartość 0 z wersji b5d7e5c (8 bitów) nie wraca
  p.end();
}

void saveLastNetwork(int number) {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  if (p.getInt("siecost", 0) != number) p.putInt("siecost", number);
  p.end();
}

void saveChangePalette(int palette) {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  p.putInt("zmiany", palette == 1 ? 1 : 0);
  p.end();
}

void savePinnedChoice(const std::string& text) {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  if (text.empty()) {
    if (p.isKey("wybor")) p.remove("wybor");
  } else {
    p.putString("wybor", text.c_str());
  }
  p.end();
}

bool saveUserPlan(const tablica::UserPlan& plan) {
  uint8_t blob[tablica::fw::kPlanBlobMax];
  const size_t length = tablica::fw::encodePlanBlob(plan, blob, sizeof blob);
  if (length == 0) return false;
  Preferences p;
  if (!p.begin(kSpace, false)) return false;
  const bool ok = p.putBytes("planu", blob, length) == length;
  p.end();
  return ok;
}

namespace {
// Zapis bloba pod kluczem; długość 0 kasuje klucz.
bool storeBlob(const char* key, const uint8_t* blob, size_t length) {
  Preferences p;
  if (!p.begin(kSpace, false)) return false;
  bool ok = true;
  if (length == 0) {
    if (p.isKey(key)) ok = p.remove(key);
  } else {
    ok = p.putBytes(key, blob, length) == length;
  }
  p.end();
  return ok;
}
}  // namespace

bool saveCustomText(const tablica::CustomText& text) {
  uint8_t blob[tablica::fw::kTextBlobMax] = {};
  return storeBlob("napis", blob, tablica::fw::encodeTextBlob(text, blob, sizeof blob));
}

bool saveCountdowns(const tablica::CustomContent& content) {
  uint8_t blob[tablica::fw::kCountdownBlobMax] = {};
  return storeBlob("odlicz", blob, tablica::fw::encodeCountdownBlob(content, blob, sizeof blob));
}

void loadAlarms(tablica::AlarmConfig& out) {
  Preferences p;
  if (!p.begin(kSpace, true)) return;
  if (p.isKey("alarmy")) {
    uint8_t blob[tablica::fw::kAlarmBlobMax] = {};
    const size_t length = p.getBytesLength("alarmy");
    if (length >= 1 && length <= sizeof blob && p.getBytes("alarmy", blob, sizeof blob) == length) {
      tablica::fw::decodeAlarmBlob(blob, length, out);
    }
  }
  p.end();
}

bool saveAlarms(const tablica::AlarmConfig& config) {
  uint8_t blob[tablica::fw::kAlarmBlobMax] = {};
  return storeBlob("alarmy", blob, tablica::fw::encodeAlarmBlob(config, blob, sizeof blob));
}

int loadDrawingPin() {
  Preferences p;
  if (!p.begin(kSpace, true)) return -1;
  const int slot = p.isKey("rysnr") ? p.getInt("rysnr", -1) : -1;
  p.end();
  return slot >= 0 && slot <= 16 ? slot : -1;
}

void saveDrawingPin(int slot) {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  if (slot < 0) {
    if (p.isKey("rysnr")) p.remove("rysnr");
  } else if (p.getInt("rysnr", -1) != slot) {
    p.putInt("rysnr", slot);
  }
  p.end();
}

void clearUserPlan() {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  if (p.isKey("planu")) p.remove("planu");
  p.end();
}

void saveLastIp(const std::string& ip) {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  p.putString("ostatnieip", ip.c_str());
  p.end();
}

std::string loadPilotTokens() {
  Preferences p;
  if (!p.begin(kSpace, true)) return {};
  const std::string tokens = p.isKey("pilotsp") ? p.getString("pilotsp").c_str() : "";
  p.end();
  return tokens;
}

void savePilotTokens(const std::string& tokens) {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  p.putString("pilotsp", tokens.c_str());
  p.end();
}

void setBootNote(const char* key, int value) {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  p.putInt(key, value);
  p.end();
}

int takeBootNote(const char* key) {
  Preferences p;
  if (!p.begin(kSpace, false)) return 0;
  const int value = p.isKey(key) ? p.getInt(key) : 0;
  if (p.isKey(key)) p.remove(key);
  p.end();
  return value;
}

// ---------- próbna zmiana sieci ----------
bool networkTrialPending() {
  Preferences p;
  if (!p.begin(kSpace, true)) return false;
  const bool pending = p.isKey("siecprob") && p.getInt("siecprob", 0) != 0;
  p.end();
  return pending;
}

void endNetworkTrial() {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  if (p.isKey("siecprob")) p.remove("siecprob");
  if (p.isKey("siecpop")) p.remove("siecpop");
  p.end();
}

std::string loadCrashLog() {
  Preferences p;
  if (!p.begin(kSpace, true)) return {};
  const std::string text = p.isKey("awarie") ? p.getString("awarie").c_str() : "";
  p.end();
  return text;
}

void saveCrashLog(const std::string& text) {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  p.putString("awarie", text.c_str());
  p.end();
}

void appendCrashLogEntry(const std::string& entry, bool merge) {
  Preferences p;
  if (!p.begin(kSpace, false)) return;
  const std::string stored = p.isKey("awarie") ? p.getString("awarie").c_str() : "";
  p.putString("awarie", tablica::fw::appendCrashLog(stored, entry, merge).c_str());
  p.end();
}
