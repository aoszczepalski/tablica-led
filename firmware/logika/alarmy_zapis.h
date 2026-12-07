#pragma once
// Alarmy cen w firmware (C6, docs/21_c6_alarmy_cen.md): polecenia z pilota, zapis progów w pamięci nieulotnej,
// GET /api/alarmy i pola /api/stan. Bez Arduino i bez alokacji (odpowiedzi do zarezerwowanego napisu), testowane na
// komputerze (tests/test_alarmy.cpp, tests/test_wytrzymalosc.cpp).
//
// Zapis w pamięci nieulotnej, klucz "alarmy": wersja (1), liczba wpisów, 2 B zapasu, wpisy po 10 B {numer pozycji,
// flagi (bit 0: górny, bit 1: dolny), próg górny float LE, próg dolny float LE}, CRC16 big endian. Najwyżej 206 B.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "alarms.h"

namespace tablica {
namespace fw {

constexpr size_t kAlarmBlobMax = 4 + kAlarmItems * 10 + 2;
constexpr size_t kAlarmJsonCapacity = 4096;  // odpowiedź GET /api/alarmy (od 2 KB w górę: w PSRAM)

// Zwraca długość zapisu, 0 gdy nie ma żadnego progu (wołający kasuje klucz) albo bufor za mały.
size_t encodeAlarmBlob(const AlarmConfig& config, uint8_t* out, size_t cap);
// false: uszkodzony albo niepoprawny zapis; `out` zostaje bez zmian.
bool decodeAlarmBlob(const uint8_t* data, size_t size, AlarmConfig& out);

// Liczba dodatnia zapisana z kropką ("4.2", "100000"), bez znaku, wykładnika i ustawień językowych. Pusty napis daje 0
// (brak progu). false: coś innego.
bool parseThreshold(std::string_view text, float& out);

enum class AlarmCommand : uint8_t {
  kNotMine,  // to nie jest polecenie alarmów
  kDone,     // wykonane tylko w pamięci roboczej
  kSave,     // wykonane, zapisać progi
  kError,    // złe polecenie, nic się nie zmieniło, powód w `error`
};
// Polecenia: alarm (n, g, d, zap=1 zapisuje), alarmkasuj (n), alarmusun (n, zapisuje).
AlarmCommand applyAlarmCommand(std::string_view query, AlarmConfig& config, AlarmState& state, const char*& error);

// GET /api/alarmy: {"p":[{"n":11,"g":100000,"d":null,"sg":1,"sd":0,"og":"14:05","od":""}],
// "ceny":[[wartość,miejsca,stara,"dd.mm"], ... 20 pozycji]}. Pisze do out (bez zmiany pojemności po rezerwacji).
void alarmsJsonInto(std::string& out, const AlarmConfig& config, const AlarmState& state);

// To, co idzie do /api/stan: tylko wywołane alarmy i dwie liczby.
struct AlarmStatus {
  uint8_t configured = 0;
  uint8_t paused = 0;
  uint8_t count = 0;
  struct Entry {
    uint8_t id = 0;
    bool upper = true;
    bool stale = false;
    uint16_t minute = 0;  // godzina wywołania w Warszawie, minuty od północy
  } item[kAlarmItems];  // najwyżej jeden wpis na pozycję (limit rozmiaru stanu)
};
// Gdy oba progi pozycji są wywołane naraz (progi bliżej niż histereza), do stanu idzie później wywołany; kasowanie
// i tak obejmuje oba.
void fillAlarmStatus(const AlarmConfig& config, const AlarmState& state, AlarmStatus& out);
// ,"alarmN":2,"alarmW":0,"alarmy":[{"n":11,"k":1,"od":"14:05","st":0}]   (k: 1 próg górny, 0 dolny)
void appendAlarmStatus(std::string& out, const AlarmStatus& status);

}  // namespace fw
}  // namespace tablica
