// Podglad C5 (wlasny napis i odliczanie do daty) i C6 (baner alarmu cen) z PRAWDZIWEGO kodu rdzenia:
// czcionki F3 i F5 (core/fonts), drawText, zegar i ekran Notowania (drawDayScreen z mock/dane.json).
// To NIE jest kod rdzenia ani firmware: tylko narzedzie do zrzutow z docs/20_c5_napis_odliczanie.md
// i docs/21_c6_alarmy_cen.md (propozycja ukladu: w rdzeniu jeszcze nic z tego nie ma).
//
//   c5_c6_render KATALOG_WYJSCIOWY mock/dane.json     PPM 128x64 (potem tools/podglad/ppm_na_png.py)
//   c5_c6_render --fonty                              mapy bitowe F3 i F5 jako JSON (makieta pilota)
//   c5_c6_render --parytet                            maski diod przykladow (test zgodnosci makiety z rdzeniem)
// Budowa: tools/podglad/c5_c6_zrzuty.py.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "civil_time.h"
#include "colors.h"
#include "data_model.h"
#include "fonts/fonts_gen.h"
#include "format.h"
#include "framebuffer.h"
#include "render.h"
#include "text.h"

using namespace tablica;

namespace {

// ---------- C5: normalizacja napisu (propozycja; to samo musi robic telefon i tablica) ----------
constexpr std::size_t kMaxText = 40;
constexpr std::size_t kMaxLabel = 16;

void appendCodepoint(std::string& out, unsigned cp) {
  const char* map = nullptr;
  switch (cp) {
    case 0x104: case 0x105: case 0xC0: case 0xC1: case 0xC2: case 0xC3: case 0xC4: case 0xC5: case 0xE0: case 0xE1:
    case 0xE2: case 0xE3: case 0xE4: case 0xE5: map = "A"; break;
    case 0x106: case 0x107: case 0xC7: case 0xE7: case 0x10C: case 0x10D: map = "C"; break;
    case 0x118: case 0x119: case 0xC8: case 0xC9: case 0xCA: case 0xCB: case 0xE8: case 0xE9: case 0xEA: case 0xEB:
    case 0x11A: case 0x11B: map = "E"; break;
    case 0x141: case 0x142: map = "L"; break;
    case 0x143: case 0x144: case 0xD1: case 0xF1: map = "N"; break;
    case 0xD3: case 0xF3: case 0xD2: case 0xD4: case 0xF2: case 0xF4: case 0xD6: case 0xF6: case 0xD8: case 0xF8: map = "O"; break;
    case 0x15A: case 0x15B: case 0x160: case 0x161: map = "S"; break;
    case 0x179: case 0x17A: case 0x17B: case 0x17C: case 0x17D: case 0x17E: map = "Z"; break;
    case 0xCD: case 0xCE: case 0xCF: case 0xED: case 0xEE: case 0xEF: map = "I"; break;
    case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xF9: case 0xFA: case 0xFB: case 0xFC: case 0x16F: map = "U"; break;
    case 0xDF: map = "SS"; break;
    case 0xC6: case 0xE6: map = "AE"; break;
    case 0x2018: case 0x2019: case 0x201C: case 0x201D: case 0x201E: map = "'"; break;
    case 0x2013: case 0x2014: case 0x2212: map = "-"; break;
    case 0x2026: map = "..."; break;
    case 0xA0: case 0x9: case 0xA: case 0xD: map = " "; break;
    default: break;
  }
  if (map) {
    out += map;
    return;
  }
  if (cp >= 'a' && cp <= 'z') cp -= 32;
  const bool allowed = (cp >= 'A' && cp <= 'Z') || (cp >= '0' && cp <= '9') || cp == ' ' || cp == '!' || cp == '$' ||
                       cp == '%' || cp == '&' || cp == '\'' || cp == '(' || cp == ')' || cp == '+' || cp == ',' ||
                       cp == '-' || cp == '.' || cp == '/' || cp == ':';
  if (allowed) out += static_cast<char>(cp);
}

std::string normalize(const std::string& in, std::size_t limit) {
  std::string raw;
  for (std::size_t i = 0; i < in.size();) {
    const auto at = [&](std::size_t k) { return static_cast<unsigned>(static_cast<unsigned char>(in[k])); };
    const unsigned c = at(i);
    unsigned cp = c;
    std::size_t len = 1;
    if (c >= 0xF0 && i + 3 < in.size()) { cp = ((c & 7u) << 18) | ((at(i + 1) & 0x3Fu) << 12) | ((at(i + 2) & 0x3Fu) << 6) | (at(i + 3) & 0x3Fu); len = 4; }
    else if (c >= 0xE0 && i + 2 < in.size()) { cp = ((c & 15u) << 12) | ((at(i + 1) & 0x3Fu) << 6) | (at(i + 2) & 0x3Fu); len = 3; }
    else if (c >= 0xC0 && i + 1 < in.size()) { cp = ((c & 31u) << 6) | (at(i + 1) & 0x3Fu); len = 2; }
    appendCodepoint(raw, cp);
    i += len;
  }
  std::string out;
  for (char c : raw) {
    if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
    out += c;
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  if (out.size() > limit) {
    out.resize(limit);
    while (!out.empty() && out.back() == ' ') out.pop_back();
  }
  return out;
}

// Zawijanie po slowach do maxLines wierszy o szerokosci <= maxWidth (diody). Zbyt dlugie slowo: hard break tylko gdy allowBreak.
bool wrap(const std::string& text, int scale, int maxWidth, int maxLines, bool allowBreak, std::vector<std::string>& lines) {
  lines.clear();
  std::string line;
  std::size_t i = 0;
  while (i <= text.size()) {
    std::size_t j = text.find(' ', i);
    if (j == std::string::npos) j = text.size();
    std::string word = text.substr(i, j - i);
    i = j + 1;
    if (word.empty()) { if (j >= text.size()) break; continue; }
    while (textWidth(word, kF5, scale) > maxWidth) {
      if (!allowBreak) return false;
      std::size_t n = word.size();
      while (n > 1 && textWidth(word.substr(0, n), kF5, scale) > maxWidth) --n;
      if (!line.empty()) { lines.push_back(line); line.clear(); }
      lines.push_back(word.substr(0, n));
      word = word.substr(n);
    }
    const std::string trial = line.empty() ? word : line + " " + word;
    if (textWidth(trial, kF5, scale) <= maxWidth) {
      line = trial;
    } else {
      lines.push_back(line);
      line = word;
    }
    if (j >= text.size()) break;
  }
  if (!line.empty()) lines.push_back(line);
  return static_cast<int>(lines.size()) <= maxLines;
}

struct TextLayout {
  int scale = 1;
  std::vector<std::string> lines;
};

TextLayout layoutFull(const std::string& text) {
  TextLayout t;
  if (wrap(text, 2, 126, 3, false, t.lines)) { t.scale = 2; return t; }
  t.scale = 1;
  wrap(text, 1, 126, 5, true, t.lines);
  return t;
}

void drawFullText(Canvas& f, const std::string& text, Rgb color, int hour, int minute, int remainingMin) {
  f.clear();
  drawText(f, 0, 0, fmtHm(hour * 60 + minute), kF5, color::kBlue);
  if (remainingMin > 0) drawTextRight(f, 127, 2, "WRACA ZA " + std::to_string(remainingMin) + " MIN", kF3, color::kBeige);
  const TextLayout t = layoutFull(text);
  const int lineH = 7 * t.scale, gap = 3;
  const int total = static_cast<int>(t.lines.size()) * lineH + (static_cast<int>(t.lines.size()) - 1) * gap;
  int y = 12 + (52 - total) / 2;
  for (const std::string& l : t.lines) {
    drawTextCentered(f, 64, y, l, kF5, color, t.scale);
    y += lineH + gap;
  }
}

void drawCountdown(Canvas& f, const std::string& label, int days, int dd, int mm, int yyyy, Rgb color, int hour, int minute) {
  f.clear();
  drawText(f, 0, 0, fmtHm(hour * 60 + minute), kF5, color::kBlue);
  drawTextCentered(f, 64, 13, normalize(label, kMaxLabel), kF5, color, 1);
  if (days == 0) {
    drawTextCentered(f, 64, 27, "DZIS", kF5, color::kWhite, 4);
  } else {
    const std::string num = std::to_string(days);
    const std::string unit = days == 1 ? "DZIEN" : "DNI";
    const int ns = days < 1000 ? 3 : 2;
    const int wn = textWidth(num, kF5, ns), wu = textWidth(unit, kF5, 2), gap = 6;
    const int x0 = (128 - (wn + gap + wu)) / 2;
    drawText(f, x0, 26, num, kF5, color::kWhite, ns);
    drawText(f, x0 + wn + gap, 26 + 7 * ns - 14, unit, kF5, color, 2);
  }
  char d[16];
  std::snprintf(d, sizeof d, "DO %02d.%02d.%04d", dd, mm, yyyy);
  drawTextCentered(f, 64, 54, d, kF3, color::kBeige, 1);
}

// Pasek: czysci wiersze 53-63 (pod separatorem y52) i rysuje napis; krotki stoi, dlugi przewija sie od prawej krawedzi.
void drawBarText(Canvas& f, const std::string& text, Rgb color, int scrollPx) {
  f.rect(0, 53, 128, 11, color::kBlack);
  const int w = textWidth(text, kF5, 1);
  if (w <= 126) drawTextCentered(f, 64, 55, text, kF5, color, 1);
  else drawText(f, 128 - scrollPx, 55, text, kF5, color, 1);
}

// Odliczanie jako pozycja paska: wstawiona przed prawdziwym paskiem (jego piksele przesuniete w prawo).
void drawBarCountdown(Canvas& f, const std::string& label, int days, Rgb color) {
  std::vector<Rgb> row(128 * 9);
  for (int y = 0; y < 9; ++y) for (int x = 0; x < 128; ++x) row[static_cast<std::size_t>(y * 128 + x)] = f.get(x, 54 + y);
  f.rect(0, 53, 128, 11, color::kBlack);
  int x = 2;
  x += drawText(f, x, 55, label, kF5, color, 1) + 4;
  x += drawText(f, x, 55, std::to_string(days), kF5, color::kWhite, 1) + 3;
  x += drawText(f, x, 57, days == 1 ? "DZIEN" : "DNI", kF3, color::kBeige, 1) + 4;
  f.set(x + 1, 58, rgb(0x3a3a3a));
  const int shift = x + 6;
  for (int y = 0; y < 9; ++y) for (int xx = 0; xx + shift < 128; ++xx) f.set(xx + shift, 54 + y, row[static_cast<std::size_t>(y * 128 + xx)]);
}

// ---------- C6: baner alarmu ----------
struct Alarm {
  const char* name;
  double value;
  double threshold;
  bool upper;
  int decimals;
  bool stale;
};

void triangle(Canvas& f, int x, int y, bool up, Rgb c) {
  for (int r = 0; r < 4; ++r) {
    const int w = up ? 1 + 2 * r : 7 - 2 * r;
    f.rect(x + (7 - w) / 2, y + r, w, 1, c);
  }
}

void drawBanner(Canvas& f, const Alarm& a, int index, int count) {
  const Rgb band = rgb(0x241800), up = color::kYellow, down = color::kOrange;
  f.rect(0, 53, 128, 11, band);
  const Rgb mark = a.upper ? up : down;
  triangle(f, 2, 56, a.upper, mark);
  int x = 12;
  x += drawText(f, x, 55, a.name, kF5, color::kBlue) + 4;
  x += drawText(f, x, 55, toFixed(a.value, a.decimals), kF5, a.stale ? color::kYellow : color::kWhite) + 3;
  if (a.stale) {
    drawText(f, x, 57, "Z 05.12", kF3, color::kYellow);
  } else {
    const std::string thr = std::string(count > 1 ? "" : "PROG ") + toFixed(a.threshold, a.decimals);
    drawText(f, x, 57, thr, kF3, mark);
  }
  if (count > 1) drawTextRight(f, 126, 57, std::to_string(index) + "/" + std::to_string(count), kF3, color::kBeige);
}

// ---------- wyjscie ----------
void savePpm(const std::string& path, const Canvas& c) {
  if (FILE* out = std::fopen(path.c_str(), "wb")) {
    std::fprintf(out, "P6\n128 64\n255\n");
    std::fwrite(c.data(), 1, 128 * 64 * 3, out);
    std::fclose(out);
  }
}

void dumpFont(const char* name, const Font& font, bool last) {
  std::printf("\"%s\":{\"h\":%d,\"g\":{", name, font.height);
  bool first = true;
  for (int i = 0; i < kGlyphCount; ++i) {
    const Glyph& g = font.glyphs[i];
    if (!g.width) continue;
    char ch = static_cast<char>(kFirstGlyph + i);
    std::printf("%s\"%s%c\":[%d", first ? "" : ",", ch == '"' || ch == '\\' ? "\\" : "", ch, g.width);
    for (int r = 0; r < font.height; ++r) std::printf(",%d", g.rows[r]);
    std::printf("]");
    first = false;
  }
  std::printf("}}%s\n", last ? "" : ",");
}

}  // namespace

int main(int argc, char** argv) {
  if (argc >= 2 && std::string(argv[1]) == "--fonty") {
    std::printf("{\n");
    dumpFont("F5", kF5, false);
    dumpFont("F3", kF3, true);
    std::printf("}\n");
    return 0;
  }
  if (argc >= 2 && std::string(argv[1]) == "--parytet") {
    // Maski diod (0/1) pelnoekranowego napisu: zgodnosc ukladu w makiecie (JS) z rdzeniem.
    const char* tests[] = {"URLOP W GORACH", "WITAJ W DOMU, ALEKSANDER", "OBIAD O 18:00, PROSZE NIE SPOZNIAC SIE",
                           "ZAL", "A B C D E F G H I J K L M N O P R S T", "NAJDLUZSZESLOWOPOZAZWYCZAJNIEDLUGIE12345"};
    std::printf("[\n");
    for (std::size_t n = 0; n < sizeof tests / sizeof *tests; ++n) {
      static FrameBuffer f;
      const std::string t = normalize(tests[n], kMaxText);
      drawFullText(f, t, color::kWhite, 0, 0, 0);
      std::string mask;
      for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) mask += (f.get(x, y) != color::kBlack) ? '1' : '0';
      // Zegar w rogu jest czescia ekranu, ale makieta go nie rysuje: maska liczy sie od y12.
      std::printf("%s{\"t\":\"%s\",\"mask\":\"%s\"}\n", n ? "," : "", t.c_str(), mask.substr(12 * 128).c_str());
    }
    std::printf("]\n");
    return 0;
  }
  if (argc < 3) return 2;
  const std::string dir = argv[1];
  std::ifstream in(argv[2], std::ios::binary);
  const std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  BoardData data;
  if (parseBoardData(json, data) != ParseStatus::kOk) {
    std::fprintf(stderr, "zly plik danych\n");
    return 1;
  }
  Settings settings;
  static FrameBuffer f;
  const int64_t now = fromWarsaw(2026, 12, 1, 15, 42) + 27000;
  const int64_t screenMs = 20000;
  const auto day = [&]() { renderScreen(f, Screen::kDay, now, screenMs, data, settings); };
  const int64_t today = daysFromCivil(2026, 12, 1);

