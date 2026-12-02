#pragma once
// Model ruchu lotniczego ekranu F8 (docs/F8_warszawa.md, punkt 5; wzorzec: funkcja zNagrania()
// w makiecie). Wejście: kolejne odczyty z czasem odbioru i trasy. Wyjście: samoloty do narysowania
// i napisy na zadaną chwilę. Czas wchodzi parametrem. Ten sam kod na tablicy i w symulatorze.
#include <cstdint>

namespace tablica {

constexpr int kF8MaxAircraft = 64;
constexpr int kF8History = 4;     // tyle ostatnich odczytów pamięta model
constexpr int kF8MaxLabels = 2;
constexpr int kF8IdSize = 8;      // adres Mode-S jako tekst (z ewentualnym "~")
constexpr int kF8CallSize = 9;    // znak wywoławczy
constexpr int kF8CitySize = 15;   // nazwa miasta, najwyżej 14 znaków
// Tyle bez udanego odczytu i na ekranie pojawia się szara kropka (samoloty już wtedy zgasły).
constexpr int64_t kF8NoDataMs = 30000;
// Po nowym odczycie samolot przesuwa sie z miejsca, w ktorym byl (wg poprzedniego odczytu), do nowej
// pozycji przez tyle sekund, zamiast skakac o 1-2 diody (propozycja ze specyfikacji, przyjeta 2.12.2026).
constexpr double kF8SmoothSeconds = 1.5;

// Jeden samolot z jednego odczytu. Brakująca liczba to NaN.
struct F8Aircraft {
  char id[kF8IdSize] = {};
  char callsign[kF8CallSize] = {};  // bez spacji na końcu, bywa pusty
  bool vehicle = false;             // pojazd lotniskowy albo przeszkoda
  bool ground = false;              // alt_baro == "ground"
  double latitude = 0, longitude = 0;
  double altitude = 0;      // stopy, na ziemi -1
  double speed = 0;         // węzły
  double track = 0;         // stopnie
  double verticalRate = 0;  // stopy na minutę
  double positionAge = 0;   // sekundy w chwili odbioru
};

struct F8Snapshot {
  int64_t receivedMs = 0;
  int count = 0;
  F8Aircraft aircraft[kF8MaxAircraft];
};

// Trasa z bazy: kody lotnisk i nazwy do pokazania (patrz f8CityName). Puste = nieznane.
struct F8Route {
  char origin[5] = {};
  char destination[5] = {};
  char originCity[kF8CitySize] = {};
  char destinationCity[kF8CitySize] = {};
};
// Szuka trasy znaku w pamięci podręcznej; false = nie ma.
using F8RouteLookup = bool (*)(const void* context, const char* callsign, F8Route& out);

// Nazwa miasta: polska ze słownika, a dla kodu spoza słownika nazwa z bazy wielkimi literami,
// bez znaków diakrytycznych, najwyżej 14 znaków. out ma kF8CitySize bajtów.
void f8CityName(const char* icao, const char* municipality, char* out);

enum class F8Kind : uint8_t { kTaxi, kDeparture, kArrival, kOverflight };
const char* f8KindName(F8Kind kind);  // "kolowanie", "odlot", "przylot", "przelot"

struct F8Plane {
  double x = 0, y = 0;  // diody (ułamkowe), po przesunięciu do bieżącej chwili
  F8Kind kind = F8Kind::kOverflight;
  double strength = 1;  // 1 pełny, mniej gdy pozycja się starzeje
  int trailCount = 0;
  double trailX[3] = {}, trailY[3] = {};  // poprzednie odczyty, od najnowszego
  bool labelled = false;                  // ma teraz napis (pulsująca obwódka)
  char name[kF8CallSize] = {};            // znak albo adres wielkimi literami
  bool wantsRoute = false;                // może dostać napis: warto zapytać o trasę
};

struct F8Label {
  bool departure = false;
  char callsign[kF8CallSize] = {};
  char city[kF8CitySize] = {};  // pusta: bez potwierdzonego miasta
  double age = 0;               // sekundy od zapalenia
};
// Jasność napisu 0-1: mignięcie na początku, wygasanie między 10 a 12 sekundą.
double f8LabelBrightness(double age);

struct F8View {
  int count = 0;
  F8Plane planes[kF8MaxAircraft];
  int labelCount = 0;
  F8Label labels[kF8MaxLabels];
  int64_t lastDataMs = -1;  // chwila ostatniego udanego odczytu, -1: jeszcze żadnego
};

// Pamięć modelu: ostatnie odczyty i znacznik "wystartował z Okęcia" (ok. 20 KB).
struct F8Traffic {
  F8Snapshot history[kF8History];
  int size = 0, newest = -1;
  struct Flag {
    char id[kF8IdSize];
    uint32_t seen;
  };
  static constexpr int kFlags = 128;
  Flag departed[kFlags] = {};
  uint32_t readings = 0;
};

void f8Clear(F8Traffic& traffic);
void f8Add(F8Traffic& traffic, const F8Snapshot& snapshot);
void f8Evaluate(const F8Traffic& traffic, int64_t nowMs, F8RouteLookup routes, const void* context, F8View& out);

}  // namespace tablica
