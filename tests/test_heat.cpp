// Heat mapy: czytanie heatmapy.json, skala kolorów i ekran (docs/13_heat_mapy.md).
// Przy okazji zapisuje klatki z mock/heatmapy.json do build/heat_N.ppm (tools/podglad/ppm_na_png.py robi z nich obraz z diodami).
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "framebuffer.h"
#include "render.h"
#include "screens/heat_screen.h"
#include "testing.h"

using namespace tablica;

namespace {

const char* const kSmall =
    "{\"wersja\":1,\"wygenerowano_utc\":\"2026-12-05T09:00:00Z\",\"plansze\":[{\"nazwa\":\"TEST\",\"dom\":\"M7 32%\","
    "\"kursy_utc\":\"2026-12-04T21:00:00Z\",\"szara_od_utc\":\"2026-12-07T14:55:00Z\","
    "\"k\":[[0,14,60,50,25,\"AAPL\"],[60,14,51,25,-40,\"MSFT\"],[60,39,51,25,0,\"NVDA\"],[0,0,200,5,1,\"ZLY\"]]}]}";

bool same(Rgb a, uint32_t hex) { return a == rgb(hex); }

}  // namespace

TEST(heat_czyta_plansze_i_pomija_zle_kafelki) {
  HeatBoards boards;
  CHECK(parseHeatBoards(kSmall, boards) == ParseStatus::kOk);
  CHECK(boards.boards.size() == 1);
  const HeatBoard& b = boards.boards[0];
  CHECK(b.name == "TEST" && b.dominance == "M7 32%");
  CHECK(b.tiles.size() == 3);  // czwarty wychodzi poza ekran
  CHECK(b.tiles[1].change10 == -40 && std::string(b.tiles[1].alias) == "MSFT");
  CHECK(b.quotesMs == utcMsFromCivil(2026, 12, 4, 21, 0) && b.greyFromMs == utcMsFromCivil(2026, 12, 7, 14, 55));
  HeatBoards unchanged = boards;
  CHECK(parseHeatBoards("{\"wersja\":2,\"plansze\":[]}", unchanged) == ParseStatus::kNotData);
  CHECK(unchanged.boards.size() == 1);
  CHECK(parseHeatBoards("{\"wersja\":1,", unchanged) == ParseStatus::kBadJson);
}

TEST(heat_skala_kolorow_symetryczna_bez_szarosci) {
  CHECK(same(heatColor(0.0), 0x3c3048));
  CHECK(same(heatColor(0.3), 0x34465e) && same(heatColor(-0.3), 0x763e3e));
  CHECK(same(heatColor(0.05), 0x34465e) && same(heatColor(-0.05), 0x763e3e));  // do 0,3% jeden przygaszony kolor
  CHECK(same(heatColor(1.5), 0x5aa0f0) && same(heatColor(-1.5), 0xe07878));
  CHECK(same(heatColor(4.0), 0x2060d8) && same(heatColor(-4.0), 0xe02020));
  CHECK(same(heatColor(10.0), 0x10287a) && same(heatColor(-10.0), 0x6a0c0c));
  CHECK(same(heatColor(35.0), 0x10287a) && same(heatColor(-35.0), 0x6a0c0c));
  CHECK(!(heatColor(0.0) == heatColor(0.1)) && !(heatColor(0.0) == heatColor(-0.1)));
  // Etykieta czarna na pastelach, biała na ciemnych.
  CHECK(heatDarkText(heatColor(1.5)) && heatDarkText(heatColor(-1.5)));
  CHECK(!heatDarkText(heatColor(10.0)) && !heatDarkText(heatColor(-10.0)) && !heatDarkText(heatColor(0.0)));
  // Każda kolejna dioda skali ma inny kolor w 6 bitach na kanał przynajmniej co kilka wierszy: skala nie ma płaskich odcinków.
  int flat = 0;
  for (int i = 1; i < 50; ++i) {
    const Rgb a = heatColor(10.0 - 20.0 * (i - 1) / 49.0), c = heatColor(10.0 - 20.0 * i / 49.0);
    if ((a.r >> 2) == (c.r >> 2) && (a.g >> 2) == (c.g >> 2) && (a.b >> 2) == (c.b >> 2)) ++flat;
  }
  CHECK(flat < 12);
}

