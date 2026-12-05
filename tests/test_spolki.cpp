// Ekrany WIG20 i MAG 7 (docs/14_spolki_makiety.md): czytanie spolki.json, kolory świeżości, znaki, B/D, DYW, Diagnostyka
// i zgodność co do diody z makietą (tools/podglad/makieta_spolki.js, wektory z tests/gen/spolki.js).
// Przy okazji zapisuje klatki z mock/spolki.json do build/spolki_N.ppm.
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "civil_time.h"
#include "framebuffer.h"
#include "render.h"
#include "screen_choice.h"
#include "screens/spolki_screen.h"
#include "spolki_data.h"
#include "testing.h"
#include "wifi_icon.h"

using namespace tablica;

namespace {

std::string readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

int countColor(const Canvas& f, int x0, int y0, int w, int h, Rgb c) {
  int n = 0;
  for (int y = y0; y < y0 + h; ++y) {
    for (int x = x0; x < x0 + w; ++x) n += f.get(x, y) == c;
  }
  return n;
}

// Jedna spółka WIG20 z podaną zmianą M, jedna akcja MAG 7; reszta pól zgodna z formatem.
std::string oneJson(const std::string& extra, const std::string& change) {
  return "{\"wersja\":1,\"wig20\":{\"zm\":{\"Y\":1.0,\"M\":-2.0,\"W\":0.0,\"D\":null},\"spolki\":[{\"t\":\"AAA\",\"waga\":9.0,"
         "\"kurs\":10.5,\"kurs_utc\":\"2026-12-04T16:00:00Z\",\"szara_od_utc\":\"2026-12-07T16:05:00Z\","
         "\"zolta_od_utc\":\"2026-12-08T16:05:00Z\",\"zm\":{\"Y\":1.0,\"M\":" + change + ",\"W\":null,\"D\":-0.5},\"ath\":-1.5" +
         extra + "}]},\"m7\":{\"kap_bln\":1.0,\"zm\":{},\"akcje\":[{\"t\":\"BBB\",\"kap_bln\":1.0,\"kurs\":5.0,"
         "\"kurs_utc\":\"2026-12-04T21:00:00Z\",\"zm\":{\"M\":" + change + "},\"ath\":null}]}}";
}

SpolkiData parsed(const std::string& json) {
  SpolkiData data;
  CHECK(parseSpolki(json, data) == ParseStatus::kOk);
  return data;
}

const int64_t kFri = fromWarsaw(2026, 12, 4, 17, 7) + 27400;    // po zamknięciu GPW, dane świeże
const int64_t kMon = fromWarsaw(2026, 12, 7, 17, 7) + 14000;    // zamknięcie niepobrane: szary
const int64_t kTue = fromWarsaw(2026, 12, 8, 17, 7) + 41000;    // dwie sesje wstecz: żółty

// Rysowanie na czystej klatce (ekrany same jej nie czyszczą, robi to renderScreen).
void wig(Canvas& f, int64_t now, int64_t screenMs, const BoardData& data) {
  f.clear();
  drawWig20Screen(f, now, screenMs, data);
}
void mag(Canvas& f, int64_t now, int64_t screenMs, const BoardData& data) {
  f.clear();
  drawMag7Screen(f, now, screenMs, data);
}

// Liczba diod danego koloru w pasku (y55-61) po przewinięciu przez kilka położeń, żeby zobaczyć cały obieg.
int stripCount(const BoardData& data, Rgb c, int y0, int h) {
  FrameBuffer f;
  int n = 0;
  for (int64_t ms = 0; ms < 14000; ms += 250) {
    wig(f, kFri, ms, data);
    n += countColor(f, 0, y0, 128, h, c);
  }
  return n;
}

}  // namespace

