#include "spolki_data.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#include "json_reader.h"

namespace tablica {

namespace {

void readTime(JsonReader& r, int64_t& out) {
  std::string text;
  int64_t ms = 0;
  if (r.string(text) && parseUtc(text, ms)) out = ms;
}

// Liczba albo null (zostaje NaN); wartość nieskończona lub absurdalna też jest brakiem.
void readValue(JsonReader& r, double& out) {
  double v = 0;
  if (r.number(v) && std::isfinite(v) && std::fabs(v) < 1e9) out = v;
}

void readChanges(JsonReader& r, double (&out)[4]) {
  r.object([&](std::string_view key) {
    if (key == "Y") readValue(r, out[kChangeY]);
    else if (key == "M") readValue(r, out[kChangeM]);
    else if (key == "W") readValue(r, out[kChangeW]);
    else if (key == "D") readValue(r, out[kChangeD]);
  });
}

void readPosition(JsonReader& r, SpolkiBoard& board, bool mag7) {
  SpolkaPosition p;
  std::string label;
  r.object([&](std::string_view key) {
    if (key == "t") r.string(label);
    else if (key == (mag7 ? "kap_bln" : "waga")) readValue(r, p.weight);
    else if (key == "kurs") readValue(r, p.price);
    else if (key == "kurs_utc") readTime(r, p.quoteMs);
    else if (key == "szara_od_utc") readTime(r, p.greyFromMs);
    else if (key == "zolta_od_utc") readTime(r, p.yellowFromMs);
    else if (key == "zm") readChanges(r, p.change);
    else if (key == "ath") readValue(r, p.fromAth);
    else if (key == "dyw") r.boolean(p.dividend);
    else if (key == "zam") r.boolean(p.frozen);
  });
  if (label.empty()) return;
  std::strncpy(p.label, label.c_str(), kSpolkiLabelMax);
  if (p.price <= 0) p.price = kNoValue;
  board.items.push_back(p);
}

void readBoard(JsonReader& r, SpolkiBoard& board, bool mag7) {
  r.object([&](std::string_view key) {
    if (key == "zm") readChanges(r, board.tracker);
    else if (key == "kap_bln" && mag7) readValue(r, board.capBln);
    else if (key == (mag7 ? "akcje" : "spolki")) r.array([&]() { readPosition(r, board, mag7); });
  });
  // Brak wagi zostaje na końcu listy (NaN nie porównuje się, więc zamieniamy go na najmniejszą).
  const auto weight = [](const SpolkaPosition& p) { return std::isnan(p.weight) ? -1e18 : p.weight; };
  std::stable_sort(board.items.begin(), board.items.end(),
                   [&](const SpolkaPosition& a, const SpolkaPosition& b) { return weight(a) > weight(b); });
  const std::size_t max = mag7 ? kMag7Max : kWig20Max;
  if (board.items.size() > max) board.items.resize(max);
}

}  // namespace

ParseStatus parseSpolki(std::string_view json, SpolkiData& out) {
  SpolkiData data;
  JsonReader r(json);
  double version = 0;
  const bool isObject = r.object([&](std::string_view key) {
    if (key == "wersja") r.number(version);
    else if (key == "mock") r.boolean(data.mock);
    else if (key == "zrodlo") r.string(data.source);
    else if (key == "wygenerowano_utc") readTime(r, data.generatedMs);
    else if (key == "wig20") readBoard(r, data.wig20, false);
    else if (key == "m7") readBoard(r, data.mag7, true);
  });
  if (!r.ok() || !r.atEnd()) return ParseStatus::kBadJson;
  if (!isObject || version != 1 || (data.wig20.items.empty() && data.mag7.items.empty())) return ParseStatus::kNotData;
  out = std::move(data);
  return ParseStatus::kOk;
}

int spolkiFreshness(const SpolkaPosition& item, int64_t nowMs) {
  if (item.yellowFromMs != kNoTime && nowMs >= item.yellowFromMs) return 2;
  if (item.greyFromMs != kNoTime && nowMs >= item.greyFromMs) return 1;
  return 0;
}

std::vector<std::string> spolkiDiagnostics(const SpolkiData& data) {
  std::vector<std::string> out;
  const auto scan = [&](const SpolkiBoard& board, const char* name) {
    for (const SpolkaPosition& p : board.items) {
      bool any = !std::isnan(p.price) || !std::isnan(p.fromAth);
      for (double c : p.change) any = any || !std::isnan(c);
      if (p.frozen) out.push_back(std::string(name) + " " + p.label + ": seria zamrozona (wolumen 0), B/D");
      else if (!any) out.push_back(std::string(name) + " " + p.label + ": brak danych, B/D");
    }
  };
  scan(data.wig20, "WIG20");
  scan(data.mag7, "MAG7");
  return out;
}

}  // namespace tablica
