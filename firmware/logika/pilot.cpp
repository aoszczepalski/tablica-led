#include "pilot.h"

#include "napis_zapis.h"
#include "calendar_data.h"
#include "pliki_dodatkowe.h"
#include "spolki_data.h"
#include "stosy.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace tablica {
namespace fw {
namespace {

bool isDigits(std::string_view s) {
  if (s.empty()) return false;
  for (const char c : s) {
    if (c < '0' || c > '9') return false;
  }
  return true;
}

bool isHex(std::string_view s) {
  if (s.size() != kTokenHexChars) return false;
  for (const char c : s) {
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return true;
}

// Porównanie bez skracania przy pierwszej różnicy.
bool sameText(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  unsigned diff = 0;
  for (std::size_t i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
  return diff == 0;
}

bool parseInt(std::string_view text, int& out) {
  if (text.empty()) {
    out = 0;
    return true;
  }
  std::size_t i = 0;
  bool negative = false;
  if (text[0] == '-') {
    negative = true;
    i = 1;
  }
  if (i >= text.size() || text.size() - i > 6) return false;
  long value = 0;
  for (; i < text.size(); ++i) {
    if (text[i] < '0' || text[i] > '9') return false;
    value = value * 10 + (text[i] - '0');
  }
  out = static_cast<int>(negative ? -value : value);
  return true;
}

void put(std::string& out, long long value) {
  char buffer[24];  // bez tymczasowego std::string przy każdej liczbie
  std::snprintf(buffer, sizeof buffer, "%lld", value);
  out += buffer;
}

void putFixed(std::string& out, double value, int digits) {
  char buffer[32];
  std::snprintf(buffer, sizeof buffer, "%.*f", digits, value);
  out += buffer;
}

void putKey(std::string& out, const char* key) {
  if (out.back() != '{') out += ',';
  out += '"';
  out += key;
  out += "\":";
}

// Napisy w JSON bez cudzysłowów i znaków sterujących (wersja to zwykły skrót commita).
void putString(std::string& out, std::string_view text) {
  out += '"';
  for (const char c : text) {
    if (c == '"' || c == '\\' || static_cast<unsigned char>(c) < 0x20) continue;
    out += c;
  }
  out += '"';
}

}  // namespace

std::string PilotAuth::beginPairing(int64_t nowMs, uint32_t random) {
  if (nowMs < lockedUntilMs_) return {};
  if (!pinToShow(nowMs).empty()) return pin_;
  char digits[kPinDigits + 1];
  uint32_t value = random;
  for (int i = 0; i < kPinDigits; ++i) {
    digits[i] = static_cast<char>('0' + value % 10);
    value /= 10;
  }
  digits[kPinDigits] = 0;
  pin_ = digits;
  pinUntilMs_ = nowMs + kPinValidMs;
  tries_ = 0;
  return pin_;
}

std::string PilotAuth::pinToShow(int64_t nowMs) const {
  return !pin_.empty() && nowMs < pinUntilMs_ ? pin_ : std::string();
}

PairResult PilotAuth::tryPin(std::string_view pin, int64_t nowMs, const uint32_t random[4], std::string& token) {
  if (nowMs < lockedUntilMs_) return PairResult::kLocked;
  if (pinToShow(nowMs).empty()) return PairResult::kNoPin;
  if (!isDigits(pin) || !sameText(pin, pin_)) {
    if (++tries_ >= kMaxPinTries) {
      pin_.clear();
      tries_ = 0;
      lockedUntilMs_ = nowMs + kPinCooldownMs;
      return PairResult::kLocked;
    }
    return PairResult::kWrongPin;
  }
  static const char hex[] = "0123456789abcdef";
  token.clear();
  for (int i = 0; i < 4; ++i) {
    for (int shift = 28; shift >= 0; shift -= 4) token += hex[(random[i] >> shift) & 0xf];
  }
  tokens_[next_] = token;
  next_ = (next_ + 1) % kMaxPaired;
  if (count_ < kMaxPaired) ++count_;
  pin_.clear();
  tries_ = 0;
  return PairResult::kOk;
}

bool PilotAuth::authorized(std::string_view cookieHeader) const {
  // Nagłówek wygląda tak: a=1; pilot=abc; b=2
  while (!cookieHeader.empty()) {
    while (!cookieHeader.empty() && (cookieHeader.front() == ' ' || cookieHeader.front() == ';')) {
      cookieHeader.remove_prefix(1);
    }
    const std::size_t end = cookieHeader.find(';');
    const std::string_view part = cookieHeader.substr(0, end);
    if (part.size() > 6 && part.substr(0, 6) == "pilot=") {
      const std::string_view value = part.substr(6);
      if (isHex(value)) {
        for (int i = 0; i < kMaxPaired; ++i) {
          if (!tokens_[i].empty() && sameText(value, tokens_[i])) return true;
        }
      }
    }
    if (end == std::string_view::npos) break;
    cookieHeader.remove_prefix(end + 1);
  }
  return false;
}

void PilotAuth::revokeAll() {
  for (std::string& t : tokens_) t.clear();
  count_ = 0;
  next_ = 0;
}

std::string PilotAuth::serialize() const {
  std::string out;
  for (int i = 0; i < kMaxPaired; ++i) {
    if (tokens_[i].empty()) continue;
    if (!out.empty()) out += ',';
    out += tokens_[i];
  }
  return out;
}

void PilotAuth::load(std::string_view text) {
  revokeAll();
  while (!text.empty() && count_ < kMaxPaired) {
    const std::size_t end = text.find(',');
    const std::string_view part = text.substr(0, end);
    if (isHex(part)) tokens_[count_++] = std::string(part);
    if (end == std::string_view::npos) break;
    text.remove_prefix(end + 1);
  }
  next_ = count_ % kMaxPaired;
}

std::string cookieHeaderValue(std::string_view token) {
  return "pilot=" + std::string(token) + "; Path=/; Max-Age=31536000; HttpOnly; SameSite=Strict";
}

bool hostAllowed(std::string_view host) {
  const std::size_t colon = host.find(':');
  const std::string_view name = host.substr(0, colon);
  if (colon != std::string_view::npos && !isDigits(host.substr(colon + 1))) return false;
  if (name == "tablica.local" || name == "tablica") return true;
  // Adres IPv4 z czterema liczbami: do wejścia po adresie, gdy mDNS nie działa.
  int parts = 0;
  std::string_view rest = name;
  while (!rest.empty()) {
    const std::size_t dot = rest.find('.');
    const std::string_view number = rest.substr(0, dot);
    if (!isDigits(number) || number.size() > 3) return false;
    ++parts;
    if (dot == std::string_view::npos) break;
    rest.remove_prefix(dot + 1);
    if (rest.empty()) return false;
  }
  return parts == 4;
}

bool originAllowed(std::string_view origin, std::string_view host) {
  if (origin.empty()) return true;  // zwykłe zapytanie bez Origin (np. odczyt strony)
  return origin.size() == 7 + host.size() && origin.substr(0, 7) == "http://" && origin.substr(7) == host;
}

bool RefreshLimiter::allow(int64_t nowMs) {
  if (nowMs < nextMs_) return false;
  nextMs_ = nowMs + kRefreshCooldownMs;
  return true;
}

bool commandFromArgs(std::string_view name, std::string_view value, std::string_view minutes, Command& out) {
  int v = 0, m = 0;
  if (!parseInt(value, v) || !parseInt(minutes, m)) return false;
  return parseCommand(name, v, m, out);
}

std::string statusJson(const PilotStatus& s) {
  std::string out;
  statusJsonInto(s, out);
  return out;
}

void statusJsonInto(const PilotStatus& s, std::string& out) {
  out.clear();
  if (out.capacity() < kStatusJsonCapacity) out.reserve(kStatusJsonCapacity);  // jeden duży blok, bez rosnących kopii
  out += "{";
  putKey(out, "wersja");
  putString(out, s.version);
  putKey(out, "ekran");
  put(out, s.screen);
  putKey(out, "reczny");
  out += s.manual ? "true" : "false";
  putKey(out, "recznyDo");
  put(out, s.manualUntilMs);
  putKey(out, "jasnosc");
  putFixed(out, s.brightness, 1);
  putKey(out, "jasnoscReczna");
  put(out, s.brightnessDelta);
  putKey(out, "slonce");
  out += s.sunBrightness ? "true" : "false";
  putKey(out, "slonceTryb");
  put(out, s.sunMode);
  putKey(out, "kolory");
  put(out, s.changeColors);
  putKey(out, "wygaszoneDo");
  put(out, s.blankUntilMs);
  putKey(out, "krajPrzypiety");
  put(out, s.pinnedCountry);
  putKey(out, "krajDo");
  put(out, s.pinUntilMs);
  putKey(out, "tasmaPauza");
  out += s.tickerPaused ? "true" : "false";
  putKey(out, "tasmaTempo");
  put(out, s.tickerSpeed);
  putKey(out, "tasmaDo");
  put(out, s.tickerUntilMs);
  putKey(out, "pokazDo");
  put(out, s.showUntilMs);
  putKey(out, "kinoDo");
  put(out, s.cinemaUntilMs);
  putKey(out, "suwak");
  put(out, s.sliderPercent);
  putKey(out, "suwakDo");
  put(out, s.sliderUntilMs);
  putKey(out, "odblokowaneDo");
  put(out, s.unlockUntilMs);
  putKey(out, "jasnoscZadana");
  putFixed(out, s.requestedBrightness, 1);
  putKey(out, "czasPrzesuniety");
  out += s.timeShifted ? "true" : "false";
  putKey(out, "czasWidok");
  put(out, s.viewTimeMs);
  putKey(out, "czasBieg");
  put(out, s.timeDirection);
  putKey(out, "czasTempo");
  put(out, s.timeRate);
  putKey(out, "czasDo");
  put(out, s.timeUntilMs);
  putKey(out, "pradPrzy100");
  putFixed(out, s.ampsAt100, 3);
  putKey(out, "pradSpoczynek");
  putFixed(out, s.idleAmps, 3);
  putKey(out, "pradSredni");
  putFixed(out, s.avgAmps, 3);
  putKey(out, "pradSekund");
  put(out, s.avgSeconds);
  putKey(out, "pradTeraz");
  putFixed(out, s.nowAmps, 3);
  putKey(out, "limitPradu");
  putFixed(out, s.currentLimitAmps, 1);
  putKey(out, "wygaszona");
  out += s.blank ? "true" : "false";
  putKey(out, "paleta");
  put(out, s.palette);
  putKey(out, "heat");
  put(out, s.heatBoard);
  putKey(out, "wybor");
  put(out, s.choice);
  putKey(out, "wyborBrak");
  put(out, s.choiceLost);
  putKey(out, "wyborBrakWiersz");
  put(out, s.choiceLostEntry);
  putKey(out, "wyborCzas");
  put(out, s.timedChoice);
  putKey(out, "wyborCzasDo");
  put(out, s.timedChoiceUntilMs);
  putKey(out, "wyborDost");
  out += "[";
  for (int i = 0; i < kChoiceEntries; ++i) {
    if (i > 0) out += ",";
    put(out, s.choiceState[i]);
  }
  out += "]";
  putKey(out, "planWlasny");
  out += s.planOwn ? "true" : "false";
  putKey(out, "planZmiana");
  put(out, s.planVersion);
  putKey(out, "rysS");
  put(out, s.drawSession ? 1 : 0);
  putKey(out, "rysN");
  put(out, s.drawSaved);
  putKey(out, "rysP");
  put(out, s.drawPinned);
  putKey(out, "rysK");
  put(out, s.drawUndo);
  appendContentStatus(out, s.custom, s.textStripUntilMs, s.nowMs);
  appendAlarmStatus(out, s.alarms);
  putKey(out, "teraz");
  put(out, s.nowMs);
  putKey(out, "daneZ");
  put(out, s.dataGeneratedMs);
  putKey(out, "pobranie");
  put(out, s.lastFetchMs);
  putKey(out, "pobranieStan");
  put(out, s.lastFetchState);
  putKey(out, "brakDostepu");
  out += s.accessDenied ? "true" : "false";
  putKey(out, "prad");
  putFixed(out, s.amps, 2);
  putKey(out, "pamiec");
  put(out, s.freeHeap);
  putKey(out, "pamiecWewMin");
  put(out, s.minFreeInternal);
  putKey(out, "rssi");
  put(out, s.wifiRssi);
  putKey(out, "f8");
  out += s.f8Enabled ? "true" : "false";
  putKey(out, "klatkaMs");
  put(out, s.frameMs);
  putKey(out, "odStartuS");
  put(out, s.uptimeS);
  putKey(out, "restart");
  putString(out, s.resetReason);
  putKey(out, "pobranieBlad");
  put(out, s.fetchErrorMs);
  putKey(out, "samolotyCzas");
  put(out, s.planesMs);
  putKey(out, "samolotyKod");
  put(out, s.planesStatus);
  putKey(out, "samolotyBladCzas");
  put(out, s.planesErrorMs);
  putKey(out, "samolotyBladKod");
  put(out, s.planesErrorStatus);
  putKey(out, "slot");
  putString(out, s.slot);
  putKey(out, "aktualizacjaCzeka");
  out += s.updatePending ? "true" : "false";
  putKey(out, "doPotwierdzeniaS");
  put(out, s.confirmSeconds);
  putKey(out, "lux");
  putFixed(out, s.lux, 1);
  putKey(out, "autoProcent");
  putFixed(out, s.autoPercent, 1);
  putKey(out, "pobranieBladOpis");
  putString(out, s.fetchFailure);
  putKey(out, "pamiecWewBlok");
  put(out, s.largestInternal);
  putKey(out, "pobranieSlad");
  putString(out, s.fetchTrace);
  putKey(out, "tlsAlokacje");
  putString(out, s.tlsAllocStats);
  putKey(out, "tlsPsram");
  out += s.tlsExternal ? "true" : "false";
  const auto totals = [&](const char* key, const FetchDayTotals& t) {
    putKey(out, key);
    out += '[';
    put(out, t.ok);
    out += ',';
    put(out, t.notModified);
    out += ',';
    put(out, t.errors);
    out += ']';
  };
  totals("pobraniaDzis", s.fetchToday);
  totals("pobraniaWczoraj", s.fetchYesterday);
  putKey(out, "stosPobierania");
  put(out, s.fetchStackFree);
  putKey(out, "ip");
  putString(out, s.ip);
  putKey(out, "wifiRozlaczenia");
  put(out, s.wifiDisconnects);
  putKey(out, "wifiRozlaczenieKod");
  put(out, s.wifiLastReason);
  putKey(out, "wifiRozlaczenieTemuS");
  put(out, s.wifiLastDisconnectAgoS);
  putKey(out, "wifiBrakS");
  put(out, s.wifiDownS);
  putKey(out, "wifiNajdluzszaPrzerwaS");
  put(out, s.wifiLongestDownS);
  putKey(out, "wifiProby");
  put(out, s.wifiReconnectTries);
  putKey(out, "wifiSiecNr");
  put(out, s.wifiNetNumber);
  putKey(out, "wifiSieci");
  put(out, s.wifiNetCount);
  putKey(out, "wifiSiecNazwa");
  putString(out, s.wifiNetName);
  putKey(out, "wifiSiec1");
  putString(out, s.wifiNet1);
  putKey(out, "wifiSiec2");
  putString(out, s.wifiNet2);
  putKey(out, "wifiPrzelaczenieMs");
  put(out, s.wifiSwitchMs);
  putKey(out, "wifiPrzelaczenia");
  put(out, s.wifiSwitches);
  putKey(out, "wifiSiec1Wynik");
  put(out, s.wifiNetResult[0]);
  putKey(out, "wifiSiec1Kod");
  put(out, s.wifiNetCode[0]);
  putKey(out, "wifiSiec2Wynik");
  put(out, s.wifiNetResult[1]);
  putKey(out, "wifiSiec2Kod");
  put(out, s.wifiNetCode[1]);
  putKey(out, "serwerRestarty");
  put(out, s.serverRestarts);
  putKey(out, "serwerBledySprawdzenia");
  put(out, s.serverProbeFails);
  putKey(out, "serwerZapytania");
  put(out, s.serverRequests);
  putKey(out, "kwarantanna");
  out += '[';
  for (size_t i = 0; i < s.quarantine.size(); ++i) {
    const QuarantineEntry& q = s.quarantine[i];
    if (i > 0) out += ',';
    out += "{\"poz\":";
    putString(out, q.name);
    out += ",\"wartosc\":";
    if (q.hasValue && std::isfinite(q.value)) putFixed(out, q.value, 4);
    else out += "null";
    out += ",\"od\":";
    put(out, q.sinceMs);
    out += '}';
  }
  out += ']';
  putKey(out, "kontrolaSerii");
  out += '[';
  for (size_t i = 0; i < s.seriesNotes.size(); ++i) {
    const SeriesNote& n = s.seriesNotes[i];
    if (i > 0) out += ',';
    out += "{\"poz\":";
    putString(out, n.name);
    out += ",\"powod\":";
    putString(out, n.reason);
    out += ",\"data\":";
    putString(out, n.date);
    out += '}';
  }
  out += ']';
  putKey(out, "kalendarzWczytany");
  out += s.calendarLoaded ? "true" : "false";
  putKey(out, "kalendarzBezDaty");
  out += '[';
  for (size_t i = 0; i < s.calendarUndated.size(); ++i) {
    if (i > 0) out += ',';
    putString(out, s.calendarUndated[i]);
  }
  out += ']';
  putKey(out, "kalendarzBezWyn");
  out += '[';
  for (size_t i = 0; i < s.calendarLate.size(); ++i) {
    if (i > 0) out += ',';
    putString(out, s.calendarLate[i]);
  }
  out += ']';
  const auto fileFetch = [&](const char* key, const FileFetchStatus& f) {
    putKey(out, key);
    out += "{\"wynik\":";
    put(out, f.result);
    out += ",\"kod\":";
    put(out, f.httpStatus);
    out += ",\"czas\":";
    put(out, f.lastMs);
    out += ",\"nowyCzas\":";
    put(out, f.lastNewMs);
    out += ",\"wygenerowano\":";
    put(out, f.generatedMs);
    out += ",\"nastepne\":";
    put(out, f.nextMs);
    out += ",\"rozmiar\":";
    put(out, f.bytes);
    out += ",\"odlozenia\":";
    put(out, f.deferrals);
    out += ",\"odlozWolne\":";
    put(out, f.deferFreeBytes);
    out += ",\"odlozBlok\":";
    put(out, f.deferBlockBytes);
    out += ",\"licz\":[";
    put(out, f.ok);
    out += ',';
    put(out, f.notModified);
    out += ',';
    put(out, f.errors);
    out += "],\"wczytany\":";
    out += f.loaded ? "true" : "false";
    out += '}';
  };
  fileFetch("spolkiPobranie", s.spolkiFetch);
  fileFetch("kalendarzPobranie", s.calendarFetch);
  fileFetch("heatPobranie", s.heatFetch);
  putKey(out, "heatWczytane");
  out += s.heatLoaded ? "true" : "false";
  putKey(out, "heatWlaczone");
  out += s.heatEnabled ? "true" : "false";
  putKey(out, "spolkiWczytane");
  out += s.spolkiLoaded ? "true" : "false";
  putKey(out, "spolkiDiag");
  out += '[';
  for (size_t i = 0; i < s.spolkiDiag.size(); ++i) {
    if (i > 0) out += ',';
    putString(out, s.spolkiDiag[i]);
  }
  out += ']';
  putKey(out, "panelTryb");
  putString(out, s.panelMode);
  putKey(out, "zaciecLacznie");
  put(out, s.stallCount);
  putKey(out, "panelRysUs");
  put(out, s.panelDrawUs);
  putKey(out, "panelZamianaUs");
  put(out, s.panelFlipUs);
  putKey(out, "panelZmienione");
  put(out, s.panelChanged);
  putKey(out, "mdnsDziala");
  out += s.mdnsRunning ? "true" : "false";
  putKey(out, "mdnsRestarty");
  put(out, s.mdnsRestarts);
  putKey(out, "siecPowrot");
  out += s.networkReverted ? "true" : "false";
  putKey(out, "powrot");
  out += s.rolledBack ? "true" : "false";
  out += '}';
}

void diagnosticsJsonInto(const PilotStatus& s, std::string& out) {
  out.clear();
  out += "{\"klatkiEkranow\":[";
  for (size_t i = 0; i < s.screenTimings.size(); ++i) {
    const ScreenTiming& t = s.screenTimings[i];
    if (i > 0) out += ',';
    out += "{\"screen\":";
    put(out, t.screen);
    out += ",\"frames\":";
    put(out, t.frames);
    out += ",\"avgUs\":";
    put(out, t.avgUs);
    out += ",\"maxUs\":";
    put(out, t.maxUs);
    out += ",\"showUs\":";
    put(out, t.showAvgUs);
    out += ",\"stackFree\":";
    put(out, t.stackFree);
    out += '}';
  }
  out += ']';
  const auto list = [&out](const char* key, const LineList& v) {
    putKey(out, key);
    out += '[';
    for (size_t i = 0; i < v.size(); ++i) {
      if (i > 0) out += ',';
      putString(out, v[i]);
    }
    out += ']';
  };
  list("dziennik", s.crashLog);
  list("pamiecStart", s.memStages);
  list("pamiecCo10min", s.memHistory);
  list("stosy", s.taskStacks);
  list("pilotPamiec", s.pilotMemory);
  list("zaciecia", s.stalls);
  list("pobraniaPamiec", s.fetchHistory);
  out += '}';
}

std::string diagnosticsJson(const PilotStatus& status) {
  std::string out;
  diagnosticsJsonInto(status, out);
  return out;
}

std::vector<QuarantineEntry> quarantineEntries(const BoardData& data) {
  std::vector<QuarantineEntry> out;
  for (const QuarantineItem& q : data.quarantine) {
    QuarantineEntry entry;
    entry.name = q.name;
    entry.hasValue = std::isfinite(q.value);
    entry.value = entry.hasValue ? q.value : 0;
    entry.sinceMs = q.sinceMs == kNoTime ? 0 : q.sinceMs;
    out.push_back(std::move(entry));
  }
  return out;
}

FileFetchStatus fileFetchStatus(const FileFetchInfo& info) {
  FileFetchStatus f;
  f.result = static_cast<int>(info.lastResult);
  f.httpStatus = info.status;
  f.lastMs = info.lastAttemptMs == kNoTime ? 0 : info.lastAttemptMs;
  f.lastNewMs = info.lastNewMs == kNoTime ? 0 : info.lastNewMs;
  f.generatedMs = info.generatedMs == kNoTime ? 0 : info.generatedMs;
  f.nextMs = info.nextDueMs;
  f.bytes = info.bytes;
  f.deferrals = info.deferrals;
  f.deferFreeBytes = info.deferFreeBytes;
  f.deferBlockBytes = info.deferBlockBytes;
  f.ok = info.ok;
  f.notModified = info.notModified;
  f.errors = info.errors;
  f.loaded = info.loaded;
  return f;
}

void fillSpolkiStatus(const BoardData& data, PilotStatus& status) {
  status.spolkiLoaded = data.spolki != nullptr;
  status.spolkiDiag.clear();
  if (data.spolki != nullptr) status.spolkiDiag = spolkiDiagnostics(*data.spolki);
}

void fillCalendarStatus(const BoardData& data, PilotStatus& status, int64_t nowMs) {
  status.calendarLoaded = data.calendar != nullptr;
  status.calendarUndated.clear();
  status.calendarLate.clear();
  if (data.calendar == nullptr) return;
  status.calendarUndated = data.calendar->undated;
  status.calendarLate = calendarDiagnostics(*data.calendar, nowMs);
}

void taskStackLineInto(char* out, size_t capacity, const char* name, int sizeBytes, uint32_t freeBytes) {
  std::snprintf(out, capacity, "%s: stos %d B, wolne co najmniej %u B", name, sizeBytes, static_cast<unsigned>(freeBytes));
}

std::string taskStackLine(const char* name, int sizeBytes, uint32_t freeBytes) {
  char text[96];
  taskStackLineInto(text, sizeof text, name, sizeBytes, freeBytes);
  return text;
}

void PilotStatus::recycle() {
  // Wszystko, co trzyma pamięć, przechodzi do nowego obiektu przez zamianę (bez kopii), liczby biorą się z domyślnych.
  PilotStatus fresh;
  fresh.version.swap(version);
  fresh.resetReason.swap(resetReason);
  fresh.slot.swap(slot);
  fresh.fetchFailure.swap(fetchFailure);
  fresh.fetchTrace.swap(fetchTrace);
  fresh.tlsAllocStats.swap(tlsAllocStats);
  fresh.ip.swap(ip);
  fresh.wifiNetName.swap(wifiNetName);
  fresh.wifiNet1.swap(wifiNet1);
  fresh.wifiNet2.swap(wifiNet2);
  fresh.panelMode.swap(panelMode);
  fresh.screenTimings.swap(screenTimings);
  fresh.quarantine.swap(quarantine);
  fresh.seriesNotes.swap(seriesNotes);
  fresh.calendarUndated.swap(calendarUndated);
  fresh.calendarLate.swap(calendarLate);
  fresh.spolkiDiag.swap(spolkiDiag);
  fresh.crashLog.swap(crashLog);
  fresh.memStages.swap(memStages);
  fresh.memHistory.swap(memHistory);
  fresh.taskStacks.swap(taskStacks);
  fresh.pilotMemory.swap(pilotMemory);
  fresh.stalls.swap(stalls);
  fresh.fetchHistory.swap(fetchHistory);
  *this = std::move(fresh);
  version.clear();
  resetReason.clear();
  slot.clear();
  fetchFailure.clear();
  fetchTrace.clear();
  tlsAllocStats.clear();
  ip.clear();
  wifiNetName.clear();
  wifiNet1.clear();
  wifiNet2.clear();
  panelMode.clear();
  screenTimings.clear();
  crashLog.clear();
  memStages.clear();
  memHistory.clear();
  taskStacks.clear();
  pilotMemory.clear();
  stalls.clear();
  fetchHistory.clear();
}

void PilotStatus::reserveDiagnostics() {
  memStages.reserve(16, 200);
  memHistory.reserve(18, 200);
  taskStacks.reserve(10, 100);
  pilotMemory.reserve(10, 512);
  stalls.reserve(5, 256);
  fetchHistory.reserve(5, 256);
  crashLog.reserve(10, 300);
  fetchFailure.reserve(500);
  fetchTrace.reserve(400);
  tlsAllocStats.reserve(120);
  panelMode.reserve(240);
}

}  // namespace fw
}  // namespace tablica
