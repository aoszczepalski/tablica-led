// Zasady aktualizacji w portalu (firmware/logika/ota_zasady): zapis, kolejnosc wersji, powrot do starszej.
#include <cstring>

#include "ota_zasady.h"
#include "testing.h"

using namespace tablica::fw;

TEST(ota_wersje_nowsza_rowna_starsza_niepoprawna) {
  CHECK(compareBuilds(10, 11) == VersionOrder::kNewer);
  CHECK(compareBuilds(10, 10) == VersionOrder::kSame);
  CHECK(compareBuilds(10, 9) == VersionOrder::kOlder);
  CHECK(compareBuilds(0, 1) == VersionOrder::kNewer);  // program bez numeru (budowa lokalna): kazde wydanie nowsze
  CHECK(compareBuilds(10, 0) == VersionOrder::kInvalid);
  CHECK(compareBuilds(10, -3) == VersionOrder::kInvalid);
  CHECK(compareBuilds(-1, 5) == VersionOrder::kInvalid);
  CHECK(compareBuilds(10, kMaxBuildNumber + 1) == VersionOrder::kInvalid);
}

TEST(ota_numer_z_json) {
  int64_t n = 0;
  CHECK(buildNumberFromJson(42, n) && n == 42);
  CHECK(!buildNumberFromJson(0, n));
  CHECK(!buildNumberFromJson(-5, n));
  CHECK(!buildNumberFromJson(4.5, n));
  CHECK(!buildNumberFromJson(1e12, n));
  const double zero = 0.0;
  CHECK(!buildNumberFromJson(zero / zero, n));  // NaN
}

TEST(ota_zapis_odmowa_gdy_wersja_czeka_na_potwierdzenie) {
  CHECK(decideWrite(false) == WriteVerdict::kAllowed);
  CHECK(decideWrite(true) == WriteVerdict::kRefusedPendingVerify);
  CHECK(decideManualUpload(true, true) == WriteVerdict::kRefusedPendingVerify);  // potwierdzenie nie obchodzi odmowy
  CHECK(decideManualUpload(true, false) == WriteVerdict::kRefusedPendingVerify);
  CHECK(decideManualUpload(false, false) == WriteVerdict::kRefusedNeedsConfirm);
  CHECK(decideManualUpload(false, true) == WriteVerdict::kAllowed);
  CHECK(std::strstr(writeRefusalText(WriteVerdict::kRefusedPendingVerify), "nie została potwierdzona") != nullptr);
  CHECK(std::strstr(writeRefusalText(WriteVerdict::kRefusedPendingVerify), "jedyną znaną dobrą kopię") != nullptr);
  CHECK(writeRefusalText(WriteVerdict::kAllowed)[0] == '\0');
}

TEST(ota_instalacja_tylko_nowsza_starsza_za_potwierdzeniem) {
  CHECK(decideInstall(VersionOrder::kNewer, false) == InstallVerdict::kInstall);
  CHECK(decideInstall(VersionOrder::kSame, false) == InstallVerdict::kUpToDate);
  CHECK(decideInstall(VersionOrder::kSame, true) == InstallVerdict::kUpToDate);  // rownosc nigdy nie instaluje
  CHECK(decideInstall(VersionOrder::kOlder, false) == InstallVerdict::kNeedsDowngradeConfirm);
  CHECK(decideInstall(VersionOrder::kOlder, true) == InstallVerdict::kInstall);
  CHECK(decideInstall(VersionOrder::kInvalid, true) == InstallVerdict::kInvalidVersion);
  CHECK(std::strstr(installText(InstallVerdict::kNeedsDowngradeConfirm), "Zainstaluj starszą wersję") != nullptr);
  CHECK(installText(InstallVerdict::kInstall)[0] == '\0');
}
