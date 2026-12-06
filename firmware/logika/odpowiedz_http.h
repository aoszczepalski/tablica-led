#pragma once
// Zbieranie odpowiedzi HTTP (nagłówki i treść przychodzące kawałkami z esp_http_client) bez rozdrabniania pamięci
// wewnętrznej. Dawniej treść rosła przez append() od pustego napisu, czyli przez kolejne podwajanie pojemności: dla pliku
// 6 KB to ok. 10 realokacji, z których pierwsze 7 (do 1 KB) lądowało w pamięci wewnętrznej, zwalnianych jedna po drugiej
// w trakcie pracy innych zadań. Teraz pojemność jest rezerwowana raz, z nagłówka Content-Length (albo od razu na kFirstReserve),
// czyli jednym blokiem od progu PSRAM (2 KB), a w pamięci wewnętrznej zostają tylko nazwy nagłówków.
// Bez Arduino i ESP-IDF: testy na komputerze (tests/test_pobieranie_pamiec.cpp).
#include <cstddef>
#include <cstdlib>
#include <string>
#include <string_view>

namespace tablica {
namespace fw {

// Rezerwacja, gdy serwer nie podał długości (odpowiedź chunked): jeden blok w PSRAM, potem zwykły wzrost.
constexpr std::size_t kBodyFirstReserve = 8 * 1024;

class BodyCollector {
 public:
  explicit BodyCollector(std::size_t maxBody) : maxBody_(maxBody) {}

  // Nagłówek odpowiedzi (nazwa bez rozróżniania wielkości liter). Zapamiętuje ETag, pozostały limit zapytań i długość.
  void header(std::string_view key, std::string_view value) {
    if (equalsNoCase(key, "etag")) etag.assign(value.data(), value.size());
    else if (equalsNoCase(key, "x-ratelimit-remaining")) rateRemaining = toInt(value);
    else if (equalsNoCase(key, "content-length")) {
      const long length = toInt(value);
      if (length > 0 && static_cast<std::size_t>(length) <= maxBody_) {
        body.reserve(static_cast<std::size_t>(length));
        reserved_ = true;
      }
      else if (length > 0) tooLong = true;  // zapowiedziana treść ponad limit: nie zbieramy jej wcale
    }
  }

  // Kawałek treści. Ponad limit: zapamiętujemy tylko, że za długa (treść zostaje to, co już zebrano).
  void data(const char* bytes, std::size_t length) {
    if (tooLong || bytes == nullptr) return;
    if (body.size() + length > maxBody_) {
      tooLong = true;
      return;
    }
    if (!reserved_ && length != 0) {
      reserved_ = true;
      const std::size_t first = maxBody_ < kBodyFirstReserve ? maxBody_ : kBodyFirstReserve;
      body.reserve(first > length ? first : length);
    }
    body.append(bytes, length);
  }

  std::string body;
  std::string etag;
  int rateRemaining = -1;
  bool tooLong = false;

 private:
  static bool equalsNoCase(std::string_view a, std::string_view lower) {
    if (a.size() != lower.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
      char c = a[i];
      if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
      if (c != lower[i]) return false;
    }
    return true;
  }
  static int toInt(std::string_view text) {
    int value = 0;
    bool any = false;
    for (const char c : text) {
      if (c == ' ' && !any) continue;
      if (c < '0' || c > '9') break;
      any = true;
      if (value > 100000000) break;
      value = value * 10 + (c - '0');
    }
    return any ? value : -1;
  }
  std::size_t maxBody_;
  bool reserved_ = false;  // pojemność treści już zarezerwowana (z Content-Length albo przy pierwszym kawałku)
};

}  // namespace fw
}  // namespace tablica
