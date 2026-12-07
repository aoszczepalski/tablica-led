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
  int64_t yieldNewMs = kNoTime;  // kiedy ta wartość dotarła do pliku (UTC), kNoTime: nieznane
  int64_t yieldGreyFromMs = kNoTime;    // od tej chwili wartość jest o jedną sesję w tyle (szara), kNoTime: nieznane
  int64_t yieldYellowFromMs = kNoTime;  // od tej chwili o dwie sesje i więcej (żółta z datą)
  bool noBenchmark = false;  // kraj bez dziennego benchmarku 10Y: wartość jest miesięczna
  bool hasCalendar = false;  // czy plik zawiera sesje tej giełdy
  std::vector<Interval> sessions;
};

struct TickerItem {
  std::string name;
  double value = kNoValue;
  double changePct = kNoValue;  // zmiana dzienna (D) w procentach
  double changePct1m = kNoValue;  // od zamknięcia sprzed miesiąca kalendarzowego (M)
  double changePct1w = kNoValue;  // od zamknięcia sprzed 7 dni kalendarzowych (W)
  double ath = kNoValue;        // najwyższe zamknięcie w historii
  double fromAthPct = kNoValue;
  int decimals = -1;  // -1 = według nazwy
  DataDate date;      // dzień notowania
  bool delayed = false;  // rynek ma już nowszą sesję: tablica pokazuje datę
  int64_t greyFromMs = kNoTime;  // od tej chwili cena jest o jedną sesję w tyle (szara), kNoTime: reguła dnia notowania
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
  double precipitation = 0;                // opad w tej godzinie, mm
  int code = -1;                           // kod pogody WMO, -1 = brak
};

struct Weather {
  double temp = kNoValue;  // teraz na dworze
  std::string icon;        // nazwa ikony z core.js
  // Teraz: zachmurzenie w trzech warstwach (%), opad (mm) i kod pogody; dla ekranu świątecznego.
  double low = kNoValue, mid = kNoValue, high = kNoValue, precipitation = kNoValue;
  std::vector<NightPoint> night;  // rosnąco według czasu
  int64_t observedMs = kNoTime;   // chwila wygenerowania pliku, z którego pochodzi "teraz" (kNoTime: brak temperatury)
};

// Jak długo (od chwili pliku, z którego pochodzi) tablica zatrzymuje pogodę "teraz", gdy kolejny plik jej nie zawiera.
// Źródło pogody (Open-Meteo) potrafi milczeć kilka godzin; kafel pogody znikający przy każdym takim braku był gorszy niż
// temperatura sprzed kilku godzin. Dłużej niż to: brak temperatury (nie pokazujemy przeterminowanej).
constexpr int64_t kWeatherCarryMaxMs = 6 * 60 * 60 * 1000;

// Przenosi z `previous` do `fresh` to, czego nowy plik nie ma: pogodę "teraz" (gdy nie starsza niż kWeatherCarryMaxMs
// względem chwili nowego pliku `freshGeneratedMs`) i prognozę nocy (gdy pusta; punkty mają własne czasy, więc ekran
// sam je odrzuci, gdy się zestarzeją). true: coś przeniesiono.
bool carryOverWeather(const Weather& previous, int64_t freshGeneratedMs, Weather& fresh);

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

// Pozycja w kwarantannie automatu: wartość odrzucona jako podejrzany skok (docs/03_dane.md). Tylko do Diagnostyki pilota,
// żaden ekran tablicy tego nie rysuje.
struct QuarantineItem {
  std::string name;  // np. "STOPA TR", "10Y PL", "SPX"
  double value = kNoValue;  // odrzucona wartość
  int64_t sinceMs = kNoTime;  // od kiedy odrzucana (UTC)
};

// Ostrzeżenie kontroli serii z automatu (pole "kontrola_serii"): pozycja, powód (ZAMROZONA albo COFNIETA) i data
// (ostatnia prawdziwa zmiana albo odrzucona starsza data). Tylko do Diagnostyki pilota; to, że wartość jest stara,
// tablica pokazuje zwykłą regułą świeżości (szara_od_utc, zolta_od_utc, opozniony), więc ekrany tego nie rysują.
struct SeriesNote {
  std::string name;    // np. "SPX", "10Y PL"
  std::string reason;  // "ZAMROZONA" albo "COFNIETA"
  std::string date;    // RRRR-MM-DD
};

struct BoardData {
  bool loaded = false;
  bool mock = false;  // dane przykładowe nie starzeją się
  // Ostatnie pobranie zostało odrzucone (brak tokenu, token wygasł albo nie ma dostępu). Ustawia to
  // tablica albo symulator po nieudanym pobraniu; dane zostają, a następny wczytany plik to kasuje.
  bool accessDenied = false;
  int64_t generatedMs = kNoTime;
  std::vector<CountryData> countries;
  std::vector<TickerItem> ticker;
  std::vector<PhaseSpan> gpwPhases;
  Weather weather;
  Sgp4 iss;  // valid() == false, gdy brak orbity
  // Heat mapy (osobny plik heatmapy.json, core/heat_data.h): nie należy do BoardData, ustawia go tablica albo symulator
  // i nie znika przy wczytaniu nowego dane.json.
  const struct HeatBoards* heat = nullptr;
  // WIG20 i MAG 7 (osobny plik spolki.json, core/spolki_data.h): tak samo jak heat, ustawia go tablica albo symulator.
  const struct SpolkiData* spolki = nullptr;
  // Kalendarz (osobny plik kalendarz.json, core/calendar_data.h): jak heat, ustawia go tablica albo symulator.
  const struct CalendarData* calendar = nullptr;
  // Rysunek z telefonu (ekran kDrawing, core/drawing.h): 8192 diody RGB w cudzej pamięci (PSRAM), ustawia tablica albo symulator;
  // nullptr: nie ma płótna (ekran czarny).
  const struct Rgb* drawingPixels = nullptr;
  // Wywołane alarmy cen do narysowania (core/alarms); ustawia pętla rysowania, nullptr: brak.
  const struct AlarmBanners* alarms = nullptr;
  VoyagerFix voyager;
  std::vector<Warning> warnings;
  std::vector<QuarantineItem> quarantine;  // pole "kwarantanna" (do 8 pozycji)
  std::vector<SeriesNote> seriesNotes;     // pole "kontrola_serii" (do 8 pozycji)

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

// Czy któreś ostrzeżenie o awarii dotyczy wartości o kodzie prefix + name.
bool hasFailure(const BoardData& data, std::string_view prefix, std::string_view name);

}  // namespace tablica