TEST(heat_ekran_rysuje_naglowek_kafelki_i_skale) {
  HeatBoards boards;
  CHECK(parseHeatBoards(kSmall, boards) == ParseStatus::kOk);
  BoardData data;
  data.heat = &boards;
  Settings settings;
  FrameBuffer frame;
  const int64_t now = fromWarsaw(2026, 12, 5, 9, 30);
  drawHeatScreen(frame, now, 0, data, settings);
  // Czarna linia 1 diody po prawej i na dole kafelka, kolor kafelka w środku, skala po prawej.
  CHECK(frame.get(59, 20) == color::kBlack && frame.get(5, 63) == color::kBlack);
  CHECK(frame.get(2, 16) == heatColor(2.5));
  CHECK(frame.get(61, 15) == heatColor(-4.0) && frame.get(61, 40) == heatColor(0.0));
  CHECK(frame.get(125, 14) == heatColor(10.0) && frame.get(125, 63) == heatColor(-10.0));
  // Przed szarą chwilą napis kursów biały, po niej ciepły szary.
  bool white = false, warm = false;
  for (int x = 0; x < 100; ++x) white = white || frame.get(x, 9) == color::kWhite || frame.get(x, 10) == color::kWhite;
  CHECK(white);
  drawHeatScreen(frame, fromWarsaw(2026, 12, 7, 16, 0), 0, data, settings);
  for (int x = 0; x < 100; ++x) warm = warm || frame.get(x, 9) == color::kWarmGray || frame.get(x, 10) == color::kWarmGray;
  CHECK(warm);
  // Bez danych: komunikat, nie awaria.
  BoardData empty;
  drawHeatScreen(frame, now, 0, empty, settings);
  CHECK(heatBoardIndex(nullptr, settings, 0) == -1);
}

TEST(heat_rotacja_i_wybor_planszy) {
  HeatBoards boards;
  boards.boards.resize(4);
  Settings s;
  CHECK(heatBoardIndex(&boards, s, 0) == 0 && heatBoardIndex(&boards, s, kHeatBoardMs) == 1);
  CHECK(heatBoardIndex(&boards, s, 4 * kHeatBoardMs) == 0 && heatBoardIndex(&boards, s, 3 * kHeatBoardMs + 5) == 3);
  s.heatBoard = 2;
  CHECK(heatBoardIndex(&boards, s, 0) == 2 && heatBoardIndex(&boards, s, 99 * kHeatBoardMs) == 2);
}

TEST(heat_zapisuje_klatki_z_pliku_podgladu) {
  std::ifstream in("mock/heatmapy.json", std::ios::binary);
  if (!in) return;  // plik podglądu jest opcjonalny
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  HeatBoards boards;
  CHECK(parseHeatBoards(text, boards) == ParseStatus::kOk);
  CHECK(boards.boards.size() == 4);
  BoardData data;
  data.heat = &boards;
  Settings settings;
  FrameBuffer frame;
  for (int i = 0; i < static_cast<int>(boards.boards.size()); ++i) {
    settings.heatBoard = i;
    renderScreen(frame, Screen::kHeat, fromWarsaw(2026, 12, 5, 9, 41) + 7000, 0, data, settings);
    const std::string path = "build/heat_" + std::to_string(i) + ".ppm";
    if (FILE* out = std::fopen(path.c_str(), "wb")) {
      std::fprintf(out, "P6\n128 64\n255\n");
      std::fwrite(frame.data(), 1, 128 * 64 * 3, out);
      std::fclose(out);
    }
  }
}

// Plik z automatu (pipeline/heatmapy.py) na zmyslonych danych: format zgodny z czytnikiem rdzenia, wszystkie kafelki zachowane
// (parseHeatBoards pomija zle), puste skroty na kafelkach bez napisu nie psuja rysunku.
TEST(heat_czyta_przyklad_z_automatu_i_rysuje_kazda_plansze) {
  std::ifstream in("pipeline/testy/heatmapy/przyklad_zmyslony.json", std::ios::binary);
  CHECK(in.good());
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  HeatBoards boards;
  CHECK(parseHeatBoards(text, boards) == ParseStatus::kOk);
  CHECK(boards.boards.size() == 4);
  CHECK(boards.boards[0].name == "S&P500" && boards.boards[3].name == "KRYPTO");
  CHECK(boards.boards[0].tiles.size() == 60 && boards.boards[1].tiles.size() == 30);
  CHECK(boards.boards[0].quotesMs != kNoTime && boards.boards[0].greyFromMs > boards.boards[0].quotesMs);
  BoardData data;
  data.heat = &boards;
  Settings settings;
  FrameBuffer frame;
  for (int i = 0; i < 4; ++i) {
    settings.heatBoard = i;
    renderScreen(frame, Screen::kHeat, fromWarsaw(2026, 12, 4, 23, 41), 0, data, settings);
    CHECK(!(frame.get(1, 15) == color::kBlack));  // pierwszy kafelek pokrywa lewy gorny rog mapy
  }
}

