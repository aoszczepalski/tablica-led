// Porównanie rdzenia z oryginalnym kodem makiet: te same operacje, te same diody.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "fonts/fonts_gen.h"
#include "format.h"
#include "symbols.h"
#include "testing.h"
#include "text.h"

using namespace tablica;

namespace {

std::vector<std::string> split(const std::string& line) {
  std::vector<std::string> out;
  std::string::size_type start = 0;
  while (true) {
    const auto tab = line.find('\t', start);
    out.push_back(line.substr(start, tab - start));
    if (tab == std::string::npos) return out;
    start = tab + 1;
  }
}

int toInt(const std::string& s) { return static_cast<int>(std::strtol(s.c_str(), nullptr, 10)); }
double toDouble(const std::string& s) { return std::strtod(s.c_str(), nullptr); }
Rgb toColor(const std::string& s) { return rgb(static_cast<uint32_t>(std::strtoul(s.c_str(), nullptr, 16))); }

void savePpm(const std::string& path, const unsigned char* data) {
  std::ofstream out(path, std::ios::binary);
  out << "P6\n" << kWidth << ' ' << kHeight << "\n255\n";
  out.write(reinterpret_cast<const char*>(data), kWidth * kHeight * 3);
}

}  // namespace

TEST(formatowanie_zgodne_z_makieta) {
  std::ifstream in(testing::vectorsDir() + "/format.tsv", std::ios::binary);
  CHECK(in.good());
  std::string line;
  int compared = 0;
  while (std::getline(in, line)) {
    const auto f = split(line);
    std::string got;
    std::string expected = f.back();
    if (f[0] == "fmt2") got = fmt2(toDouble(f[1]));
    else if (f[0] == "sgn") got = fmtSigned(toDouble(f[1]), toInt(f[2]));
    else if (f[0] == "hm") got = fmtHm(toDouble(f[1]));
    if (!testing::check(got == expected, (line + "  C++: " + got).c_str(), __FILE__, __LINE__)) continue;
    ++compared;
  }
  std::printf("      %d formatowan zgodnych\n", compared);
  CHECK(compared > 50000);
}

TEST(rysowanie_zgodne_z_makieta) {
  std::ifstream ops(testing::vectorsDir() + "/sceny.tsv", std::ios::binary);
  std::ifstream frames(testing::vectorsDir() + "/sceny.rgb", std::ios::binary);
  CHECK(ops.good());
  CHECK(frames.good());

  static FrameBuffer fb;
  static unsigned char expected[kWidth * kHeight * 3];
  std::string name;
  int scenes = 0;

  // Porównuje bieżącą scenę z kolejną klatką wzorca.
  auto finish = [&]() {
    if (name.empty()) return;
    frames.read(reinterpret_cast<char*>(expected), sizeof(expected));
    CHECK(frames.gcount() == static_cast<std::streamsize>(sizeof(expected)));
    const auto* got = reinterpret_cast<const unsigned char*>(fb.data());
    if (std::memcmp(got, expected, sizeof(expected)) != 0) {
      int i = 0;
      while (got[i] == expected[i]) ++i;
      std::printf("  scena %s: pierwsza roznica w diodzie x=%d y=%d\n", name.c_str(), (i / 3) % kWidth,
                  (i / 3) / kWidth);
      savePpm(testing::outputDir() + "/blad_" + name + "_cpp.ppm", got);
      savePpm(testing::outputDir() + "/blad_" + name + "_makieta.ppm", expected);
      testing::check(false, name.c_str(), __FILE__, __LINE__);
    } else {
      ++scenes;
      if (name.rfind("wzor_", 0) == 0) savePpm(testing::outputDir() + "/" + name + ".ppm", got);
    }
  };

  std::string line;
  while (std::getline(ops, line)) {
    const auto f = split(line);
    const std::string& op = f[0];
    if (op == "scena") {
      finish();
      name = f[1];
      fb.clear();
    } else if (op == "text") {
      const char align = f[1][0];
      const Font& font = f[2] == "5" ? kF5 : kF3;
      const double x = toDouble(f[3]);
      const int y = toInt(f[4]);
      const Rgb c = toColor(f[5]);
      const int scale = toInt(f[6]);
      const std::string& s = f[9];
      int result = 0;
      if (align == 'L') result = drawText(fb, static_cast<int>(x), y, s, font, c, scale);
      else if (align == 'R') result = drawTextRight(fb, static_cast<int>(x), y, s, font, c, scale);
      else result = drawTextCentered(fb, x, y, s, font, c, scale);
      CHECK(result == toInt(f[7]));
      CHECK(textWidth(s, font, scale) == toInt(f[8]));
    } else if (op == "rect") {
      fb.rect(toInt(f[1]), toInt(f[2]), toInt(f[3]), toInt(f[4]), toColor(f[5]));
    } else if (op == "set") {
      fb.set(toInt(f[1]), toInt(f[2]), toColor(f[3]));
    } else if (op == "arrow") {
      drawArrow(fb, toInt(f[1]), toInt(f[2]), toDouble(f[3]), toColor(f[4]), toColor(f[5]), toColor(f[6]));
    } else if (op == "flag") {
      drawFlag(fb, toInt(f[1]), toInt(f[2]), f[3]);
    } else if (op == "icon") {
      CHECK(drawIcon(fb, toInt(f[1]), toInt(f[2]), f[3]));
    } else {
      testing::check(false, line.c_str(), __FILE__, __LINE__);
    }
  }
  finish();
  CHECK(frames.peek() == std::ifstream::traits_type::eof());
  std::printf("      %d scen zgodnych co do diody\n", scenes);
  CHECK(scenes >= 150);
}
