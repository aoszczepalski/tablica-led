#include "heat_data.h"

#include <cstring>

#include "json_reader.h"

namespace tablica {

namespace {

void readTimeField(JsonReader& r, int64_t& out) {
  std::string text;
  int64_t ms = 0;
  if (r.string(text) && parseUtc(text, ms)) out = ms;
}

// Kafelek: [x, y, w, h, zmiana_w_dziesiatych_procenta, "ALIAS"]. Zły albo poza ekranem: pomijany.
void readTile(JsonReader& r, HeatBoard& board) {
  double v[5] = {0, 0, 0, 0, 0};
  std::string alias;
  int n = 0;
  r.array([&]() {
    if (n < 5) {
      r.number(v[n]);
    } else if (n == 5) {
      r.string(alias);
    }
    ++n;
  });
  if (n < 6 || v[2] < 1 || v[3] < 1 || v[0] < 0 || v[1] < 0 || v[0] + v[2] > 128 || v[1] + v[3] > 64) return;
  HeatTile tile;
  tile.x = static_cast<int16_t>(v[0]);
  tile.y = static_cast<int16_t>(v[1]);
  tile.w = static_cast<int16_t>(v[2]);
  tile.h = static_cast<int16_t>(v[3]);
  tile.change10 = static_cast<int16_t>(v[4] < -32000 ? -32000 : v[4] > 32000 ? 32000 : v[4]);
  std::strncpy(tile.alias, alias.c_str(), kHeatAliasMax);
  board.tiles.push_back(tile);
}

void readBoard(JsonReader& r, HeatBoards& out) {
  HeatBoard board;
  r.object([&](std::string_view key) {
    if (key == "nazwa") r.string(board.name);
    else if (key == "dom") r.string(board.dominance);
    else if (key == "kursy_utc") readTimeField(r, board.quotesMs);
    else if (key == "szara_od_utc") readTimeField(r, board.greyFromMs);
    else if (key == "k") r.array([&]() { readTile(r, board); });
  });
  if (!board.name.empty() && !board.tiles.empty()) out.boards.push_back(std::move(board));
}

}  // namespace

ParseStatus parseHeatBoards(std::string_view json, HeatBoards& out) {
  HeatBoards data;
  JsonReader r(json);
  double version = 0;
  const bool isObject = r.object([&](std::string_view key) {
    if (key == "wersja") r.number(version);
    else if (key == "wygenerowano_utc") readTimeField(r, data.generatedMs);
    else if (key == "plansze") r.array([&]() { readBoard(r, data); });
  });
  if (!r.ok() || !r.atEnd()) return ParseStatus::kBadJson;
  if (!isObject || version != 1 || data.boards.empty()) return ParseStatus::kNotData;
  out = std::move(data);
  return ParseStatus::kOk;
}

}  // namespace tablica
