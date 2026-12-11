#include "pobieranie.h"

#include <cstdio>

#include "calendar_data.h"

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

const char* outcomeLabel(FetchOutcome outcome) {
  switch (outcome) {
    case FetchOutcome::kNewData: return "nowy plik";
    case FetchOutcome::kNotModified: return "bez zmian (norma)";
    case FetchOutcome::kAccessDenied: return "ODMOWA";
    case FetchOutcome::kRetry: return "BLAD";
  }
  return "BLAD";
}

int minutesToNextFetch(FetchOutcome outcome, int failures, int regularMinutes) {
  if (outcome != FetchOutcome::kRetry) return regularMinutes;
  const int quick = failures <= 1 ? 2 : failures == 2 ? 5 : 10;
  return failures <= 3 && quick < regularMinutes ? quick : regularMinutes;
}

int minutesToNextFetchNearOpens(int regularMinutes, int64_t nowMs, const BoardData& data) {
  static const char* const kTickerMarkets[] = {"PL", "DE", "US", "JP", "KR"};
  constexpr int64_t kMinute = 60 * 1000;
  int minutes = regularMinutes;
  for (const char* code : kTickerMarkets) {
    for (const CountryData& country : data.countries) {
      if (country.code != code) continue;
      for (const Interval& session : country.sessions) {
        if (session.startMs <= nowMs && nowMs < session.startMs + kOpenWindowMinutes * kMinute) {
          if (minutes > kOpenFetchMinutes) minutes = kOpenFetchMinutes;
        } else if (session.startMs > nowMs) {
          const int64_t target = session.startMs + kOpenFirstFetchMinutes * kMinute;
          const int until = static_cast<int>((target - nowMs + kMinute - 1) / kMinute);
          if (until < minutes) minutes = until;
        }
      }
    }
  }
  // Chwile z pliku (cena albo rentowność robi się szara lub żółta): nowa wartość powinna się wtedy pojawić, więc
  // tablica pyta o plik tuż przed nimi i krótko po nich: fixingi NBP i EBC, publikacje rentowności, otwarcia z kontraktami.
  const auto consider = [&](int64_t at) {
    if (at == kNoTime) return;
    const int64_t start = at - kEventLeadMinutes * kMinute;
    if (start <= nowMs && nowMs < at + kOpenWindowMinutes * kMinute) {
      if (minutes > kOpenFetchMinutes) minutes = kOpenFetchMinutes;
    } else if (start > nowMs) {
      const int until = static_cast<int>((start - nowMs + kMinute - 1) / kMinute);
      if (until < minutes) minutes = until;
    }
  };
  for (const TickerItem& item : data.ticker) consider(item.greyFromMs);
  for (const CountryData& country : data.countries) {
    consider(country.yieldGreyFromMs);
    consider(country.yieldYellowFromMs);
  }
  // Decyzje banków centralnych z kalendarz.json (rodzaj bank, ważność 2-3, z godziną): ta sama reguła okna. Bez wczytanego
  // kalendarza albo bez godziny zdarzenia nic się nie zmienia. Okna z różnych źródeł się nie sumują: wynik to minimum.
  if (data.calendar != nullptr) {
    for (const CalEvent& e : data.calendar->events) {
      if (e.bank && !e.session && e.importance >= kBankDecisionMinImportance) consider(e.utcMs);
    }
  }
  return minutes < 1 ? 1 : minutes;
}

std::string describeFetchFailure(const FetchFailure& f, const char* errorName, const std::string& snippet) {
  std::string out;
  char buffer[48];
  if (f.status > 0) {
    std::snprintf(buffer, sizeof buffer, "HTTP %d", f.status);
    out = buffer;
    std::string clean;
    for (const char c : snippet) {
      if (c >= 0x20 && c < 0x7f && c != '"' && c != '\\') clean += c;
      if (clean.size() >= 100) break;
    }
    if (!clean.empty()) out += " (odpowiedź: " + clean + ")";
  } else {
    std::snprintf(buffer, sizeof buffer, "0x%X", static_cast<unsigned>(f.error));
    out = std::string("brak odpowiedzi: ") + (errorName != nullptr ? errorName : "?") + " (" + buffer + ")";
    if (f.errnoValue != 0) {
      std::snprintf(buffer, sizeof buffer, ", errno %d", f.errnoValue);
      out += buffer;
    }
  }
  std::snprintf(buffer, sizeof buffer, "%u", static_cast<unsigned>(f.freeInternal / 1024));
  out += std::string("; pamięć wewnętrzna wolna ") + buffer + " KB";
  std::snprintf(buffer, sizeof buffer, "%u", static_cast<unsigned>(f.largestInternal / 1024));
  out += std::string(", największy blok ") + buffer + " KB";
  if (f.status <= 0 && f.largestInternal < kTlsRecordBytes) {
    out += ". Możliwy brak pamięci na TLS (największy wolny blok mniejszy niż bufor rekordu TLS ok. 16,6 KB)";
  }
  return out;
}

std::string describeHeapTrace(const FetchTrace& t) {
  if (!t.valid) return "jeszcze nie było pobrania";
  char buffer[200];
  const long cost = (static_cast<long>(t.before.freeBytes) - static_cast<long>(t.during.freeBytes)) / 1024;
  const long kept = (static_cast<long>(t.before.freeBytes) - static_cast<long>(t.after.freeBytes)) / 1024;
  const uint32_t least = t.during.minEver < t.after.minEver ? t.during.minEver : t.after.minEver;
  std::snprintf(buffer, sizeof buffer,
                "przed %u KB (blok %u KB), w trakcie %u KB (blok %u KB, koszt połączenia %ld KB), po zwolnieniu %u KB "
                "(%s %ld KB), najmniej od startu %u KB",
                static_cast<unsigned>(t.before.freeBytes / 1024), static_cast<unsigned>(t.before.largestBlock / 1024),
                static_cast<unsigned>(t.during.freeBytes / 1024), static_cast<unsigned>(t.during.largestBlock / 1024), cost,
                static_cast<unsigned>(t.after.freeBytes / 1024), kept > 0 ? "nie oddano" : "oddano więcej o",
                kept > 0 ? kept : -kept, static_cast<unsigned>(least / 1024));
  return buffer;
}

}  // namespace fw
}  // namespace tablica
