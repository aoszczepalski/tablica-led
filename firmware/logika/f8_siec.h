#pragma once
// Zasady sieciowe ekranu F8 (docs/F8_warszawa.md, punkty 6 i 7), bez Arduino i testowane na
// komputerze: kiedy pytać o samoloty, kiedy o trasę, co pamiętać i kiedy przestać.
#include <cstddef>
#include <cstdint>

#include "f8_traffic.h"

namespace tablica {
namespace fw {

constexpr const char* kF8MainUrl = "https://opendata.adsb.fi/api/v3/lat/52.215/lon/21.025/dist/12";
constexpr const char* kF8SpareUrl = "https://api.airplanes.live/v2/point/52.215/21.025/12";
constexpr const char* kF8RouteUrl = "https://api.adsbdb.com/v0/callsign/";
constexpr int kF8PollSeconds = 10;
constexpr std::size_t kF8MaxReply = 64 * 1024;
// Pamięć wewnętrzna potrzebna do otwarcia połączenia TLS z samolotami (jedno połączenie kosztuje ok. 18 KB, 
// docs/11_odpornosc.md, 5b). Liczy się BIEŻĄCA wolna pamięć i największy wolny blok, nie minimum od startu:
// minimum nigdy nie rośnie, więc dawny próg 30 KB wobec minimum 27-28 KB wyłączał F8 na stałe (audyt C-01).
constexpr std::size_t kF8MinFreeInternal = 36 * 1024;   // bieżąca wolna pamięć wewnętrzna
constexpr std::size_t kF8MinBlockInternal = 20 * 1024;  // największy wolny blok
constexpr int64_t kF8TrialMs = 5 * 60 * 1000;          // próba z portalu

// Czy wolno teraz otworzyć nowe połączenie z samolotami. Gdy nie: nie otwierać, spróbować za chwilę
// (pamięć wraca po zakończeniu pobierania danych), bez trwałego wyłączania F8. Przy już otwartym połączeniu
// nie sprawdzać: jego bufory są już zajęte, więc wolna pamięć jest o koszt połączenia mniejsza.
inline bool f8MemoryAllowsConnect(std::size_t freeNow, std::size_t largestBlock) {
  return freeNow >= kF8MinFreeInternal && largestBlock >= kF8MinBlockInternal;
}

// Zapytania o samoloty w czasie jednego pokazu. Nigdy częściej niż co 10 s, także po błędzie.
class F8PollPlan {
 public:
  void beginShow(int64_t nowMs);
  bool due(int64_t nowMs) const { return !stopped_ && nowMs >= nextMs_; }
  // status: kod HTTP albo <= 0, gdy nie było odpowiedzi; usable: odpowiedź dała się wczytać.
  // startedMs: chwila wysłania zapytania.
  void result(int status, bool usable, int64_t startedMs);
  bool stopped() const { return stopped_; }    // 403: koniec zapytań do końca pokazu
  bool spare() const { return spare_; }        // przełączeni na airplanes.live
  int64_t nextMs() const { return nextMs_; }

 private:
  int64_t nextMs_ = 0;
  int networkErrors_ = 0;
  int pauses_ = 0;
  bool stopped_ = false;
  bool spare_ = false;
};

// Trasy w pamięci (nigdy we flashu): 128 znaków, ważne 6 godzin, także odpowiedź "brak".
class F8RouteCache {
 public:
  static constexpr int kSize = 128;
  static constexpr int64_t kValidMs = 6LL * 60 * 60 * 1000;
  void store(const char* callsign, const F8Route* route, int64_t nowMs);  // route == nullptr: brak
  bool known(const char* callsign, int64_t nowMs) const;                   // nie trzeba pytać
  bool find(const char* callsign, int64_t nowMs, F8Route& out) const;

 private:
  struct Entry {
    char callsign[kF8CallSize] = {};
    F8Route route;
    int64_t storedMs = 0;
    bool used = false, found = false;
  };
  Entry entries_[kSize];
};

// Limit zapytań o trasy: najwyżej jedno na 3 s i 40 na godzinę.
class F8RouteBudget {
 public:
  static constexpr int kPerHour = 40;
  static constexpr int64_t kGapMs = 3000, kHourMs = 60LL * 60 * 1000;
  bool mayAsk(int64_t nowMs) const;
  void asked(int64_t nowMs);
  void stop() { stopped_ = true; }  // 403 albo 429 z bazy tras: do końca pokazu
  void beginShow() { stopped_ = false; }

 private:
  int64_t times_[kPerHour] = {};
  int next_ = 0, count_ = 0;
  int64_t last_ = 0;
  bool stopped_ = false;
};

// Znak bezpieczny do wstawienia w adres: tylko litery i cyfry.
bool f8SafeCallsign(const char* callsign);

// Licznik użytkowników WiFi: włącza pierwszy, wyłącza ostatni.
class WifiUsers {
 public:
  bool add() { return ++count_ == 1; }                          // true: trzeba włączyć
  bool remove() { return count_ > 0 && --count_ == 0; }         // true: można wyłączyć
  int count() const { return count_; }

 private:
  int count_ = 0;
};

}  // namespace fw
}  // namespace tablica
