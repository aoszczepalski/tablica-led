#pragma once
// Co zrobić z odpowiedzią GitHuba i kiedy pobrać następny raz (docs/10_prywatne_repo.md).
// Te same przypadki co w sim/web/prywatne.js.
#include <cstdint>
#include <string>

#include "data_model.h"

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

// Wynik pobrania słowami do dziennika w Diagnostyce (zamiast numeru, który 10.12.2026 wzięto za błąd: 304 to norma).
const char* outcomeLabel(FetchOutcome outcome);

// Za ile minut następne pobranie. failures: liczba kolejnych nieudanych prób (0 po sukcesie).
// Po chwilowym błędzie 2, 5, 10 minut, potem zwykły odstęp; po odmowie dostępu zwykły odstęp.
int minutesToNextFetch(FetchOutcome outcome, int failures, int regularMinutes);

// Zwykły odstęp skrócony wokół otwarć rynków z paska notowań (GPW, Xetra, USA, Tokio, Seul; godziny z kalendarza w
// pliku danych). Automat odświeża dane po otwarciu rynku (pipeline/okna_otwarcia.py), więc tablica w pierwszych
// kOpenWindowMinutes minutach po otwarciu pyta co kOpenFetchMinutes minut, a przed otwarciem budzi się
// na kOpenFirstFetchMinutes minut po nim. Poza oknami zwraca regularMinutes bez zmian. Wynik co najmniej 1.
constexpr int kOpenWindowMinutes = 35;
constexpr int kOpenFetchMinutes = 5;
constexpr int kOpenFirstFetchMinutes = 3;
// Terminy z pliku (szara i żółta od chwili, fixingi i publikacje rentowności): okno od kEventLeadMinutes przed nimi
// do kOpenWindowMinutes po nich, w nim pytanie co kOpenFetchMinutes minut; wcześniej budzenie na początek okna.
constexpr int kEventLeadMinutes = 5;
// Do tego dochodzą decyzje banków centralnych z kalendarz.json (data.calendar, zdarzenia rodzaju bank, ważność co najmniej
// kBankDecisionMinImportance, z godziną): okno -5 do +35 minut jak wyżej. Bez kalendarza brak tych okien.
constexpr int kBankDecisionMinImportance = 2;
int minutesToNextFetchNearOpens(int regularMinutes, int64_t nowMs, const BoardData& data);

// Przyczyna nieudanego pobrania (Diagnostyka w pilocie i dziennik). status: kod HTTP albo <= 0 bez odpowiedzi.
struct FetchFailure {
  int status = 0;
  int error = 0;                 // esp_err_t z esp_http_client_perform (0 = bez błędu biblioteki)
  int errnoValue = 0;            // esp_http_client_get_errno
  uint32_t freeInternal = 0;     // wolna pamięć wewnętrzna w chwili błędu
  uint32_t largestInternal = 0;  // największy wolny blok pamięci wewnętrznej w chwili błędu
};

// Bufor rekordu TLS w mbedTLS ma do ok. 16,6 KB: bez tak dużego wolnego bloku handshake może się nie udać.
constexpr uint32_t kTlsRecordBytes = 16700;

// Jedno zdanie po polsku: kod HTTP albo nazwa i numer błędu, początek odpowiedzi serwera przy HTTP (bez
// tokenu: odpowiedź GitHuba go nie zawiera), pamięć w chwili błędu i podpowiedź o pamięci.
// errorName: nazwa esp_err_t (esp_err_to_name), snippet: początek treści odpowiedzi (może być pusty).
std::string describeFetchFailure(const FetchFailure& failure, const char* errorName, const std::string& snippet);

// Zrzut pamięci wewnętrznej w jednym punkcie pobierania (heap_caps).
struct HeapSample {
  uint32_t freeBytes = 0;
  uint32_t largestBlock = 0;
  uint32_t minEver = 0;  // najmniejsza wolna od startu
};

// Ślad jednego pobrania: przed, tuż po wymianie danych (połączenie TLS jeszcze otwarte, bufory zajęte),
// po zwolnieniu klienta HTTP/TLS. Różnica "przed" minus "w trakcie" to koszt połączenia, "po" minus "przed"
// to to, czego klient nie oddał (powinno być blisko zera).
struct FetchTrace {
  bool valid = false;
  HeapSample before, during, after;
};

// Jedno zdanie dla Diagnostyki, np. "przed 31 KB, w trakcie 9 KB (koszt 22 KB), po 30 KB (nie oddano 1 KB), najmniej od startu 3 KB".
std::string describeHeapTrace(const FetchTrace& trace);

}  // namespace fw
}  // namespace tablica