namespace {
bool rowHas(const FrameBuffer& frame, int y, Rgb c) {
  for (int x = 0; x < 100; ++x) {
    if (frame.get(x, y) == c) return true;
  }
  return false;
}
}  // namespace

TEST(heat_zolta_od_utc_napis_kursow_bialy_szary_zolty) {
  HeatBoards boards;
  const char* text =
      "{\"wersja\":1,\"plansze\":[{\"nazwa\":\"KRYPTO\",\"kursy_utc\":\"2026-12-05T10:00:00Z\","
      "\"szara_od_utc\":\"2026-12-05T12:00:00Z\",\"zolta_od_utc\":\"2026-12-06T10:00:00Z\",\"k\":[[0,14,60,50,25,\"BTC\"]]}]}";
  CHECK(parseHeatBoards(text, boards) == ParseStatus::kOk);
  CHECK(boards.boards[0].yellowFromMs == utcMsFromCivil(2026, 12, 6, 10, 0));
  BoardData data;
  data.heat = &boards;
  Settings settings;
  FrameBuffer frame;
  const auto line = [&](int64_t now, Rgb c) {
    drawHeatScreen(frame, now, 0, data, settings);
    return rowHas(frame, 9, c) || rowHas(frame, 10, c);
  };
  CHECK(line(utcMsFromCivil(2026, 12, 5, 11, 59), color::kWhite));
  CHECK(line(utcMsFromCivil(2026, 12, 5, 12, 0), color::kWarmGray));
  CHECK(line(utcMsFromCivil(2026, 12, 6, 9, 59), color::kWarmGray));
  CHECK(line(utcMsFromCivil(2026, 12, 6, 10, 0), color::kYellow));
  CHECK(!line(utcMsFromCivil(2026, 12, 6, 10, 0), color::kWarmGray));
}

TEST(heat_plansza_z_pustymi_skrotami_nie_rysuje_zadnych_napisow) {
  // STOXX 600 bez podpisow (decyzja wlasciciela 6.12.2026): puste skroty, duze kafelki, w polu kafelka tylko jego kolor.
  HeatBoards boards;
  const char* text =
      "{\"wersja\":1,\"plansze\":[{\"nazwa\":\"STOXX600\",\"k\":[[0,14,60,50,25,\"\"],[60,14,51,25,-40,\"\"],[60,39,51,25,0,\"\"]]}]}";
  CHECK(parseHeatBoards(text, boards) == ParseStatus::kOk);
  BoardData data;
  data.heat = &boards;
  Settings settings;
  FrameBuffer frame;
  drawHeatScreen(frame, fromWarsaw(2026, 12, 5, 9, 30), 0, data, settings);
  for (const HeatTile& t : boards.boards[0].tiles) {
    const Rgb c = heatColor(t.change10 / 10.0);
    for (int y = t.y; y < t.y + t.h - 1; ++y) {
      for (int x = t.x; x < t.x + t.w - 1; ++x) CHECK(frame.get(x, y) == c);
    }
  }
}

TEST(heat_wektory_maja_dokladna_rezerwacje) {
  // Przyklad z automatu: bez podwajania pojemnosci (na tablicy to PSRAM; tests/test_wytrzymalosc.cpp mierzy bajty).
  std::ifstream in("pipeline/testy/heatmapy/przyklad_zmyslony.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  HeatBoards boards;
  CHECK(parseHeatBoards(text, boards) == ParseStatus::kOk);
  CHECK(boards.boards.capacity() == boards.boards.size());
  for (const HeatBoard& b : boards.boards) CHECK(b.tiles.capacity() == b.tiles.size());
}
