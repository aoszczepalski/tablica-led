#pragma once
// "Test po wgraniu" (sekcja Diagnostyka pilota): odpowiedź GET /api/samotest. Same liczby o pamięci, buforze stanu,
// gniazdach i połączeniach plus wersja i czas od startu. Bez PIN-u, tokenów, nazw sieci i adresów: strona wkleja te
// pola do wyniku, który właściciel kopiuje i wysyła dalej. Pod osobnym adresem, więc /api/stan nie rośnie.
// Ten sam kod składa odpowiedź na tablicy, w symulatorze i w teście. Bez alokacji. Ocenę liczy strona (samotest.js).
#include <cstddef>
#include <cstdint>

namespace tablica {
namespace fw {

constexpr size_t kSelfTestJsonCapacity = 512;  // bufor na stosie zadania serwera

struct SelfTestSample {
  uint32_t freeInternal = 0;      // wolna pamięć wewnętrzna teraz (B)
  uint32_t largestBlock = 0;      // największy wolny blok wewnętrzny teraz (B)
  uint32_t minFreeInternal = 0;   // najmniej wolnej od startu (B)
  uint32_t bufferCapacity = 0;    // bufor odpowiedzi /api/stan: pojemność (B)
  uint32_t bufferChanges = 0;     // ile razy pojemność się zmieniła od startu
  uint32_t bufferPeak = 0;        // największa odpowiedź stanu od startu (B)
  uint32_t bufferBuilds = 0;      // zbudowane odpowiedzi stanu od startu
  uint32_t openSockets = 0;       // otwarte połączenia klientów teraz
  uint32_t peakSockets = 0;       // najwięcej naraz od startu
  uint32_t closedByClient = 0;    // zamknięcia od startu: telefon pierwszy
  uint32_t closedByServer = 0;    // tablica pierwsza (TIME_WAIT po jej stronie)
  uint32_t closedOther = 0;       // reset albo błąd
  uint32_t requests = 0;          // zapytania obsłużone od startu (z tym)
  int64_t uptimeS = 0;
  uint32_t bootId = 0;            // losowy numer uruchomienia: inny numer to restart
  const char* version = "";       // znaki spoza liter, cyfr, kropki, myślnika i podkreślenia są pomijane
  const char* resetReason = "";   // jak wyżej, ze spacjami i nawiasami
  bool simulated = false;
};

// Zapisuje JSON do `out`. Zwraca długość albo 0, gdy bufor za mały (wtedy `out` jest pusty).
size_t selfTestJson(char* out, size_t capacity, const SelfTestSample& s);

}  // namespace fw
}  // namespace tablica