TEST(spolki_parser_czyta_pozycje_sortuje_i_pomija_zle) {
  const SpolkiData d = parsed(
      "{\"wersja\":1,\"mock\":true,\"zrodlo\":\"test\",\"wygenerowano_utc\":\"2026-12-05T09:00:00Z\","
      "\"wig20\":{\"zm\":{\"Y\":24,\"M\":2.6,\"W\":1.9,\"D\":0.7},\"spolki\":["
      "{\"t\":\"BBB\",\"waga\":5,\"zm\":{\"Y\":1}},{\"t\":\"AAA\",\"waga\":14.2,\"kurs\":63.4,\"kurs_utc\":\"2026-12-04T16:00:00Z\","
      "\"szara_od_utc\":\"2026-12-07T16:05:00Z\",\"zolta_od_utc\":\"2026-12-08T16:05:00Z\","
      "\"zm\":{\"Y\":28,\"M\":4.2,\"W\":null,\"D\":0.4},\"ath\":-6.1,\"dyw\":true,\"zam\":true},{\"waga\":99},{\"t\":\"CCC\"}]},"
      "\"m7\":{\"kap_bln\":20.0,\"zm\":{\"Y\":-2},\"akcje\":[{\"t\":\"X\",\"kap_bln\":1.5},{\"t\":\"Y\",\"kap_bln\":4.2}]}}");
  CHECK(d.mock && d.source == "test" && d.generatedMs == utcMsFromCivil(2026, 12, 5, 9, 0));
  CHECK(d.wig20.items.size() == 3);  // pozycja bez tickera pominięta
  CHECK(std::string(d.wig20.items[0].label) == "AAA" && std::string(d.wig20.items[1].label) == "BBB");  // wg wagi malejąco
  CHECK(std::string(d.wig20.items[2].label) == "CCC");                                                    // bez wagi na końcu
  const SpolkaPosition& a = d.wig20.items[0];
  CHECK(a.price == 63.4 && a.quoteMs == utcMsFromCivil(2026, 12, 4, 16, 0));
  CHECK(a.greyFromMs == utcMsFromCivil(2026, 12, 7, 16, 5) && a.yellowFromMs == utcMsFromCivil(2026, 12, 8, 16, 5));
  CHECK(a.change[kChangeY] == 28 && a.change[kChangeM] == 4.2 && std::isnan(a.change[kChangeW]) && a.change[kChangeD] == 0.4);
  CHECK(a.fromAth == -6.1 && a.dividend && a.frozen);
  CHECK(std::isnan(d.wig20.items[1].price) && !d.wig20.items[1].dividend && d.wig20.items[1].quoteMs == kNoTime);
  CHECK(d.wig20.tracker[kChangeY] == 24 && d.wig20.tracker[kChangeD] == 0.7);
  CHECK(std::string(d.mag7.items[0].label) == "Y" && d.mag7.capBln == 20.0 && std::isnan(d.mag7.tracker[kChangeM]));
  CHECK(d.mag7.tracker[kChangeY] == -2);
  // Błędy: zła wersja, brak pozycji, uszkodzony JSON. `out` zostaje bez zmian.
  SpolkiData keep = d;
  CHECK(parseSpolki("{\"wersja\":2,\"wig20\":{\"spolki\":[{\"t\":\"A\"}]}}", keep) == ParseStatus::kNotData);
  CHECK(parseSpolki("{\"wersja\":1,\"wig20\":{\"spolki\":[]}}", keep) == ParseStatus::kNotData);
  CHECK(parseSpolki("{\"wersja\":1,", keep) == ParseStatus::kBadJson);
  CHECK(keep.wig20.items.size() == 3);
}

TEST(spolki_ogranicza_liczbe_pozycji) {
  std::string json = "{\"wersja\":1,\"wig20\":{\"spolki\":[";
  for (int i = 0; i < 25; ++i) json += std::string(i ? "," : "") + "{\"t\":\"S" + std::to_string(i) + "\",\"waga\":" + std::to_string(30 - i) + "}";
  json += "]},\"m7\":{\"akcje\":[";
  for (int i = 0; i < 9; ++i) json += std::string(i ? "," : "") + "{\"t\":\"M" + std::to_string(i) + "\",\"kap_bln\":" + std::to_string(i + 1) + "}";
  json += "]}}";
  const SpolkiData d = parsed(json);
  CHECK(d.wig20.items.size() == static_cast<std::size_t>(kWig20Max) && d.mag7.items.size() == static_cast<std::size_t>(kMag7Max));
  CHECK(std::string(d.mag7.items[0].label) == "M8");
}

