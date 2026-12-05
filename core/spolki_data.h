#pragma once
// Ekrany WIG20 i MAG 7 (docs/14_spolki_makiety.md): osobny plik spolki.json (format: docs/03_dane.md, sekcja spolki.json).
// Zmiany Y M W D i odległość od ATH liczy automat z kursów korygowanych o dywidendy i splity, tablica tylko rysuje.
#include <cstdint>
#include <string>
#include <vector>

#include "data_model.h"

namespace tablica {

constexpr int kSpolkiLabelMax = 7;   // znaków skrótu (bez zera)
constexpr int kWig20Max = 20;        // siatka 4 x 5
constexpr int kMag7Max = 7;          // kolumny 4 + 3
enum SpolkiChange { kChangeY = 0, kChangeM = 1, kChangeW = 2, kChangeD = 3 };  // kolejność jak w trackerze i na pasku

struct SpolkaPosition {
  char label[kSpolkiLabelMax + 1] = {};
  double weight = kNoValue;          // WIG20: waga w indeksie (%); MAG 7: kapitalizacja w BLN $ (bilionach)
  double price = kNoValue;           // kurs nominalny (close), NaN: brak
  int64_t quoteMs = kNoTime;         // czas zamknięcia sesji, z której jest kurs (UTC)
  int64_t greyFromMs = kNoTime;      // od tej chwili kurs jest o sesję w tyle (szary), kNoTime: nigdy
  int64_t yellowFromMs = kNoTime;    // od tej chwili o dwie sesje i więcej (żółty z datą)
  double change[4] = {kNoValue, kNoValue, kNoValue, kNoValue};  // Y M W D w procentach, NaN: B/D
  double fromAth = kNoValue;         // odległość od ATH w procentach (<= 0), NaN: B/D
  bool dividend = false;             // dzień odcięcia dywidendy w dniu pokazanych kursów (znacznik DYW)
  bool frozen = false;               // seria źródła zamrożona (wolumen 0 przez 2 sesje i więcej): wpis do Diagnostyki
};

struct SpolkiBoard {
  std::vector<SpolkaPosition> items;  // posortowane malejąco wg weight (stabilnie), najwyżej kWig20Max albo kMag7Max
  double tracker[4] = {kNoValue, kNoValue, kNoValue, kNoValue};  // indeks WIG20 albo koszyk M7: Y M W D
  double capBln = kNoValue;           // tylko MAG 7: kapitalizacja koszyka w BLN $
};

struct SpolkiData {
  int64_t generatedMs = kNoTime;
  bool mock = false;
  std::string source;
  SpolkiBoard wig20, mag7;
};

// Przy błędzie `out` zostaje bez zmian. kNotData: zła wersja albo żadnej pozycji w obu ekranach.
ParseStatus parseSpolki(std::string_view json, SpolkiData& out);

// Świeżość kursu pozycji o chwili nowMs: 0 zamknięcie ostatniej sesji (biało), 1 o sesję w tyle (ciepły szary),
// 2 o dwie sesje i więcej (żółto z datą). Znaczniki liczy automat; bez nich 0.
int spolkiFreshness(const SpolkaPosition& item, int64_t nowMs);

// Wpisy do Diagnostyki pilota: spółki z zamrożoną serią i bez żadnych danych (B/D). Pusta lista, gdy wszystko jest.
std::vector<std::string> spolkiDiagnostics(const SpolkiData& data);

}  // namespace tablica
