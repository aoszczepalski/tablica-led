#include "pobieranie.h"

namespace tablica {
namespace fw {

FetchOutcome classifyResponse(int status, int rateRemaining) {
  if (status == 200) return FetchOutcome::kNewData;
  if (status == 304) return FetchOutcome::kNotModified;
  if (status == 401 || status == 404) return FetchOutcome::kAccessDenied;
  // 403 przy wyczerpanym limicie zapytań nie ma nic wspólnego z tokenem.
  if (status == 403 && rateRemaining != 0) return FetchOutcome::kAccessDenied;
  return FetchOutcome::kRetry;
}

int minutesToNextFetch(FetchOutcome outcome, int failures, int regularMinutes) {
  if (outcome != FetchOutcome::kRetry) return regularMinutes;
  const int quick = failures <= 1 ? 2 : failures == 2 ? 5 : 10;
  return failures <= 3 && quick < regularMinutes ? quick : regularMinutes;
}

}  // namespace fw
}  // namespace tablica