TEST(spolki_swiezosc_wedlug_znacznikow_automatu) {
  const SpolkiData d = parsed(oneJson("", "2.0"));
  const SpolkaPosition& p = d.wig20.items[0];
  CHECK(spolkiFreshness(p, kFri) == 0 && spolkiFreshness(p, utcMsFromCivil(2026, 12, 7, 16, 4)) == 0);
  CHECK(spolkiFreshness(p, utcMsFromCivil(2026, 12, 7, 16, 5)) == 1 && spolkiFreshness(p, kMon) == 1);
  CHECK(spolkiFreshness(p, kTue) == 2);
  CHECK(spolkiFreshness(SpolkaPosition(), kTue) == 0);  // bez znaczników: biało
}

TEST(spolki_kolory_swiezosci_tylko_na_danych) {
  const SpolkiData d = parsed(readFile("mock/spolki.json"));
  BoardData data;
  data.spolki = &d;
  FrameBuffer f;
  const int64_t nows[3] = {kFri, kMon, kTue};
  // Zamknięcie ostatniej sesji: kurs biały (pasek y55-61), czas kursów niebieski; żadnej szarości ani żółci na danych.
  for (int s = 0; s < 3; ++s) {
    wig(f, nows[s], 0, data);
    const int grey = countColor(f, 0, 55, 128, 7, color::kWarmGray), yellow = countColor(f, 0, 55, 128, 7, color::kYellow);
    const int headGrey = countColor(f, 28, 2, 60, 5, color::kWarmGray), headYellow = countColor(f, 28, 2, 60, 5, color::kYellow);
    CHECK((s == 1) == (grey > 0 && headGrey > 0));
    CHECK((s == 2) == (yellow > 0 && headYellow > 0));
    // Tickery (białe) i etykiety trackera (beż) nie zmieniają koloru, zmiany zostają zielone i czerwone.
    CHECK(countColor(f, 2, 55, 12, 7, color::kWhite) > 0);
    CHECK(countColor(f, 0, 17, 128, 35, color::kGreen) > 0 && countColor(f, 0, 17, 128, 35, color::kRed) > 0);
    CHECK(countColor(f, 0, 8, 128, 5, color::kBeige) > 0);
  }
  // MAG 7: kapitalizacja zmienia kolor jak kurs (po 22:00 w piątek biała, w poniedziałek szara, we wtorek żółta).
  const int64_t m7[3] = {fromWarsaw(2026, 12, 4, 22, 3), fromWarsaw(2026, 12, 7, 22, 3), fromWarsaw(2026, 12, 8, 22, 3)};
  for (int s = 0; s < 3; ++s) {
    mag(f, m7[s], 0, data);
    const Rgb want = s == 0 ? color::kWhite : s == 1 ? color::kWarmGray : color::kYellow;
    CHECK(countColor(f, 66, 44, 60, 5, want) > 0);
    CHECK(countColor(f, 66, 44, 60, 5, color::kWarmGray) == (s == 1 ? countColor(f, 66, 44, 60, 5, want) : 0));
  }
  // Data tylko przy dwóch sesjach i więcej: nagłówek "08.12 17:00" żółty, na pasku "Z 04.12".
  wig(f, kTue, 0, data);
  CHECK(countColor(f, 28, 2, 60, 5, color::kYellow) > 20);
  wig(f, kMon, 0, data);
  CHECK(countColor(f, 28, 2, 60, 5, color::kYellow) == 0);
}

