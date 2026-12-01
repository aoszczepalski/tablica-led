#pragma once
// Wczytywanie danych ekranu F8: odpowiedzi adsb.fi (v3) i airplanes.live, odpowiedzi adsbdb,
// nagrania z tests/f8 i mock tras. Odtwarzanie nagrań (symulator i testy).
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "data_model.h"
#include "f8_traffic.h"
#include "screens/f8_screen.h"

namespace tablica {

// Odpowiedź {"ac":[...]} z /api/v3/lat/.../dist/... (albo airplanes.live /v2/point/...).
// Gdy samolotów jest więcej niż 64, zostają najbliższe (pole "dst"). false: to nie ta odpowiedź.
bool parseF8Reply(std::string_view text, int64_t receivedMs, F8Snapshot& out);

// Odpowiedź adsbdb /v0/callsign/ZNAK. false: brak trasy w odpowiedzi.
bool parseF8RouteReply(std::string_view text, F8Route& out);

struct F8Recording {
  int64_t startMs = 0;
  int64_t stepMs = 10000;
  std::vector<std::vector<F8Aircraft>> readings;
  std::vector<bool> missed;  // true: odczyt się nie udał (null w pliku), to nie to samo co pusty
  int64_t lengthMs() const { return static_cast<int64_t>(readings.size()) * stepMs; }
};
bool parseF8Recording(std::string_view text, F8Recording& out);

// Trasy z pliku z mockiem ({"trasy": {...}, "miasta": {...}}).
struct F8RouteList {
  struct Entry {
    std::string callsign;
    F8Route route;
  };
  std::vector<Entry> entries;
  static bool lookup(const void* list, const char* callsign, F8Route& out);  // F8RouteLookup
};
bool parseF8Routes(std::string_view text, F8RouteList& out);

// Odtwarzanie nagrania w pętli: atMs liczone od pierwszego odczytu.
class F8Playback {
 public:
  void start(const F8Recording* recording);
  // Samoloty i napisy w chwili atMs (po zawinięciu pętli) i godzina nagrania w clockMs.
  void view(int64_t atMs, const F8RouteList& routes, F8View& out, int64_t& clockMs);

 private:
  const F8Recording* recording_ = nullptr;
  F8Traffic traffic_;
  F8Snapshot snapshot_;
  int fed_ = -1;
};

// Klatka F8 z nagrania: samoloty, pora dnia i zegar według chwili nagrania, pogoda z danych.
// atMs: czas od początku odtwarzania (pętla).
void drawF8Recording(Canvas& frame, int64_t atMs, const BoardData& data, const F8Home& home, F8Playback& playback,
                     const F8RouteList& routes, F8Layers& layers);

}  // namespace tablica
