#pragma once
// Alarmy cen dla pozycji paska notowań (C6, docs/21_c6_alarmy_cen.md). Tylko dane, które tablica już ma (dane.json).
// Struktury o stałym rozmiarze, bez alokacji: progi (AlarmConfig, zapis w firmware/logika/alarmy_zapis), stany w pamięci
// roboczej (AlarmState, po restarcie od nowa) i lista banerów do narysowania (AlarmBanners).
#include <cstdint>

#include "data_model.h"

namespace tablica {

constexpr int kAlarmItems = 20;                      // pozycje paska z alarmami
constexpr int kAlarmUpper = 0, kAlarmLower = 1;      // strona progu
constexpr float kAlarmHysteresisPct = 0.5f;          // o tyle procent progu cena musi się cofnąć, żeby alarm się uzbroił
constexpr int64_t kAlarmExpiryMs = 6 * 3600 * 1000;  // po tylu godzinach baner sam znika

// Nazwy jak w dane.json. Numer w tej tabeli jest zapisany w pamięci nieulotnej: nowe nazwy tylko na końcu.
extern const char* const kAlarmNames[kAlarmItems];

struct AlarmThreshold {
  float value[2] = {0, 0};  // [kAlarmUpper], [kAlarmLower]; 0: brak progu
};

struct AlarmConfig {
  AlarmThreshold item[kAlarmItems];
};

enum class AlarmPhase : uint8_t {
  kUnset = 0,      // próg świeżo ustawiony albo po starcie: czeka na wiarygodną cenę
  kArmed = 1,      // gotowy
  kBeyond = 2,     // cena była już za progiem przy ustawieniu: cicho, czeka na cofnięcie
  kTriggered = 3,  // baner widoczny od sinceMs
  kSilenced = 4,   // skasowany ręcznie albo po 6 h: czeka na cofnięcie
};

struct AlarmSide {
  AlarmPhase phase = AlarmPhase::kUnset;
  int64_t sinceMs = 0;
};

struct AlarmQuote {
  double value = 0;
  bool known = false;  // była jakakolwiek cena tej pozycji
  bool stale = true;   // cena niewiarygodna: stara, zamrożona, bez dostępu
  uint8_t decimals = 0;
  uint8_t day = 0, month = 0;  // dzień notowania, 0: bez daty
};

struct AlarmState {
  AlarmSide side[kAlarmItems][2];
  AlarmQuote quote[kAlarmItems];
  int64_t seenGeneratedMs = kNoTime;  // ostatnio oceniony plik
};

struct AlarmBanner {
  uint8_t id = 0;
  bool upper = true;
  bool stale = false;
  uint8_t decimals = 0;
  uint8_t day = 0, month = 0;
  double value = 0;
  float threshold = 0;
  int64_t sinceMs = 0;
};

struct AlarmBanners {
  int count = 0;
  AlarmBanner item[kAlarmItems * 2];
};

// Numer pozycji po nazwie, -1: nazwa spoza tabeli (bez alarmu).
int alarmId(std::string_view name);

// Czy próg jest poprawny: liczba dodatnia, skończona, nie większa niż 1e9; dolny poniżej górnego, gdy są oba.
bool alarmThresholdValid(const AlarmThreshold& threshold);
bool alarmConfigured(const AlarmThreshold& threshold);
int alarmConfiguredCount(const AlarmConfig& config);

// Ustawia progi pozycji (oba zera: usuwa). Zmiana progu zeruje stan pozycji. false: zły numer albo progi.
bool setAlarmThreshold(AlarmConfig& config, AlarmState& state, int id, const AlarmThreshold& threshold);

// Ręczne skasowanie wywołanego alarmu pozycji. false: nic nie było wywołane.
bool silenceAlarm(AlarmState& state, int id);

// Czy cenie można ufać: reguły świeżości paska i kontrola serii.
bool alarmQuoteReliable(const BoardData& data, const TickerItem& item, int64_t nowMs);

// Przelicza stany. Przejścia (wywołanie, uzbrojenie) tylko przy nowym pliku (data.generatedMs) albo dla świeżo
// ustawionego progu; wygasanie po 6 h i oznaczenie starej ceny przy każdym wywołaniu. Można wołać co sekundę.
void evaluateAlarms(const BoardData& data, const AlarmConfig& config, AlarmState& state, int64_t nowMs);

// Wywołane alarmy w kolejności pozycji (górny przed dolnym).
void alarmBanners(const AlarmConfig& config, const AlarmState& state, AlarmBanners& out);

// Liczba pozycji z progami, których ocena stoi, bo cena jest niewiarygodna albo jej nie ma.
int alarmPausedCount(const AlarmConfig& config, const AlarmState& state);

}  // namespace tablica