  // C5: napis na pasku (krotki, stoi) i dlugi (przewija sie)
  day(); drawBarText(f, normalize("Urlop w górach", kMaxText), color::kAmber, 0); savePpm(dir + "/c5_pasek_krotki.ppm", f);
  day(); drawBarText(f, normalize("Obiad o 18:00, proszę nie spóźniać się", kMaxText), color::kAmber, 70); savePpm(dir + "/c5_pasek_dlugi.ppm", f);
  // C5: pelny ekran, duze i male litery
  drawFullText(f, normalize("Witaj w domu", kMaxText), color::kAmber, 15, 42, 15); savePpm(dir + "/c5_ekran_duzy.ppm", f);
  drawFullText(f, normalize("Obiad o 18:00, proszę nie spóźniać się", kMaxText), color::kWhite, 15, 42, 60); savePpm(dir + "/c5_ekran_maly.ppm", f);
  drawFullText(f, normalize("Zażółć gęślą jaźń: ŁÓDŹ, ćma, Świnoujście!?", kMaxText), color::kBlue, 15, 42, 0); savePpm(dir + "/c5_ekran_translit.ppm", f);
  // C5: odliczanie
  drawCountdown(f, "URLOP", static_cast<int>(daysFromCivil(2026, 12, 24) - today), 24, 12, 2026, color::kAmber, 15, 42); savePpm(dir + "/c5_odliczanie.ppm", f);
  drawCountdown(f, "URODZINY ZUZI", 1, 2, 12, 2026, color::kAmber, 15, 42); savePpm(dir + "/c5_odliczanie_jutro.ppm", f);
  drawCountdown(f, "OBRONA PRACY", 0, 1, 12, 2026, color::kYellow, 15, 42); savePpm(dir + "/c5_odliczanie_dzis.ppm", f);
  drawCountdown(f, "EMERYTURA", static_cast<int>(daysFromCivil(2036, 5, 1) - today), 1, 5, 2036, color::kBlue, 15, 42); savePpm(dir + "/c5_odliczanie_dlugie.ppm", f);
  day(); drawBarCountdown(f, "URLOP", 23, color::kAmber); savePpm(dir + "/c5_odliczanie_pasek.ppm", f);

  // C6: baner alarmu na ekranie Notowania
  day(); drawBanner(f, {"BTC", 101250, 100000, true, 0, false}, 1, 1); savePpm(dir + "/c6_baner_gorny.ppm", f);
  day(); drawBanner(f, {"EURPLN", 4.18, 4.2, false, 2, false}, 1, 1); savePpm(dir + "/c6_baner_dolny.ppm", f);
  day(); drawBanner(f, {"SPX", 6912, 6900, true, 0, false}, 1, 2); savePpm(dir + "/c6_baner_dwa_1.ppm", f);
  day(); drawBanner(f, {"ROPA", 61.4, 62, false, 2, false}, 2, 2); savePpm(dir + "/c6_baner_dwa_2.ppm", f);
  day(); drawBanner(f, {"ZLOTO", 4210, 4200, true, 0, true}, 1, 1); savePpm(dir + "/c6_baner_stare.ppm", f);
  day(); savePpm(dir + "/c6_bez_banera.ppm", f);
  std::printf("ok\n");
  return 0;
}
