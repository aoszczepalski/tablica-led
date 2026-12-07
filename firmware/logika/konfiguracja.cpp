#include "konfiguracja.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "power_estimate.h"
#include "screens/mandelbrot_screen.h"

namespace tablica {
namespace fw {
namespace {

constexpr std::size_t kMaxName = 32;
constexpr std::size_t kMaxPassword = 64;
constexpr std::size_t kMaxToken = 255;

int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

std::string trimmed(std::string s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) s.erase(0, 1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
  return s;
}

// Liczba dziesiętna z kropką albo przecinkiem; false dla pustego pola i napisów.
bool parseNumber(std::string text, double& out) {
  text = trimmed(text);
  for (char& c : text) {
    if (c == ',') c = '.';
  }
  if (text.empty()) return false;
  char* end = nullptr;
  const double value = std::strtod(text.c_str(), &end);
  if (end != text.c_str() + text.size() || !std::isfinite(value)) return false;
  out = value;
  return true;
}

bool parseClock(const std::string& text, int& minutes) {
  int h = 0, m = 0;
  char rest = 0;
  if (std::sscanf(text.c_str(), "%d:%d%c", &h, &m, &rest) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return false;
  minutes = h * 60 + m;
  return true;
}

double clamped(double v, double low, double high) { return v < low ? low : v > high ? high : v; }

std::string number(double v, int decimals) {
  char buffer[32];
  std::snprintf(buffer, sizeof buffer, "%.*f", decimals, v);
  return buffer;
}

std::string clockValue(int minutes) {
  char buffer[24];
  std::snprintf(buffer, sizeof buffer, "%02d:%02d", minutes / 60, minutes % 60);
  return buffer;
}

}  // namespace

const char* driverName(int variant) {
  // Kolejność i ustawienia: kSetups w firmware/src/wspolne/panele.cpp (uzasadnienie: docs/02_sprzet.md).
  static const char* const names[kDriverVariants] = {"FM6126A 16 MHZ",     "SHIFTREG 10 MHZ B1",
                                                     "FM6126A 10 MHZ B1",  "LAT 3 TAKTY 10 MHZ",
                                                     "SHIFTREG 10 MHZ",    "SHIFTREG 16 MHZ"};
  return variant >= 0 && variant < kDriverVariants ? names[variant] : names[0];
}

PanelMemory panelMemory(int mode) {
  // Rozmiary: 256 px x 16 wierszy x bity x 2 B na bufor + deskryptory (wzór biblioteki HUB75 3.1.3, docs/11).
  switch (mode) {
    case 1: return {6, true, 104};
    case 2: return {8, false, 67};
    case 3: return {6, false, 52};
    case 4: return {7, true, 119};
    default: return {8, true, 134};
  }
}

const char* panelMemoryName(int mode) {
  switch (mode) {
    case 1: return "6 bitów, podwójny bufor (ok. 104 KB)";
    case 2: return "8 bitów, pojedynczy bufor (ok. 67 KB)";
    case 3: return "6 bitów, pojedynczy bufor (ok. 52 KB)";
    case 4: return "7 bitów, podwójny bufor (ok. 119 KB)";
    default: return "8 bitów, podwójny bufor (ok. 134 KB, dotychczasowy)";
  }
}

Settings DeviceConfig::firstRunSettings() {
  Settings s;
  s.brightnessDay = 20;
  s.brightnessNight = 8;
  return s;
}

namespace {
uint32_t checksum(std::string_view text) {  // FNV-1a
  uint32_t hash = 2166136261u;
  for (const char c : text) hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
  return hash;
}
}  // namespace

std::string packCredentials(std::string_view wifiName, std::string_view wifiPassword, std::string_view token) {
  std::string body = std::to_string(wifiName.size()) + ":" + std::to_string(wifiPassword.size()) + ":" +
                     std::to_string(token.size()) + ":";
  body += wifiName;
  body += wifiPassword;
  body += token;
  char tail[16];
  std::snprintf(tail, sizeof tail, "#%08x", static_cast<unsigned>(checksum(body)));
  return "S1:" + body + tail;
}

bool unpackCredentials(std::string_view packed, std::string& wifiName, std::string& wifiPassword, std::string& token) {
  if (packed.size() < 3 + 6 + 9 || packed.substr(0, 3) != "S1:") return false;
  const std::string_view body = packed.substr(3, packed.size() - 3 - 9);
  const std::string_view tail = packed.substr(packed.size() - 9);
  char expected[16];
  std::snprintf(expected, sizeof expected, "#%08x", static_cast<unsigned>(checksum(body)));
  if (tail != expected) return false;
  std::size_t sizes[3] = {};
  std::size_t pos = 0;
  for (std::size_t& size : sizes) {
    const std::size_t colon = body.find(':', pos);
    if (colon == std::string_view::npos || colon == pos || colon - pos > 4) return false;
    for (std::size_t i = pos; i < colon; ++i) {
      if (body[i] < '0' || body[i] > '9') return false;
      size = size * 10 + static_cast<std::size_t>(body[i] - '0');
    }
    pos = colon + 1;
  }
  if (body.size() - pos != sizes[0] + sizes[1] + sizes[2]) return false;
  wifiName = std::string(body.substr(pos, sizes[0]));
  wifiPassword = std::string(body.substr(pos + sizes[0], sizes[1]));
  token = std::string(body.substr(pos + sizes[0] + sizes[1], sizes[2]));
  return true;
}

std::string urlDecode(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '+') {
      out += ' ';
    } else if (text[i] == '%' && i + 2 < text.size() && hexValue(text[i + 1]) >= 0 && hexValue(text[i + 2]) >= 0) {
      out += static_cast<char>(hexValue(text[i + 1]) * 16 + hexValue(text[i + 2]));
      i += 2;
    } else {
      out += text[i];
    }
  }
  return out;
}

std::string htmlEscape(std::string_view text) {
  std::string out;
  for (const char c : text) {
    if (c == '&') out += "&amp;";
    else if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else if (c == '"') out += "&quot;";
    else if (c == '\'') out += "&#39;";
    else out += c;
  }
  return out;
}

std::string formField(std::string_view body, std::string_view name, bool& found) {
  found = false;
  while (!body.empty()) {
    const std::size_t amp = body.find('&');
    const std::string_view pair = body.substr(0, amp);
    const std::size_t eq = pair.find('=');
    if (urlDecode(pair.substr(0, eq)) == name) {
      found = true;
      return eq == std::string_view::npos ? std::string() : urlDecode(pair.substr(eq + 1));
    }
    if (amp == std::string_view::npos) break;
    body.remove_prefix(amp + 1);
  }
  return {};
}

std::string applyForm(DeviceConfig& config, std::string_view body, std::string* notes) {
  DeviceConfig next = config;
  bool has = false;
  const auto field = [&body, &has](const char* name) { return formField(body, name, has); };
  std::string skipped;  // uwagi o polach, których nie zastosowano

  // Sieć zmienia się tylko po zaznaczeniu "Zmień sieć". Przeglądarka albo menedżer haseł potrafi wypełnić pola
  // sam (3.12.2026 tak zniknęło WiFi), więc same wypełnione pola niczego nie zmieniają.
  field("zmien_siec");
  const bool changeNetwork = has;
  const std::string name = field("nowa_siec");
  const std::string password = field("nowe_haslo");
  field("siec_otwarta");
  const bool openNetwork = has;
  if (changeNetwork) {
    if (name.empty()) return "Zmiana sieci: podaj nazwę nowej sieci albo odznacz \"Zmień sieć\".";
    if (name.size() > kMaxName) return "Nazwa sieci WiFi jest za długa.";
    if (openNetwork) {
      next.wifiPassword.clear();
    } else if (!password.empty()) {
      if (password.size() < 8 || password.size() > kMaxPassword) return "Hasło WiFi ma od 8 do 64 znaków.";
      next.wifiPassword = password;
    } else if (name != next.wifiName) {
      return "Zmiana sieci: podaj hasło do nowej sieci albo zaznacz \"Sieć bez hasła\".";
    }
    next.wifiName = name;
  } else if ((!name.empty() && name != next.wifiName) || !password.empty() || openNetwork) {
    skipped += "Pola sieci WiFi pominięte: nie zaznaczono \"Zmień sieć\".\n";
  }

  // Druga sieć (z wyprzedzeniem): te same zasady co pierwsza, osobne pola.
  field("zmien_siec2");
  const bool changeNetwork2 = has;
  const std::string name2 = field("nowa_siec2");
  const std::string password2 = field("nowe_haslo2");
  field("siec2_otwarta");
  const bool openNetwork2 = has;
  field("usun_siec2");
  const bool removeNetwork2 = has;
  if (removeNetwork2 && changeNetwork2) return "Druga sieć: zaznaczono i zmianę, i usunięcie. Wybierz jedno.";
  if (removeNetwork2) {
    next.wifi2Name.clear();
    next.wifi2Password.clear();
  } else if (changeNetwork2) {
    if (!next.hasWifi()) return "Druga sieć: najpierw zapisz pierwszą sieć.";
    if (name2.empty()) return "Druga sieć: podaj nazwę sieci albo odznacz \"Zmień drugą sieć\".";
    if (name2.size() > kMaxName) return "Nazwa drugiej sieci WiFi jest za długa.";
    if (openNetwork2) {
      next.wifi2Password.clear();
    } else if (!password2.empty()) {
      if (password2.size() < 8 || password2.size() > kMaxPassword) return "Hasło drugiej sieci ma od 8 do 64 znaków.";
      next.wifi2Password = password2;
    } else if (name2 != next.wifi2Name) {
      return "Druga sieć: podaj hasło albo zaznacz \"Druga sieć bez hasła\".";
    }
    next.wifi2Name = name2;
  } else if ((!name2.empty() && name2 != next.wifi2Name) || !password2.empty() || openNetwork2) {
    skipped += "Pola drugiej sieci pominięte: nie zaznaczono \"Zmień drugą sieć\".\n";
  }
  if (next.hasWifi() && !next.wifi2Name.empty() && next.wifi2Name == next.wifiName) {
    return "Druga sieć ma taką samą nazwę jak pierwsza. Podaj inną albo zaznacz usunięcie drugiej.";
  }
  if (next.wifi2Name.empty()) next.wifi2Password.clear();
  // Zmiana którejkolwiek sieci zeruje "ostatnią działającą": numery znaczą już coś innego.
  if (next.wifiName != config.wifiName || next.wifiPassword != config.wifiPassword ||
      next.wifi2Name != config.wifi2Name || next.wifi2Password != config.wifi2Password) {
    next.wifiPreferred = 0;
  }

  field("zmien_token");
  const bool changeToken = has;
  const std::string token = trimmed(field("nowy_token"));
  if (changeToken) {
    if (token.empty()) return "Zmiana tokenu: wklej token albo odznacz \"Zmień token\".";
    if (token.size() > kMaxToken) return "Token jest za długi.";
    for (const char c : token) {
      if (c <= ' ' || c > '~') return "Token zawiera niedozwolone znaki (spacje?).";
    }
    next.token = token;
  } else if (!token.empty()) {
    skipped += "Pole tokenu pominięte: nie zaznaczono \"Zmień token\".\n";
  }
  field("usun_token");
  if (has) next.token.clear();

  double v = 0;
  Settings& s = next.settings;
  if (parseNumber(field("jasnosc_dzien"), v)) s.brightnessDay = static_cast<int>(clamped(v, 1, 100));
  if (parseNumber(field("jasnosc_noc"), v)) s.brightnessNight = static_cast<int>(clamped(v, 0, 100));
  // Poniżej bezpiecznika 5 A, z zapasem.
  if (parseNumber(field("limit"), v)) s.powerLimitAmps = clamped(v, 1, 4.5);
  if (parseNumber(field("slonce_dzien"), v)) s.sunDayAltitude = clamped(v, -17, 40);
  if (parseNumber(field("slonce_noc"), v)) s.sunNightAltitude = clamped(v, -18, 39);
  if (parseNumber(field("szerokosc"), v)) s.latitude = clamped(v, -89, 89);
  if (parseNumber(field("dlugosc"), v)) s.longitude = clamped(v, -180, 180);
  int minutes = 0;
  if (parseClock(field("dzien_od"), minutes)) s.schedule.dayStartMin = minutes;
  if (parseClock(field("noc_od"), minutes)) s.schedule.nightStartMin = minutes;
  if (s.schedule.dayStartMin >= s.schedule.nightStartMin) return "Dzień musi zaczynać się przed nocą.";
  if (parseNumber(field("odswiezanie"), v)) next.fetchMinutes = static_cast<int>(clamped(v, 10, 120));

  if (parseNumber(field("waty_czarny"), v)) next.wattsBlack = clamped(v, 0, 15);
  if (parseNumber(field("waty_szary"), v)) next.wattsGray = clamped(v, 0, 80);

  const std::string layout = field("uklad");
  if (has && layout == "wlasny") {
    PanelLayout custom;
    for (int place = 0; place < kPanels; ++place) {
      const std::string key = std::string("odcinek") + static_cast<char>('0' + place);
      if (!parseNumber(formField(body, key, has), v) || v < 1 || v > kPanels) return "Układ paneli: wybierz numery 1-4.";
      custom.segment[place] = static_cast<uint8_t>(static_cast<int>(v) - 1);
      formField(body, std::string("obrot") + static_cast<char>('0' + place), has);
      custom.rotated[place] = has;
    }
    if (!isValid(custom)) return "Układ paneli: każdy numer 1-4 dokładnie raz.";
    next.layout = custom;
  } else if (has && parseNumber(layout, v) && v >= 0 && v < kLayoutPresets) {
    next.layout = layoutPreset(static_cast<int>(v));
  }
  if (parseNumber(field("kolory"), v) && v >= 0 && v < kColorOrders) next.colorOrder = static_cast<int>(v);
  if (parseNumber(field("sterownik"), v) && v >= 0 && v < kDriverVariants) next.driver = static_cast<int>(v);
  if (parseNumber(field("pamiec_paneli"), v) && v >= 0 && v < kPanelMemoryModes) next.panelMemory = static_cast<int>(v);

  // Pole palety wysyła zawsze cała strona; niezaznaczonego haczyka przeglądarka nie wysyła wcale.
  if (parseNumber(field("paleta"), v) && v >= 0 && v < kMandelbrotPalettes) {
    s.mandelbrotPalette = static_cast<int>(v);
    formField(body, "mandelbrot", has);
    s.schedule.onlyMandelbrot = has;
    formField(body, "tylko_notowania", has);
    s.schedule.onlyQuotes = has;
  }

  // Ekran F8: pole szerokości domu wysyła zawsze cała strona (tak jak paletę wyżej).
  const std::string homeLat = field("dom_szer");
  if (has) {
    const std::string homeLon = field("dom_dlug");
    double lat = 0, lon = 0;
    if (homeLat.empty() && homeLon.empty()) {
      s.homeShown = false;
      s.homeLatitude = s.homeLongitude = 0;
    } else if (parseNumber(homeLat, lat) && parseNumber(homeLon, lon) && lat >= -89 && lat <= 89 && lon >= -180 &&
               lon <= 180) {
      s.homeShown = true;
      s.homeLatitude = lat;
      s.homeLongitude = lon;
    } else {
      return "Znacznik domu: podaj obie współrzędne albo zostaw oba pola puste.";
    }
    field("heat");
    s.heatEnabled = has;
    field("f8");
    s.f8Enabled = has;
    field("pilot");
    s.remoteEnabled = has;
    field("autojasnosc");
    s.autoBrightness = has;
    field("jasnosc_slonce");
    s.sunBrightness = has;
  }

  s.power = calibratedPower(next.wattsBlack, next.wattsGray, s.colorBits);
  s = sanitized(s);
  config = next;
  if (notes != nullptr) *notes = skipped;
  return {};
}

std::string settingsPage(const DeviceConfig& config, std::string_view version, std::string_view notice,
                         const WifiAttempts* attempts) {
  const Settings& s = config.settings;
  std::string h =
      "<!doctype html><html lang=\"pl\"><head><meta charset=\"utf-8\">"
      "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>Tablica LED</title><style>"
      "body{font:16px sans-serif;background:#111;color:#eee;margin:0 auto;max-width:34em;padding:16px}"
      "h1{font-size:1.4em}h2{font-size:1.1em;margin-top:1.6em;color:#5ab4ff}"
      "label{display:block;margin:10px 0 2px}input,select{width:100%;box-sizing:border-box;font:inherit;padding:8px;"
      "background:#222;color:#eee;border:1px solid #555;border-radius:6px}input[type=checkbox]{width:auto;margin-right:8px}"
      "button{font:inherit;padding:12px;width:100%;margin-top:16px;background:#5ab4ff;border:0;border-radius:6px}"
      ".opis{color:#999;font-size:.85em}.uwaga{background:#443300;padding:10px;border-radius:6px}</style></head><body>"
      "<h1>Tablica LED: ustawienia</h1>";
  if (!notice.empty()) h += "<p class=\"uwaga\">" + htmlEscape(notice) + "</p>";

  const auto input = [&h](const char* label, const char* name, const std::string& value, const char* type,
                          const char* extra = "") {
    h += std::string("<label for=\"") + name + "\">" + label + "</label><input id=\"" + name + "\" name=\"" + name +
         "\" type=\"" + type + "\" value=\"" + htmlEscape(value) + "\" " + extra + ">";
  };
  const auto check = [&h](const char* label, const std::string& name, bool on) {
    h += "<label><input type=\"checkbox\" name=\"" + name + "\" value=\"1\"" + (on ? " checked" : "") + ">" + label +
         "</label>";
  };
  const auto option = [&h](int value, const std::string& label, bool selected) {
    h += "<option value=\"" + std::to_string(value) + "\"" + (selected ? " selected" : "") + ">" + label + "</option>";
  };

  const auto attemptLine = [](const WifiAttempt& a) {
    char text[80];
    wifiAttemptText(a, text, sizeof text);
    return std::string("<p class=\"opis\">Ostatnia próba połączenia (od uruchomienia tablicy): ") + text + "</p>";
  };
  // Pola WiFi i tokenu: nazwy bez "haslo" i "wifi", autocomplete wyłączone, token nie jest polem hasła, żeby
  // przeglądarka ani menedżer haseł ich nie wypełniały (zdarzyło się 3.12.2026). Zapis i tak ignoruje pola
  // bez zaznaczonego "Zmień ...".
  const char* const noFill = "autocomplete=\"off\" autocapitalize=\"none\" autocorrect=\"off\" spellcheck=\"false\" "
                             "data-lpignore=\"true\" data-1p-ignore=\"true\" data-bwignore=\"true\" "
                             "data-form-type=\"other\"";
  h += "<form method=\"post\" action=\"/zapisz\" autocomplete=\"off\"><h2>WiFi (2,4 GHz)</h2>";
  h += config.hasWifi() ? "<p>Obecna sieć: <b>" + htmlEscape(config.wifiName) + "</b> (hasło " +
                              (config.wifiPassword.empty() ? "brak" : "zapisane") + ")</p>"
                        : std::string("<p class=\"uwaga\">Brak zapisanej sieci WiFi.</p>");
  if (attempts != nullptr && config.hasWifi()) h += attemptLine(attempts->net[0]);
  if (!config.lastIp.empty()) {
    h += "<p class=\"opis\">Adres tablicy w sieci domowej (pilot z telefonu, gdy tablica.local nie działa): <b>http://" +
         htmlEscape(config.lastIp) + "</b></p>";
  }
  h += "<p class=\"opis\">Wchodzisz tu tylko po to, żeby zmienić coś innego (np. dodać token)? Nie ruszaj pól "
       "WiFi i nie zaznaczaj \"Zmień sieć\".</p>";
  check("Zmień sieć", "zmien_siec", !config.hasWifi());
  input("Nazwa nowej sieci", "nowa_siec", "", "text", (std::string("maxlength=\"32\" ") + noFill).c_str());
  input("Hasło nowej sieci", "nowe_haslo", "", "text",
        (std::string("style=\"-webkit-text-security:disc\" placeholder=\"od 8 do 64 znaków\" ") + noFill).c_str());
  check("Sieć bez hasła", "siec_otwarta", false);
  h += "<p class=\"opis\">Nowa sieć jest próbna: jeśli tablica nie połączy się z nią w ciągu 2 minut od "
       "uruchomienia, wróci do poprzedniej i pokaże to na ekranie.</p>";

  // Druga sieć: obie nazwy widać, haseł nigdy (tylko "zapisane").
  h += "<h2>Druga sieć (z wyprzedzeniem)</h2>";
  h += "<p class=\"opis\">Na przeprowadzkę: wpisz tu sieć nowego miejsca, zanim tam pojedziesz. Tablica łączy się "
       "z tą z dwóch sieci, która ostatnio działała, a gdy jej nie widzi, próbuje drugiej. Niczego nie kasuje i nie "
       "trzeba nic robić po zmianie sieci. Hasło nigdzie nie jest pokazywane.</p>";
  h += config.hasWifi2() ? "<p>Druga sieć: <b>" + htmlEscape(config.wifi2Name) + "</b> (hasło " +
                               (config.wifi2Password.empty() ? "brak" : "zapisane") + ")</p>"
                         : std::string("<p>Druga sieć: nie zapisana.</p>");
  if (attempts != nullptr && config.hasWifi2()) h += attemptLine(attempts->net[1]);
  check("Zmień drugą sieć", "zmien_siec2", false);
  input("Nazwa drugiej sieci", "nowa_siec2", "", "text", (std::string("maxlength=\"32\" ") + noFill).c_str());
  input("Hasło drugiej sieci", "nowe_haslo2", "", "text",
        (std::string("style=\"-webkit-text-security:disc\" placeholder=\"od 8 do 64 znaków\" ") + noFill).c_str());
  check("Druga sieć bez hasła", "siec2_otwarta", false);
  check("Usuń drugą sieć", "usun_siec2", false);

  h += "<h2>Token do odczytu danych</h2>";
  h += std::string("<p class=\"opis\">") + (config.token.empty() ? "Brak tokenu." : "Token jest zapisany.") +
       " Nigdy nie jest tu pokazywany.</p>";
  check("Zmień token", "zmien_token", false);
  input("Nowy token", "nowy_token", "", "text",
        (std::string("style=\"-webkit-text-security:disc\" placeholder=\"wklej token\" ") + noFill).c_str());
  check("Usuń zapisany token", "usun_token", false);

  h += "<h2>Jasność i prąd</h2>";
  input("Jasność w dzień (%)", "jasnosc_dzien", std::to_string(s.brightnessDay), "number", "min=\"1\" max=\"100\"");
  input("Jasność w nocy (%)", "jasnosc_noc", std::to_string(s.brightnessNight), "number", "min=\"0\" max=\"100\"");
  input("Limit prądu paneli (A, 1-4,5)", "limit", number(s.powerLimitAmps, 1), "number", "min=\"1\" max=\"4.5\" step=\"0.1\"");
  input("Watomierz: czarny ekran (W)", "waty_czarny", number(config.wattsBlack, 1), "number", "min=\"0\" max=\"15\" step=\"0.1\"");
  input("Watomierz: szary wzór (W)", "waty_szary", number(config.wattsGray, 1), "number", "min=\"0\" max=\"80\" step=\"0.1\"");
  h += "<p class=\"opis\">Przyjęty model: " + number(s.power.idleAmps, 2) + " A bez świecenia, " +
       number(s.power.fullWhiteAmps, 1) + " A więcej przy pełnej bieli. Zera = wartości domyślne.</p>";

  h += "<h2>Miejsce i godziny</h2>";
  input("Szerokość geograficzna", "szerokosc", number(s.latitude, 4), "text", "inputmode=\"decimal\"");
  input("Długość geograficzna", "dlugosc", number(s.longitude, 4), "text", "inputmode=\"decimal\"");
  input("Dzień od", "dzien_od", clockValue(s.schedule.dayStartMin), "time");
  input("Noc od", "noc_od", clockValue(s.schedule.nightStartMin), "time");
  input("Pobieranie danych co (minuty)", "odswiezanie", std::to_string(config.fetchMinutes), "number", "min=\"10\" max=\"120\"");

  h += "<h2>Plan ekranów</h2>";
  check("Pokazuj tylko Notowania (Mapa, niebo, Układ, F5 i Mandelbrot tylko z pilota)", "tylko_notowania", s.schedule.onlyQuotes);
  h += "<h2>Mandelbrot (ekran hobby)</h2>";
  check("Pokazuj tylko Mandelbrota zamiast planu doby", "mandelbrot", s.schedule.onlyMandelbrot);
  h += "<label for=\"paleta\">Paleta</label><select id=\"paleta\" name=\"paleta\">";
  static const char* const palettes[kMandelbrotPalettes] = {"złoto i błękit", "lód", "szarości"};
  for (int n = 0; n < kMandelbrotPalettes; ++n) option(n, palettes[n], n == s.mandelbrotPalette);
  h += "</select>";

  h += "<h2>Heat mapy</h2>";
  check("Włącz heat mapy (osobny plik heatmapy.json, ekrany wybierane z pilota; krypto odświeżane co godzinę)", "heat", s.heatEnabled);

  h += "<h2>Warszawa z samolotami (próba)</h2>";
  check("Włącz próby ekranu F8 (WiFi działa wtedy cały czas pokazu)", "f8", s.f8Enabled);
  input("Dom: szerokość geograficzna", "dom_szer", s.homeShown ? number(s.homeLatitude, 4) : "", "text",
        "inputmode=\"decimal\" placeholder=\"puste: bez znacznika\"");
  input("Dom: długość geograficzna", "dom_dlug", s.homeShown ? number(s.homeLongitude, 4) : "", "text",
        "inputmode=\"decimal\"");
  h += "<p class=\"opis\">Położenie domu zostaje tylko w pamięci tablicy. Samoloty: "
       "<a href=\"https://adsb.fi\">adsb.fi</a>. Trasy: adsbdb.com. Mapa: © OpenStreetMap.</p>";

  h += "<h2>Pilot z telefonu</h2>";
  check("Jasność według Słońca (płynnie między nocną a dzienną, plan ekranów bez zmian)", "jasnosc_slonce", s.sunBrightness);
  input("Pełna dzienna od wysokości Słońca (stopnie)", "slonce_dzien", number(s.sunDayAltitude, 0), "number", "min=\"-17\" max=\"40\" step=\"1\"");
  input("Nocna poniżej wysokości Słońca (stopnie)", "slonce_noc", number(s.sunNightAltitude, 0), "number", "min=\"-18\" max=\"39\" step=\"1\"");
  check("Automatyczna jasność z czujnika światła (BH1750 podłączony do tablicy, patrz instrukcja; bez czujnika zostaje plan doby)", "autojasnosc", s.autoBrightness);
  check("Włącz pilota (WiFi działa wtedy cały czas, strona http://tablica.local w sieci domowej)", "pilot", s.remoteEnabled);
  h += "<p class=\"opis\">Parowanie kodem PIN pokazanym na tablicy. Nic nie jest wystawiane do internetu. "
       "To próba (docs/06_decyzje.md): sprawdź, czy panele nie migają.</p>";

  h += "<h2>Panele</h2><p class=\"opis\">Wartości ustala program testowy paneli.</p><label for=\"uklad\">Układ</label>"
       "<select id=\"uklad\" name=\"uklad\">";
  const int preset = presetOf(config.layout);
  for (int n = 0; n < kLayoutPresets; ++n) option(n, "gotowy układ " + std::to_string(n + 1), n == preset);
  h += std::string("<option value=\"wlasny\"") + (preset < 0 ? " selected" : "") + ">własny (poniżej)</option></select>";
  static const char* const places[kPanels] = {"Lewy górny", "Prawy górny", "Lewy dolny", "Prawy dolny"};
  for (int place = 0; place < kPanels; ++place) {
    const std::string n(1, static_cast<char>('0' + place));
    h += std::string("<label>") + places[place] + ": numer panelu</label><select name=\"odcinek" + n + "\">";
    for (int k = 0; k < kPanels; ++k) option(k + 1, std::to_string(k + 1), config.layout.segment[place] == k);
    h += "</select>";
    check("obrócony o 180°", "obrot" + n, config.layout.rotated[place]);
  }
  h += "<label for=\"kolory\">Kolejność kolorów</label><select id=\"kolory\" name=\"kolory\">";
  for (int n = 0; n < kColorOrders; ++n) option(n, colorOrderName(n), n == config.colorOrder);
  h += "</select><label for=\"sterownik\">Sterownik paneli</label><select id=\"sterownik\" name=\"sterownik\">";
  for (int n = 0; n < kDriverVariants; ++n) option(n, driverName(n), n == config.driver);
  h += "</select><label for=\"pamiec_paneli\">Pamięć buforów paneli (zmiana po restarcie)</label>"
       "<select id=\"pamiec_paneli\" name=\"pamiec_paneli\">";
  for (int n = 0; n < kPanelMemoryModes; ++n) option(n, panelMemoryName(n), n == config.panelMemory);
  h += "</select><p class=\"opis\">Mniej pamięci na panele zostawia więcej pamięci wewnętrznej na WiFi i pobieranie danych. "
       "6 bitów to nieco mniej płynne ciemne gradienty, pojedynczy bufor może dawać drobne zakłócenia obrazu przy "
       "zmianie klatki. Zmieniaj tylko, gdy dane się nie pobierają.</p>"
       "<button type=\"submit\">Zapisz i uruchom ponownie</button></form>";
  if (s.f8Enabled) {
    h += "<form method=\"post\" action=\"/f8\"><button type=\"submit\">Pokaż F8 przez 5 minut</button></form>"
         "<p class=\"opis\">Tablica uruchomi się ponownie, pokaże F8 przez 5 minut i wróci do planu.</p>";
  }

  h += "<h2>Aktualizacja programu</h2><p class=\"opis\">Obecna wersja: " + htmlEscape(version) + "</p>"
       "<form method=\"post\" action=\"/aktualizuj\"><button type=\"submit\">Pobierz i zainstaluj nowszą</button></form>"
       "<p class=\"opis\">Instaluje tylko wersję nowszą od obecnej. Zapis jest odrzucany, dopóki obecna wersja nie została "
       "potwierdzona (kilka minut po starcie).</p>"
       "<form method=\"post\" action=\"/aktualizuj\"><p class=\"opis\"><b>Uwaga, powrót do starszej wersji.</b> "
       "Starsza wersja może nie mieć poprawek i nowych ustawień. Użyj tylko, gdy nowa wersja źle działa.</p>"
       "<label><input type=\"checkbox\" name=\"starsza\" value=\"tak\" required> Rozumiem, że wracam do starszej wersji</label>"
       "<button type=\"submit\">Zainstaluj starszą wersję</button></form>"
       "<form method=\"post\" action=\"/wgraj\" enctype=\"multipart/form-data\"><label>Albo plik .ota.bin z komputera "
       "(wersji pliku tablica nie zna)</label>"
       "<label><input type=\"checkbox\" name=\"potwierdzam\" value=\"tak\" required> Potwierdzam wgranie tego pliku</label>"
       "<input type=\"file\" name=\"plik\" accept=\".bin\" required><button type=\"submit\">Wgraj plik</button></form>"
       "</body></html>";
  return h;
}

}  // namespace fw
}  // namespace tablica