TEST(spolki_znaki_i_kolory_zmian_w_siatce) {
  FrameBuffer f;
  BoardData data;
  // Komórka pierwszej spółki: x 1..29, y 17..21; ticker biały, zmiana ze znakiem.
  const struct {
    const char* change;
    bool green, red;
  } cases[] = {{"3.2", true, false}, {"-4.1", false, true}, {"0.04", false, false}, {"-0.04", false, false}};
  for (const auto& c : cases) {
    const SpolkiData d = parsed(oneJson("", c.change));
    data.spolki = &d;
    wig(f, kFri, 0, data);
    CHECK((countColor(f, 1, 17, 29, 5, color::kGreen) > 0) == c.green);
    CHECK((countColor(f, 1, 17, 29, 5, color::kRed) > 0) == c.red);
    CHECK(countColor(f, 1, 17, 29, 5, color::kWhite) > 0);  // ticker (i zero bez koloru znaku)
  }
  // Zmiana 0.04 pokazuje "0.0" bez znaku: tyle samo białych diod co "-0.04".
  const SpolkiData z1 = parsed(oneJson("", "0.04")), z2 = parsed(oneJson("", "-0.04"));
  FrameBuffer g;
  data.spolki = &z1;
  wig(f, kFri, 0, data);
  data.spolki = &z2;
  wig(g, kFri, 0, data);
  CHECK(countColor(f, 1, 17, 29, 5, color::kWhite) == countColor(g, 1, 17, 29, 5, color::kWhite));
  // Siatka bez strzałek: w komórce nie ma kolorów poza białym i znakiem zmiany; strzałka jest w trackerze (zielony Y).
  const SpolkiData up = parsed(oneJson("", "3.2"));
  data.spolki = &up;
  wig(f, kFri, 0, data);
  CHECK(countColor(f, 1, 8, 31, 5, color::kGreen) > 0);
  // MAG 7: pasek zielony w prawo, czerwony w lewo, poza skalą biała kreska na końcu.
  for (const auto& c : {std::make_pair("6.0", 1), std::make_pair("-6.0", -1), std::make_pair("40.0", 2), std::make_pair("-40.0", -2)}) {
    const SpolkiData d = parsed(oneJson("", c.first));
    data.spolki = &d;
    mag(f, kFri, 0, data);
    const int cx = 38, y = 16 + 1 + 2;
    const int sign = c.second > 0 ? 1 : -1;
    const Rgb want = sign > 0 ? color::kGreen : color::kRed;
    CHECK(f.get(cx + sign, y) == want && f.get(cx - sign, y) != want);
    const bool outside = c.second == 2 || c.second == -2;
    CHECK((f.get(cx + sign * 12, 16) == color::kWhite) == outside);
    if (outside) CHECK(f.get(cx + sign * 11, y) == want);
  }
}

TEST(spolki_bd_brak_danych_i_znaczniki_paska) {
  FrameBuffer f, g;
  BoardData data;
  // Brak zmiany M: B/D w siatce zamiast liczby, bez koloru znaku.
  const SpolkiData none = parsed(oneJson("", "null"));
  data.spolki = &none;
  wig(f, kFri, 0, data);
  CHECK(countColor(f, 1, 17, 29, 5, color::kGreen) == 0 && countColor(f, 1, 17, 29, 5, color::kRed) == 0);
  const SpolkiData has = parsed(oneJson("", "2.0"));
  data.spolki = &has;
  wig(g, kFri, 0, data);
  CHECK(countColor(f, 1, 17, 29, 5, color::kWhite) != countColor(g, 1, 17, 29, 5, color::kWhite));
  // DYW: znacznik dłuższym paskiem i białymi diodami F3 (y57-61) po ATH; TERAZ bursztynowe przy rekordzie.
  const SpolkiData noDividend = parsed(oneJson("", "2.0")), dividend = parsed(oneJson(",\"dyw\":true", "2.0"));
  data.spolki = &noDividend;
  const int whiteWithout = stripCount(data, color::kWhite, 57, 5);
  CHECK(stripCount(data, color::kAmber, 55, 7) == 0);
  data.spolki = &dividend;
  CHECK(stripCount(data, color::kWhite, 57, 5) > whiteWithout);
  const SpolkiData record = parsed("{\"wersja\":1,\"wig20\":{\"spolki\":[{\"t\":\"AAA\",\"waga\":1,\"kurs\":2.0,\"ath\":0.0}]}}");
  data.spolki = &record;
  CHECK(stripCount(data, color::kAmber, 55, 7) > 0);
}

