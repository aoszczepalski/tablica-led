#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "civil_time.h"
#include "testing.h"

using namespace tablica;

TEST(kalendarz_w_obie_strony) {
  CHECK(daysFromCivil(1970, 1, 1) == 0);
  CHECK(daysFromCivil(2026, 12, 1) - daysFromCivil(2026, 11, 30) == 1);
  CHECK(daysFromCivil(2027, 1, 0) == daysFromCivil(2026, 12, 31));
  CHECK(daysFromCivil(2026, 11, 31) == daysFromCivil(2026, 12, 1));
  for (int64_t d = -800; d < 40000; ++d) {
    int y = 0, m = 0, day = 0;
    civilFromDays(d, y, m, day);
    if (!CHECK(daysFromCivil(y, m, day) == d)) break;
  }
}

TEST(czas_warszawski_zgodny_z_baza_stref) {
  std::ifstream in(testing::vectorsDir() + "/czas.tsv", std::ios::binary);
  CHECK(in.good());
  std::string line;
  int compared = 0;
  while (std::getline(in, line)) {
    std::istringstream s(line);
    long long utc = 0;
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, sec = 0, weekday = 0, doy = 0, offset = 0;
    s >> utc >> y >> mo >> d >> h >> mi >> sec >> weekday >> doy >> offset;
    const LocalTime t = toWarsaw(utc);
    const bool ok = t.year == y && t.month == mo && t.day == d && t.hour == h && t.minute == mi &&
                    t.second == sec && t.weekday == weekday && t.dayOfYear == doy && t.offsetMinutes == offset;
    if (!testing::check(ok, line.c_str(), __FILE__, __LINE__)) continue;
    // Powrót z czasu lokalnego: ta sama chwila, a w godzinie powtórzonej jej pierwsze wystąpienie.
    const long long minute = utc - sec * 1000LL;
    const long long back = fromWarsaw(y, mo, d, h, mi);
    CHECK(back == minute || back == minute - 3600000LL);
    ++compared;
  }
  std::printf("      %d chwil zgodnych\n", compared);
  CHECK(compared > 20000);
}

TEST(zmiany_czasu_2027) {
  // Wiosna: 28.03 o 2:00 zegar skacze na 3:00. Jesień: 31.10 o 3:00 cofa się na 2:00.
  CHECK(fromWarsaw(2027, 3, 28, 1, 59) == utcMsFromCivil(2027, 3, 28, 0, 59));
  CHECK(fromWarsaw(2027, 3, 28, 3, 0) == utcMsFromCivil(2027, 3, 28, 1, 0));
  CHECK(fromWarsaw(2027, 3, 28, 2, 30) == utcMsFromCivil(2027, 3, 28, 1, 30));
  CHECK(fromWarsaw(2027, 10, 31, 2, 30) == utcMsFromCivil(2027, 10, 31, 0, 30));
  CHECK(fromWarsaw(2027, 10, 31, 3, 0) == utcMsFromCivil(2027, 10, 31, 2, 0));
}

TEST(dni_robocze_po_dacie) {
  const int64_t friday = daysFromCivil(2026, 11, 27);
  CHECK(weekdaysAfter(friday, friday) == 0 && weekdaysAfter(friday, friday - 3) == 0);
  CHECK(weekdaysAfter(friday, friday + 2) == 0);  // sobota i niedziela
  CHECK(weekdaysAfter(friday, friday + 3) == 1);  // poniedziałek
  CHECK(weekdaysAfter(friday, friday + 7) == 5 && weekdaysAfter(friday, friday + 70) == 50);
  // Zgodność z liczeniem dzień po dniu, także przed 1970 rokiem.
  for (int64_t from = -20; from < 20; ++from) {
    int64_t expected = 0;
    for (int64_t to = from; to < from + 40; ++to) {
      if (to > from && ((to + 3) % 7 + 7) % 7 < 5) ++expected;
      if (!CHECK(weekdaysAfter(from, to) == expected)) return;
    }
  }
}
