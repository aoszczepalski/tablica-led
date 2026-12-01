#include "f8_siec.h"

#include <cstring>

namespace tablica {
namespace fw {

void F8PollPlan::beginShow(int64_t nowMs) {
  *this = F8PollPlan();
  nextMs_ = nowMs;
}

void F8PollPlan::result(int status, bool usable, int64_t startedMs) {
  const int64_t regular = startedMs + kF8PollSeconds * 1000;
  if (status == 200 && usable) {
    networkErrors_ = pauses_ = 0;
    nextMs_ = regular;
    return;
  }
  if (status == 403) {  // możliwa blokada adresu: nie pogarszać
    stopped_ = true;
    return;
  }
  if (status <= 0 || status == 200) {  // sieć albo urwana czy zła odpowiedź
    ++networkErrors_;
    if (networkErrors_ >= 3 && !spare_) {
      spare_ = true;
      networkErrors_ = pauses_ = 0;
      nextMs_ = regular;
      return;
    }
    if (networkErrors_ < 3) {
      nextMs_ = regular;
      return;
    }
  }
  // 429, 5xx, inne odmowy (liczą się do blokady) i powtarzające się błędy zapasu:
  // 30, 60, 120, ... najwyżej 600 s.
  const int seconds = pauses_ >= 5 ? 600 : 30 << pauses_;
  ++pauses_;
  nextMs_ = startedMs + seconds * 1000LL;
}

void F8RouteCache::store(const char* callsign, const F8Route* route, int64_t nowMs) {
  Entry* slot = &entries_[0];
  for (Entry& e : entries_) {
    if (e.used && std::strcmp(e.callsign, callsign) == 0) {
      slot = &e;
      break;
    }
    if (!e.used) {
      if (slot->used) slot = &e;
    } else if (slot->used && e.storedMs < slot->storedMs) {
      slot = &e;  // najstarszy
    }
  }
  std::strncpy(slot->callsign, callsign, kF8CallSize - 1);
  slot->callsign[kF8CallSize - 1] = 0;
  slot->route = route != nullptr ? *route : F8Route();
  slot->found = route != nullptr;
  slot->storedMs = nowMs;
  slot->used = true;
}

bool F8RouteCache::known(const char* callsign, int64_t nowMs) const {
  for (const Entry& e : entries_) {
    if (e.used && std::strcmp(e.callsign, callsign) == 0) return nowMs - e.storedMs < kValidMs;
  }
  return false;
}

bool F8RouteCache::find(const char* callsign, int64_t nowMs, F8Route& out) const {
  for (const Entry& e : entries_) {
    if (e.used && std::strcmp(e.callsign, callsign) == 0) {
      if (!e.found || nowMs - e.storedMs >= kValidMs) return false;
      out = e.route;
      return true;
    }
  }
  return false;
}

bool F8RouteBudget::mayAsk(int64_t nowMs) const {
  if (stopped_ || (count_ > 0 && nowMs - last_ < kGapMs)) return false;
  // Pełna pamięć czasów: wolno dopiero, gdy najstarsze zapytanie wypadło z godziny.
  return count_ < kPerHour || nowMs - times_[next_] >= kHourMs;
}

void F8RouteBudget::asked(int64_t nowMs) {
  times_[next_] = nowMs;
  next_ = (next_ + 1) % kPerHour;
  if (count_ < kPerHour) ++count_;
  last_ = nowMs;
}

bool f8SafeCallsign(const char* callsign) {
  if (callsign == nullptr || callsign[0] == 0) return false;
  for (const char* p = callsign; *p != 0; ++p) {
    if (!((*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9'))) return false;
  }
  return std::strlen(callsign) < kF8CallSize;
}

}  // namespace fw
}  // namespace tablica
