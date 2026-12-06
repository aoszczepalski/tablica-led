#include "ota_zasady.h"

namespace tablica {
namespace fw {

bool buildNumberFromJson(double value, int64_t& out) {
  if (!(value >= 1.0) || value > static_cast<double>(kMaxBuildNumber)) return false;  // także NaN
  const int64_t whole = static_cast<int64_t>(value);
  if (static_cast<double>(whole) != value) return false;
  out = whole;
  return true;
}

VersionOrder compareBuilds(int64_t current, int64_t offered) {
  if (offered < 1 || offered > kMaxBuildNumber || current < 0 || current > kMaxBuildNumber) return VersionOrder::kInvalid;
  if (current == 0) return VersionOrder::kNewer;
  if (offered > current) return VersionOrder::kNewer;
  return offered == current ? VersionOrder::kSame : VersionOrder::kOlder;
}

WriteVerdict decideWrite(bool runningPendingVerify) {
  return runningPendingVerify ? WriteVerdict::kRefusedPendingVerify : WriteVerdict::kAllowed;
}

WriteVerdict decideManualUpload(bool runningPendingVerify, bool confirmed) {
  if (runningPendingVerify) return WriteVerdict::kRefusedPendingVerify;
  return confirmed ? WriteVerdict::kAllowed : WriteVerdict::kRefusedNeedsConfirm;
}

InstallVerdict decideInstall(VersionOrder order, bool downgradeConfirmed) {
  switch (order) {
    case VersionOrder::kNewer: return InstallVerdict::kInstall;
    case VersionOrder::kSame: return InstallVerdict::kUpToDate;
    case VersionOrder::kOlder: return downgradeConfirmed ? InstallVerdict::kInstall : InstallVerdict::kNeedsDowngradeConfirm;
    case VersionOrder::kInvalid: break;
  }
  return InstallVerdict::kInvalidVersion;
}

const char* writeRefusalText(WriteVerdict verdict) {
  switch (verdict) {
    case WriteVerdict::kAllowed: return "";
    case WriteVerdict::kRefusedPendingVerify:
      return "Bieżąca wersja jeszcze nie została potwierdzona. Zapis nadpisałby jedyną znaną dobrą kopię. "
             "Poczekaj kilka minut po starcie albo uruchom ponownie.";
    case WriteVerdict::kRefusedNeedsConfirm:
      return "Wersja wgrywanego pliku jest nieznana, więc trzeba zaznaczyć potwierdzenie przy polu pliku. "
             "Nic nie zostało zapisane.";
  }
  return "";
}

const char* installText(InstallVerdict verdict) {
  switch (verdict) {
    case InstallVerdict::kInstall: return "";
    case InstallVerdict::kUpToDate: return "Masz najnowszą wersję.";
    case InstallVerdict::kNeedsDowngradeConfirm:
      return "Wersja w internecie jest starsza od zainstalowanej. Nic nie zostało zmienione. Powrót do starszej wersji "
             "jest możliwy tylko przyciskiem \"Zainstaluj starszą wersję\" z zaznaczonym potwierdzeniem.";
    case InstallVerdict::kInvalidVersion:
      return "Opis wydania w internecie nie ma poprawnego numeru, więc nie da się porównać wersji. Nic nie zostało zmienione.";
  }
  return "";
}

}  // namespace fw
}  // namespace tablica
