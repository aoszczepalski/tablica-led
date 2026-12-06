#include "data_model.h"

#include <algorithm>
#include <cmath>

#include "civil_time.h"
#include "json_reader.h"

namespace tablica {
namespace {

// Granice chroniące pamięć tablicy przed zepsutym plikiem.
constexpr std::size_t kMaxCountries = 64;
constexpr std::size_t kMaxTicker = 32;
constexpr std::size_t kMaxIntervals = 1024;
constexpr std::size_t kMaxPhases = 2048;
constexpr std::size_t kMaxNightPoints = 4096;
constexpr std::size_t kMaxWarnings = 128;  // wpis na każdy kod awarii
constexpr std::size_t kMaxText = 120;

bool digitsAt(std::string_view s, std::size_t from, std::size_t count, int& out) {
  if (s.size() < from + count) return false;
  out = 0;
  for (std::size_t i = from; i < from + count; ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
    out = out * 10 + (s[i] - '0');
  }
  return true;
}

bool parseDate(std::string_view s, int& year, int& month, int& day) {
  return digitsAt(s, 0, 4, year) && digitsAt(s, 5, 2, month) && digitsAt(s, 8, 2, day) && s[4] == '-' &&
         s[7] == '-' && year >= 1970 && year <= 2100 && month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

void readText(JsonReader& r, std::string& out) {
  std::string text;
  if (!r.string(text)) return;
  if (text.size() > kMaxText) text.resize(kMaxText);
  out = text;
}

// Liczba z podanego zakresu; poza nim pole zostaje puste.
void readNumber(JsonReader& r, double& out, double low = -1e18, double high = 1e18) {
  double value = 0;
  if (r.number(value) && value >= low && value <= high) out = value;
}

void readTime(JsonReader& r, int64_t& out) {
  std::string text;
  int64_t ms = 0;
  if (r.string(text) && parseUtc(text, ms)) out = ms;
}

void readDate(JsonReader& r, DataDate& out) {
  std::string text;
  int year = 0, month = 0, day = 0;
  if (r.string(text) && text.size() == 10 && parseDate(text, year, month, day)) out = {month, day, year};
}

bool isCountryCode(const std::string& s) {
  return s.size() == 2 && s[0] >= 'A' && s[0] <= 'Z' && s[1] >= 'A' && s[1] <= 'Z';
}

CountryData* countryFor(BoardData& data, const std::string& code) {
  for (CountryData& c : data.countries) {
    if (c.code == code) return &c;
  }
  if (!isCountryCode(code) || data.countries.size() >= kMaxCountries) return nullptr;
  data.countries.emplace_back();
  data.countries.back().code = code;
  return &data.countries.back();
}

// Lista "stopy" albo "rentownosci_10y".
bool readValues(JsonReader& r, BoardData& data, bool yields) {
  return r.array([&]() {
    std::string code;
    double value = kNoValue, change = 0;
    DataDate date;
    bool noBenchmark = false;
    int64_t arrivedMs = kNoTime, greyMs = kNoTime, yellowMs = kNoTime;
    r.object([&](std::string_view key) {
      if (key == "kod") readText(r, code);
      else if (key == "wartosc") readNumber(r, value, -20, 200);
      else if (key == "zmiana_1m") readNumber(r, change, -200, 200);
      else if (key == "data") readDate(r, date);
      else if (key == "bez_benchmarku") r.boolean(noBenchmark);
      else if (key == "nowe_od_utc") readTime(r, arrivedMs);
      else if (key == "szara_od_utc") readTime(r, greyMs);
      else if (key == "zolta_od_utc") readTime(r, yellowMs);
    });
    CountryData* c = countryFor(data, code);
    if (c == nullptr) return;
    if (yields) {
      c->yield = value;
      c->yieldChange = change;
      c->yieldDate = date;
      c->yieldNewMs = arrivedMs;
      c->yieldGreyFromMs = greyMs;
      c->yieldYellowFromMs = yellowMs;
      c->noBenchmark = noBenchmark;
    } else {
      c->rate = value;
      c->rateChange = change;
      c->rateDate = date;
    }
  });
}

void readTicker(JsonReader& r, BoardData& data) {
  r.array([&]() {
    TickerItem item;
    double decimals = -1;
    r.object([&](std::string_view key) {
      if (key == "nazwa") readText(r, item.name);
      else if (key == "wartosc") readNumber(r, item.value, 0, 1e9);
      else if (key == "zmiana_proc_1d") readNumber(r, item.changePct, -100, 1000);
      else if (key == "zmiana_proc_1m") readNumber(r, item.changePct1m, -100, 1000);
      else if (key == "zmiana_proc_1w") readNumber(r, item.changePct1w, -100, 1000);
      else if (key == "ath") readNumber(r, item.ath, 0, 1e9);
      else if (key == "od_szczytu_proc") readNumber(r, item.fromAthPct, -100, 1000);
      else if (key == "miejsca") readNumber(r, decimals, 0, 6);
      else if (key == "data") readDate(r, item.date);
      else if (key == "opozniony") r.boolean(item.delayed);
      else if (key == "szara_od_utc") readTime(r, item.greyFromMs);
    });
    item.decimals = static_cast<int>(decimals);
    if (!item.name.empty() && data.ticker.size() < kMaxTicker) data.ticker.push_back(item);
  });
}

void readSessions(JsonReader& r, BoardData& data) {
  r.array([&]() {
    std::string code;
    std::vector<Interval> sessions;
    bool listed = false;
    r.object([&](std::string_view key) {
      if (key == "kod") {
        readText(r, code);
      } else if (key == "sesje_utc") {
        listed = r.array([&]() {
          int64_t edge[2] = {kNoTime, kNoTime};
          int n = 0;
          r.array([&]() {
            if (n < 2) readTime(r, edge[n]);
            ++n;
          });
          if (n == 2 && edge[0] != kNoTime && edge[1] > edge[0] && sessions.size() < kMaxIntervals) {
            sessions.push_back({edge[0], edge[1]});
          }
        });
      }
    });
    CountryData* c = countryFor(data, code);
    if (c == nullptr || !listed) return;
    c->hasCalendar = true;
    c->sessions = std::move(sessions);
  });
}

GpwPhase phaseFromName(const std::string& name) {
  if (name == "PRZED OTW.") return GpwPhase::kPreOpen;
  if (name == "NOTOWANIA") return GpwPhase::kTrading;
  if (name == "PRZED ZAMK.") return GpwPhase::kPreClose;
  if (name == "DOGRYWKA") return GpwPhase::kAfterHours;
  return GpwPhase::kClosed;
}

void readPhases(JsonReader& r, BoardData& data) {
  r.array([&]() {
    PhaseSpan span{{kNoTime, kNoTime}, GpwPhase::kClosed};
    std::string name;
    r.object([&](std::string_view key) {
      if (key == "od") readTime(r, span.time.startMs);
      else if (key == "do") readTime(r, span.time.endMs);
      else if (key == "faza") readText(r, name);
    });
    span.phase = phaseFromName(name);
    if (span.phase != GpwPhase::kClosed && span.time.startMs != kNoTime && span.time.endMs > span.time.startMs &&
        data.gpwPhases.size() < kMaxPhases) {
      data.gpwPhases.push_back(span);
    }
  });
}

void readWeather(JsonReader& r, Weather& weather) {
  r.object([&](std::string_view key) {
    if (key == "teraz") {
      r.object([&](std::string_view field) {
        if (field == "temp") readNumber(r, weather.temp, -90, 60);
        else if (field == "ikona") readText(r, weather.icon);
        else if (field == "chm_n") readNumber(r, weather.low, 0, 100);
        else if (field == "chm_s") readNumber(r, weather.mid, 0, 100);
        else if (field == "chm_w") readNumber(r, weather.high, 0, 100);
        else if (field == "opad") readNumber(r, weather.precipitation, 0, 500);
      });
    } else if (key == "noc") {
      r.array([&]() {
        NightPoint p;
        double low = kNoValue, mid = kNoValue, high = kNoValue, code = -1;
        r.object([&](std::string_view field) {
          if (field == "czas_utc") readTime(r, p.timeMs);
          else if (field == "T") readNumber(r, p.temp, -90, 60);
          else if (field == "Td") readNumber(r, p.dew, -90, 60);
          else if (field == "rh") readNumber(r, p.humidity, 0, 100);
          else if (field == "chm_n") readNumber(r, low, 0, 100);
          else if (field == "chm_s") readNumber(r, mid, 0, 100);
          else if (field == "chm_w") readNumber(r, high, 0, 100);
          else if (field == "wiatr") readNumber(r, p.wind, 0, 200);
          else if (field == "porywy") readNumber(r, p.gust, 0, 300);
          else if (field == "wiatr_250") readNumber(r, p.jetWind, 0, 300);
          else if (field == "aod") readNumber(r, p.aerosols, 0, 10);
          else if (field == "opad") readNumber(r, p.precipitation, 0, 500);
          else if (field == "kod") readNumber(r, code, 0, 99);
        });
        // Bez czasu, temperatur i chmur nie da się ocenić nieba.
        if (p.timeMs == kNoTime || std::isnan(p.temp) || std::isnan(p.dew) || std::isnan(low) || std::isnan(mid) ||
            std::isnan(high) || weather.night.size() >= kMaxNightPoints) {
          return;
        }
        p.code = static_cast<int>(code);
        p.low = low;
        p.mid = mid;
        p.high = high;
        weather.night.push_back(p);
      });
    }
  });
}

void readWarnings(JsonReader& r, BoardData& data) {
  r.array([&]() {
    Warning w;
    std::string level;
    std::vector<std::string> codes;
    r.object([&](std::string_view key) {
      if (key == "poziom") {
        readText(r, level);
      } else if (key == "tekst") {
        readText(r, w.text);
      } else if (key == "kod") {
        readText(r, w.code);
      } else if (key == "kody") {
        r.array([&]() {
          std::string code;
          readText(r, code);
          if (!code.empty() && codes.size() < kMaxWarnings) codes.push_back(code);
        });
      }
    });
    w.failure = level == "awaria";
    if (w.text.empty()) return;
    // "kody": jeden komunikat dla wielu wartości, w pamięci po wpisie na każdy kod.
    if (codes.empty()) codes.push_back(w.code);
    for (const std::string& code : codes) {
      w.code = code;
      if (data.warnings.size() < kMaxWarnings) data.warnings.push_back(w);
    }
  });
}

constexpr std::size_t kMaxQuarantine = 8;

void readQuarantine(JsonReader& r, BoardData& data) {
  r.array([&]() {
    QuarantineItem item;
    r.object([&](std::string_view key) {
      if (key == "poz") readText(r, item.name);
      else if (key == "wartosc") readNumber(r, item.value, -1e12, 1e12);
      else if (key == "od_utc") readTime(r, item.sinceMs);
    });
    if (!item.name.empty() && data.quarantine.size() < kMaxQuarantine) data.quarantine.push_back(std::move(item));
  });
}

constexpr std::size_t kMaxSeriesNotes = 8;

void readSeriesNotes(JsonReader& r, BoardData& data) {
  r.array([&]() {
    SeriesNote note;
    r.object([&](std::string_view key) {
      if (key == "poz") readText(r, note.name);
      else if (key == "powod") readText(r, note.reason);
      else if (key == "data") readText(r, note.date);
    });
    if (!note.name.empty() && !note.reason.empty() && data.seriesNotes.size() < kMaxSeriesNotes) {
      data.seriesNotes.push_back(std::move(note));
    }
  });
}

}  // namespace

bool parseUtc(std::string_view s, int64_t& outMs) {
  int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0, millis = 0;
  if (s.size() < 20 || !parseDate(s, year, month, day) || s[10] != 'T' || !digitsAt(s, 11, 2, hour) ||
      s[13] != ':' || !digitsAt(s, 14, 2, minute) || s[16] != ':' || !digitsAt(s, 17, 2, second) || hour > 23 ||
      minute > 59 || second > 60 || s.back() != 'Z') {
    return false;
  }
  if (s.size() > 20) {
    if (s[19] != '.' || s.size() < 22 || s.size() > 30) return false;
    int scale = 100;
    for (std::size_t i = 20; i + 1 < s.size(); ++i) {
      if (s[i] < '0' || s[i] > '9') return false;
      millis += (s[i] - '0') * scale;
      scale /= 10;
    }
  }
  outMs = utcMsFromCivil(year, month, day, hour, minute, second) + millis;
  return true;
}

const CountryData* BoardData::country(std::string_view code) const {
  for (const CountryData& c : countries) {
    if (c.code == code) return &c;
  }
  return nullptr;
}

ParseStatus parseBoardData(std::string_view json, BoardData& out) {
  BoardData data;
  JsonReader r(json);
  double version = 0;
  bool hasRates = false;
  const bool isObject = r.object([&](std::string_view key) {
    if (key == "wersja") {
      r.number(version);
    } else if (key == "mock") {
      r.boolean(data.mock);
    } else if (key == "wygenerowano_utc") {
      readTime(r, data.generatedMs);
    } else if (key == "stopy") {
      hasRates = readValues(r, data, false);  // "stopy" o zlym typie nie liczy sie jako dane
    } else if (key == "rentownosci_10y") {
      readValues(r, data, true);
    } else if (key == "pasek") {
      readTicker(r, data);
    } else if (key == "gieldy") {
      readSessions(r, data);
    } else if (key == "gpw_fazy_utc") {
      readPhases(r, data);
    } else if (key == "pogoda") {
      readWeather(r, data.weather);
    } else if (key == "iss_tle") {
      std::string lines[2];
      int n = 0;
      r.array([&]() {
        if (n < 2) readText(r, lines[n]);
        ++n;
      });
      if (n == 2) data.iss.init(lines[0], lines[1]);
    } else if (key == "voyager1") {
      r.object([&](std::string_view field) {
        if (field == "czas_utc") readTime(r, data.voyager.timeMs);
        else if (field == "km") readNumber(r, data.voyager.km, 1e9, 1e12);
        else if (field == "kms") readNumber(r, data.voyager.kmPerSecond, -100, 100);
      });
    } else if (key == "ostrzezenia") {
      readWarnings(r, data);
    } else if (key == "kwarantanna") {
      readQuarantine(r, data);
    } else if (key == "kontrola_serii") {
      readSeriesNotes(r, data);
    }
  });
  if (!r.ok() || !r.atEnd()) return ParseStatus::kBadJson;
  if (!isObject || version != 2 || !hasRates) return ParseStatus::kNotData;

  std::stable_sort(data.weather.night.begin(), data.weather.night.end(),
                   [](const NightPoint& a, const NightPoint& b) { return a.timeMs < b.timeMs; });
  if (!std::isnan(data.weather.temp) && data.generatedMs != kNoTime) data.weather.observedMs = data.generatedMs;
  data.loaded = true;
  data.heat = out.heat;
  data.spolki = out.spolki;
  data.calendar = out.calendar;
  out = std::move(data);
  return ParseStatus::kOk;
}

bool carryOverWeather(const Weather& previous, int64_t freshGeneratedMs, Weather& fresh) {
  bool carried = false;
  if (std::isnan(fresh.temp) && !std::isnan(previous.temp) && previous.observedMs != kNoTime &&
      freshGeneratedMs != kNoTime && freshGeneratedMs >= previous.observedMs &&
      freshGeneratedMs - previous.observedMs <= kWeatherCarryMaxMs) {
    fresh.temp = previous.temp;
    fresh.icon = previous.icon;
    fresh.low = previous.low;
    fresh.mid = previous.mid;
    fresh.high = previous.high;
    fresh.precipitation = previous.precipitation;
    fresh.observedMs = previous.observedMs;
    carried = true;
  }
  if (fresh.night.empty() && !previous.night.empty()) {
    fresh.night = previous.night;
    carried = true;
  }
  return carried;
}

std::vector<Warning> activeWarnings(const BoardData& data, int64_t nowMs) {
  std::vector<Warning> out;
  if (!data.loaded) {
    out.push_back({true, data.accessDenied ? "BRAK DANYCH: SPRAWDZ TOKEN" : "BRAK DANYCH", ""});
    return out;
  }
  const auto two = [](int v) {
    return std::string{static_cast<char>('0' + v / 10 % 10), static_cast<char>('0' + v % 10)};
  };
  // "DANE Z dd.mm GG:MM" według czasu warszawskiego wygenerowania pliku.
  const auto dataFrom = [&data, &two]() {
    if (data.generatedMs == kNoTime) return std::string("DANE Z --.--");
    const LocalTime t = toWarsaw(data.generatedMs);
    return "DANE Z " + two(t.day) + "." + two(t.month) + " " + two(t.hour) + ":" + two(t.minute);
  };
  if (data.accessDenied) out.push_back({true, "BRAK DOSTEPU (TOKEN), " + dataFrom(), ""});
  // Ten sam tekst (jeden komunikat dla wielu kodów) trafia do paska tylko raz.
  const auto add = [&out](const Warning& w) {
    for (const Warning& have : out) {
      if (have.failure == w.failure && have.text == w.text) return;
    }
    out.push_back(w);
  };
  for (const Warning& w : data.warnings) {
    if (w.failure) add(w);
  }
  bool stale = false;
  for (const Warning& w : data.warnings) {
    if (!w.failure) {
      add(w);
      stale = true;
    }
  }
  // Przy braku dostępu wiek pliku opisuje już pierwszy komunikat.
  if (!stale && !data.accessDenied && !data.mock && data.generatedMs != kNoTime &&
      nowMs - data.generatedMs > kStaleAfterHours * 60 * kMinuteMs && toWarsaw(nowMs).weekday < 5) {
    out.push_back({false, dataFrom() + ", BRAK POLACZENIA", ""});
  }
  return out;
}

bool hasFailure(const BoardData& data, std::string_view prefix, std::string_view name) {
  for (const Warning& w : data.warnings) {
    const std::string_view code = w.code;
    if (w.failure && code.size() == prefix.size() + name.size() && code.substr(0, prefix.size()) == prefix &&
        code.substr(prefix.size()) == name) {
      return true;
    }
  }
  return false;
}

}  // namespace tablica