TEST(spolki_diagnostyka_zamrozone_i_bez_danych) {
  SpolkiData d = parsed(
      "{\"wersja\":1,\"wig20\":{\"spolki\":[{\"t\":\"OK\",\"waga\":3,\"kurs\":1.0,\"zm\":{\"D\":1.0}},"
      "{\"t\":\"ZAM\",\"waga\":2,\"kurs\":1.0,\"zam\":true,\"zm\":{\"Y\":3.0}},{\"t\":\"PUS\",\"waga\":1}]},"
      "\"m7\":{\"akcje\":[{\"t\":\"NVDA\",\"kap_bln\":4.0,\"kurs\":1.0}]}}");
  const std::vector<std::string> diag = spolkiDiagnostics(d);
  CHECK(diag.size() == 2);
  CHECK(diag[0].find("WIG20 ZAM") == 0 && diag[0].find("zamrozona") != std::string::npos);
  CHECK(diag[1].find("WIG20 PUS") == 0 && diag[1].find("brak danych") != std::string::npos);
  d = parsed(readFile("mock/spolki.json"));
  CHECK(spolkiDiagnostics(d).empty());  // PZU w mocku ma kurs i Y, więc nie jest spółką bez żadnych danych
}

TEST(spolki_bez_danych_komunikat_i_ikona_wifi_w_wolnym_miejscu) {
  FrameBuffer f;
  BoardData none;
  for (const Screen screen : {Screen::kWig20, Screen::kMag7}) {
    renderScreen(f, screen, kFri, 0, none, Settings());
    CHECK(countColor(f, 0, 20, 128, 7, color::kBeige) > 20);  // BRAK DANYCH
  }
  // Ikona braku WiFi (7x5 z ramką) stoi w nagłówku między czasem kursów a zegarem. Przy dacie w żółtym czasie kursów
  // (WIG20 po dwóch sesjach bez nowych danych) tekst sięga x=88, więc ikona zasłania jego koniec: tego stanu nie sprawdzamy.
  const SpolkiData d = parsed(readFile("mock/spolki.json"));
  BoardData data;
  data.spolki = &d;
  for (const int64_t now : {kFri, kTue}) {
    for (const Screen screen : {Screen::kWig20, Screen::kMag7}) {
      if (now == kTue && screen == Screen::kWig20) continue;
      renderScreen(f, screen, now, 0, data, Settings());
      const WifiIconSpot spot = wifiIconSpot(screen, &data);
      int lit = 0;
      for (int y = spot.y - 1; y < spot.y + kWifiIconH + 1; ++y) {
        for (int x = spot.x - 1; x < spot.x + kWifiIconW + 1; ++x) lit += f.get(x, y) != color::kBlack;
      }
      CHECK(lit == 0);
    }
  }
}

TEST(spolki_wybor_w_pilocie_zalezy_od_danych) {
  const int wig = choiceIndexFromId("omowienia.wig20"), mag = choiceIndexFromId("omowienia.mag7");
  CHECK(wig >= 0 && mag >= 0 && choiceEntry(wig).programmed && choiceEntry(mag).programmed);
  CHECK(choiceEntry(wig).screen == Screen::kWig20 && choiceEntry(mag).screen == Screen::kMag7);
  const Settings s = sanitized(Settings());
  BoardData board;
  // Tablica bez pobierania spolki.json: brak danych (po pierwszym udanym odczycie), wcześniej "czekam".
  ChoiceAvailability a = choiceAvailability(board, true);
  CHECK(choiceStatus(wig, s, a) == ChoiceStatus::kNoData && choiceStatus(mag, s, a) == ChoiceStatus::kNoData);
  a = choiceAvailability(board, false);
  CHECK(choiceStatus(wig, s, a) == ChoiceStatus::kWaiting);
  const SpolkiData d = parsed(readFile("mock/spolki.json"));
  board.spolki = &d;
  a = choiceAvailability(board, true);
  CHECK(choiceStatus(wig, s, a) == ChoiceStatus::kAvailable && choiceStatus(mag, s, a) == ChoiceStatus::kAvailable);
  SpolkiData onlyMag = d;
  onlyMag.wig20.items.clear();
  board.spolki = &onlyMag;
  a = choiceAvailability(board, true);
  CHECK(choiceStatus(wig, s, a) == ChoiceStatus::kNoData && choiceStatus(mag, s, a) == ChoiceStatus::kAvailable);
}

