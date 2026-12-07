#pragma once
// Własny napis i odliczania w firmware (C5, docs/20_c5_napis_odliczanie.md): polecenia z pilota, zapis w pamięci
// nieulotnej i pola /api/stan. Bez Arduino i bez alokacji (bufory na stosie), testowane na komputerze
// (tests/test_napis.cpp, tests/test_wytrzymalosc.cpp).
//
// Zapis w pamięci nieulotnej, dwa klucze, każdy z sumą CRC16 (jak plan doby, big endian):
//   "napis":  wersja (1), kolor, długość, znaki, CRC16: najwyżej 45 B
//   "odlicz": wersja (1), liczba wpisów, wpisy {numer, kolor, flagi (bit 0: w pasku), dzień int32 LE, długość nazwy,
//             nazwa}, CRC16: najwyżej 76 B
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "custom_content.h"

namespace tablica {
namespace fw {

constexpr size_t kTextBlobMax = 3 + kCustomTextMax + 2;
constexpr size_t kCountdownBlobMax = 2 + kCountdownSlots * (8 + kCountdownNameMax) + 2;

// Zwraca długość zapisu, 0 gdy nie ma czego zapisać (wołający kasuje wtedy klucz) albo bufor za mały.
size_t encodeTextBlob(const CustomText& text, uint8_t* out, size_t cap);
size_t encodeCountdownBlob(const CustomContent& content, uint8_t* out, size_t cap);
// false: uszkodzony albo niepoprawny zapis; `out` zostaje bez zmian.
bool decodeTextBlob(const uint8_t* data, size_t size, CustomText& out);
bool decodeCountdownBlob(const uint8_t* data, size_t size, CustomContent& out);

// Wartość parametru z napisu zapytania ("c=napis&t=A%20B"), z odkodowaniem %XX ('+' zostaje plusem: strona koduje
// encodeURIComponent). Zwraca długość zapisaną do out (z zerem na końcu) albo -1: brak parametru, za długi, zły kod.
int queryValue(std::string_view query, std::string_view key, char* out, size_t cap);
// Liczba całkowita z parametru; brak parametru daje fallback, zły zapis false.
bool queryNumber(std::string_view query, std::string_view key, long long fallback, long long& out);

enum class ContentChange : uint8_t {
  kNotMine,     // to nie jest polecenie napisu ani odliczania
  kText,        // zmienił się napis (zapisać "napis")
  kCountdowns,  // zmieniły się odliczania (zapisać "odlicz")
  kError,       // złe polecenie, treść bez zmian, powód w `error`
};
// Polecenia: napis (t, kol), napiskasuj, odlicz (n, t, d=RRRRMMDD, kol, pasek), odliczkasuj (n). Tekst musi być już
// znormalizowany przez telefon (core/text_input): tablica normalizuje jeszcze raz i odrzuca różnicę.
ContentChange applyContentCommand(std::string_view query, int64_t nowMs, CustomContent& content, const char*& error);

// Pola /api/stan: ,"napis":"...","napisKol":0,"napisPasek":0,"odl":[{"n":0,"t":"..","d":20261224,"k":0,"p":1,"dni":17}]
// Odliczania, które minęły, nie są podawane (ich miejsce jest wolne).
void appendContentStatus(std::string& out, const CustomContent& content, int64_t stripUntilMs, int64_t nowMs);

}  // namespace fw
}  // namespace tablica
