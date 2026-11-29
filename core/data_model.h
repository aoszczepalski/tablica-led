#pragma once
// Dane z dane.json (format: docs/03_dane.md) i ich czytanie. Wszystkie czasy w UTC, w milisekundach.
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "sgp4.h"

namespace tablica {

// Brak liczby i brak czasu.
constexpr double kNoValue = std::numeric_limits<double>::quiet_NaN();
constexpr int64_t kNoTime = std::numeric_limits<int64_t>::min();

// Przedział startMs <= t < endMs.
struct Interval {
  int64_t startMs;
  int64_t endMs;
};

// Data wartości (miesiąc i dzień od 1); 0 = brak.
struct DataDate {
  int month = 0;
  int day = 0;
  int year = 0;
};

struct CountryData {
  std::string code;  // dwie wielkie litery
  double rate = kNoValue;
  double rateChange = 0;  // zmiana stopy w ostatnim miesiącu
  DataDate rateDate;
  double yield = kNoValue;  // rentowność 10-letnia
  double yieldChange = 0;
  DataDate yieldDate;
  bool noBenchmark = false;  // kraj bez dziennego benchmarku 10Y: wartość jest miesięczna
  bool hasCalendar = false;  // czy plik zawiera sesje tej giełdy
  std::vector<Interval> sessions;
};

struct TickerItem {
  std::string name;
  double value = kNoValue;
  double changePct = kNoValue;  // zmiana dzienna w procentach
  double ath = kNoValue;        // najwyższe zamknięcie w historii
  double fromAthPct = kNoValue;
  int decimals = -1;  // -1 = według nazwy
  DataDate date;      // dzień notowania
  bool delayed = false;  // rynek ma już nowszą sesję: tablica pokazuje datę
};

enum class GpwPhase : uint8_t { kClosed = 0, kPreOpen, kTrading, kPreClose, kAfterHours };

struct PhaseSpan {
  Interval time;
  GpwPhase phase;
};

// Prognoza na jedną godzinę nocy. Chmury w procentach, wiatr w m/s.
struct NightPoint {
  int64_t timeMs = kNoTime;
  double temp = kNoValue;
  double dew = kNoValue;
  double humidity = kNoValue;  // gdy brak, liczona z temperatury i punktu rosy
  double low = 0, mid = 0, high = 0;
  double wind = 0, gust = 0, jetWind = 0;  // jetWind: na poziomie 250 hPa
  double aerosols = 0;                     // grubość optyczna aerozoli
};

struct Weather {
  double temp = kNoValue;  // teraz na dworze
  std::string icon;        // nazwa ikony z core.js
  std::vector<NightPoint> night;  // rosnąco według czasu
};

struct VoyagerFix {
  int64_t timeMs = kNoTime;
  double km = kNoValue;  // odległość od Ziemi w chwili timeMs
  double kmPerSecond = 0;
};

struct Warning {
  bool failure = false;  // true = "awaria" (czerwona), false = dane stare (żółta)
  std::string text;
  std::string code;  // np. "10Y_PL", "STOPA_US", "PASEK_SPX"
};

struct BoardData {
  bool loaded = false;
  bool mock = false;  // dane przykładowe nie starzeją się
  int64_t generatedMs = kNoTime;
  std::vector<CountryData> countries;
  std::vector<TickerItem> ticker;
  std::vector<PhaseSpan> gpwPhases;
  Weather weather;
  Sgp4 iss;  // valid() == false, gdy brak orbity
  VoyagerFix voyager;
  std::vector<Warning> warnings;

  // nullptr, gdy kraju nie ma w danych.
  const CountryData* country(std::string_view code) const;
};

enum class ParseStatus : uint8_t {
  kOk = 0,
  kBadJson = 1,  // plik uszkodzony albo ucięty
  kNotData = 2,  // poprawny JSON, ale nie dane.json w wersji 2
};

// Przy błędzie `out` zostaje bez zmian (tablica trzyma ostatnie dobre dane).
ParseStatus parseBoardData(std::string_view json, BoardData& out);

// Czas "RRRR-MM-DDTGG:MM:SSZ" (opcjonalnie z ułamkiem sekundy). false dla innego zapisu.
bool parseUtc(std::string_view text, int64_t& outMs);

// Po ilu godzinach bez świeżego pliku w dzień roboczy dane uznajemy za stare.
constexpr int kStaleAfterHours = 3;

// Ostrzeżenia obowiązujące w chwili nowMs: z pliku i z jego wieku. Najpierw awarie.
std::vector<Warning> activeWarnings(const BoardData& data, int64_t nowMs);

// Rentowność starsza o więcej dni jest opóźniona: 3 dni to weekend i jedno święto.
constexpr int kFreshYieldMaxAgeDays = 3;

// Czy data rentowności jest starsza niż kFreshYieldMaxAgeDays, licząc dni kalendarzowe w Warszawie.
// Dane przykładowe nie starzeją się: liczone są względem chwili ich wygenerowania. Bez daty: false.
bool yieldIsOutdated(const BoardData& data, const CountryData& country, int64_t nowMs);

// Kraj z bieżącą, dzienną rentownością (częściej pokazywany w rotacji).
bool yieldIsFresh(const BoardData& data, const CountryData* country, int64_t nowMs);

// Czy któreś ostrzeżenie o awarii dotyczy wartości o kodzie prefix + name.
bool hasFailure(const BoardData& data, std::string_view prefix, std::string_view name);

}  // namespace tablica
