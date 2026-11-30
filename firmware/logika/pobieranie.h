#pragma once
// Co zrobić z odpowiedzią GitHuba i kiedy pobrać następny raz (docs/10_prywatne_repo.md).
// Te same przypadki co w sim/web/prywatne.js.
#include <cstdint>

namespace tablica {
namespace fw {

enum class FetchOutcome : uint8_t {
  kNewData = 0,       // 200: nowy plik w treści
  kNotModified = 1,   // 304: plik bez zmian
  kAccessDenied = 2,  // brak tokenu, token odrzucony albo bez dostępu: dane na żółto
  kRetry = 3,         // chwilowy kłopot: sieć, limit zapytań, awaria GitHuba
};

// status: kod HTTP albo wartość <= 0, gdy nie było odpowiedzi. rateRemaining: nagłówek
// x-ratelimit-remaining, -1 gdy go nie było.
FetchOutcome classifyResponse(int status, int rateRemaining);

// Za ile minut następne pobranie. failures: liczba kolejnych nieudanych prób (0 po sukcesie).
// Po chwilowym błędzie 2, 5, 10 minut, potem zwykły odstęp; po odmowie dostępu zwykły odstęp.
int minutesToNextFetch(FetchOutcome outcome, int failures, int regularMinutes);

}  // namespace fw
}  // namespace tablica
