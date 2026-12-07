#pragma once
// Zasady aktualizacji programu w portalu (decyzje bez sprzetu, do testow na komputerze): czy wolno pisac do pamieci
// programu, czy oferowana wersja jest nowsza, czy wymaga potwierdzenia powrotu do starszej (docs/22_c2_aktualizacja_z_pilota.md).
#include <cstdint>

// Jedyny adres naszych wydań (GitHub Pages z gałęzi "wydanie"): używa go portal i aktualizacja z pilota.
#define TABLICA_INSTALLER "https://aoszczepalski.github.io/tablica-led/instalator/"

namespace tablica {
namespace fw {

// Wersja to skrot commitu (nie ma kolejnosci), wiec porownujemy numer wydania: rosnaca liczba z GitHub Actions
// (GITHUB_RUN_NUMBER), wpisana do programu przy budowie (NUMER_WERSJI) i do wersja.json ("numer"). 0 = nieznany
// (budowa lokalna, starszy program): kazde poprawne wydanie jest wtedy nowsze.
constexpr int64_t kMaxBuildNumber = 999999999;

enum class VersionOrder { kNewer, kSame, kOlder, kInvalid };

// Numer z wersja.json (liczba JSON) na numer wydania; false, gdy ujemny, zerowy, niecalkowity albo za duzy.
bool buildNumberFromJson(double value, int64_t& out);

// current: numer dzialajacego programu (0 = nieznany), offered: numer wydania do instalacji (musi byc >= 1).
VersionOrder compareBuilds(int64_t current, int64_t offered);

enum class WriteVerdict {
  kAllowed,
  kRefusedPendingVerify,  // dzialajaca wersja jeszcze niepotwierdzona: zapis nadpisalby jedyna znana dobra kopie
  kRefusedNeedsConfirm,   // wgrywany plik ma nieznana wersje: wymaga wyraznego potwierdzenia
};

// Czy wolno pisac do drugiego slotu.
WriteVerdict decideWrite(bool runningPendingVerify);
// Reczne wgranie pliku: wersji pliku nie znamy, wiec poza zapisem trzeba wyraznego potwierdzenia.
// Odmowa z powodu niepotwierdzonej wersji ma pierwszenstwo.
WriteVerdict decideManualUpload(bool runningPendingVerify, bool confirmed);

enum class InstallVerdict { kInstall, kUpToDate, kNeedsDowngradeConfirm, kInvalidVersion };

// Czy /aktualizuj ma zainstalowac wydanie: tylko nowsze; starsze tylko z wyraznym potwierdzeniem; rowne nigdy.
InstallVerdict decideInstall(VersionOrder order, bool downgradeConfirmed);

// Teksty dla portalu (po polsku, bez znacznikow HTML).
const char* writeRefusalText(WriteVerdict verdict);
const char* installText(InstallVerdict verdict);

}  // namespace fw
}  // namespace tablica