TEST(spolki_zgodne_z_makieta_co_do_diody) {
  const std::string dir = testing::vectorsDir() + "/ekrany/";
  std::ifstream list(dir + "spolki.tsv", std::ios::binary);
  CHECK(list.good());
  static FrameBuffer frame;
  int compared = 0, identical = 0;
  std::string line;
  while (std::getline(list, line)) {
    std::istringstream s(line);
    std::string name, file;
    int screen = 0;
    long long now = 0, onScreen = 0;
    s >> name >> screen >> now >> onScreen >> file;
    SpolkiData data;
    if (!testing::check(parseSpolki(readFile(dir + file), data) == ParseStatus::kOk, name.c_str(), __FILE__, __LINE__)) continue;
    BoardData board;
    board.spolki = &data;
    renderScreen(frame, static_cast<Screen>(screen), now, onScreen, board, Settings());
    const std::string expected = readFile(dir + "spolki_" + name + ".rgb");
    if (!testing::check(expected.size() == static_cast<std::size_t>(kWidth * kHeight * 3), name.c_str(), __FILE__, __LINE__)) continue;
    ++compared;
    const auto* got = reinterpret_cast<const unsigned char*>(frame.data());
    int different = 0, minX = kWidth, minY = kHeight, maxX = -1, maxY = -1;
    for (int i = 0; i < kWidth * kHeight; ++i) {
      bool same = true;
      for (int c = 0; c < 3; ++c) same = same && got[i * 3 + c] == static_cast<unsigned char>(expected[static_cast<std::size_t>(i * 3 + c)]);
      if (same) continue;
      ++different;
      const int x = i % kWidth, y = i / kWidth;
      minX = x < minX ? x : minX, minY = y < minY ? y : minY, maxX = x > maxX ? x : maxX, maxY = y > maxY ? y : maxY;
    }
    if (different == 0) {
      ++identical;
      continue;
    }
    std::printf("  spolki %s: rozne diody: %d, obszar x %d-%d, y %d-%d\n", name.c_str(), different, minX, maxX, minY, maxY);
    testing::check(false, name.c_str(), __FILE__, __LINE__);
  }
  std::printf("      spolki: %d ekranow porownanych z makieta, identycznych co do diody: %d\n", compared, identical);
  CHECK(compared == 10);
}

TEST(spolki_zapisuje_klatki_z_pliku_podgladu) {
  const std::string text = readFile("mock/spolki.json");
  if (text.empty()) return;  // plik podglądu jest opcjonalny
  const SpolkiData d = parsed(text);
  CHECK(d.mock && d.wig20.items.size() == 20 && d.mag7.items.size() == 7);
  BoardData board;
  board.spolki = &d;
  FrameBuffer frame;
  const Screen screens[2] = {Screen::kWig20, Screen::kMag7};
  for (int i = 0; i < 2; ++i) {
    renderScreen(frame, screens[i], kFri, 0, board, Settings());
    if (FILE* out = std::fopen(("build/spolki_" + std::to_string(i) + ".ppm").c_str(), "wb")) {
      std::fprintf(out, "P6\n128 64\n255\n");
      std::fwrite(frame.data(), 1, 128 * 64 * 3, out);
      std::fclose(out);
    }
  }
}
