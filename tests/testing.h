#pragma once
// Minimalny zestaw do testów natywnych, bez zewnętrznych bibliotek i bez wyjątków.
#include <cstdio>
#include <string>
#include <vector>

namespace testing {

struct Case {
  const char* name;
  void (*run)();
};

inline std::vector<Case>& cases() {
  static std::vector<Case> all;
  return all;
}

inline int& failures() {
  static int count = 0;
  return count;
}

// Katalog z wektorami z tests/gen/wektory.js (pierwszy argument programu).
inline std::string& vectorsDir() {
  static std::string dir;
  return dir;
}

// Katalog na obrazki z testów (drugi argument programu).
inline std::string& outputDir() {
  static std::string dir;
  return dir;
}

struct Registrar {
  Registrar(const char* name, void (*run)()) { cases().push_back({name, run}); }
};

inline bool check(bool ok, const char* what, const char* file, int line) {
  if (!ok) {
    // Po 20 błędach przestajemy zaśmiecać ekran.
    if (++failures() <= 20) std::printf("  BLAD %s:%d  %s\n", file, line, what);
  }
  return ok;
}

}  // namespace testing

#define TEST(name)                                                   \
  static void name();                                                \
  static const testing::Registrar name##_registrar(#name, &name);    \
  static void name()

#define CHECK(condition) testing::check((condition), #condition, __FILE__, __LINE__)
