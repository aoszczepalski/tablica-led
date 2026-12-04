#pragma once
// Fazy sesji GPW i otwarcie giełd, wyłącznie z przedziałów UTC zapisanych w danych.
#include <cstdint>

#include "data_model.h"

namespace tablica {

// kClosed także w dni wolne i poza zakresem danych.
GpwPhase gpwPhaseAt(const BoardData& data, int64_t nowMs);

// Transakcje pakietowe GPW (gpw.pl, "Block trades"), czas warszawski, tylko w dni sesyjne GPW (te, w których plik ma
// fazy sesji), w weekendy i święta oba wyłączone. B: akcje i kontrakty indeksowe 8:30-17:20, FX: kontrakty walutowe
// 8:45-10:30. Początek włącznie, koniec wyłącznie.
constexpr int kBlockTradesStartMin = 8 * 60 + 30;
constexpr int kBlockTradesEndMin = 17 * 60 + 20;
constexpr int kBlockTradesFxStartMin = 8 * 60 + 45;
constexpr int kBlockTradesFxEndMin = 10 * 60 + 30;
bool gpwSessionDay(const BoardData& data, int64_t nowMs);
bool gpwBlockTradesOpen(const BoardData& data, int64_t nowMs, bool fx);

enum class MarketState : uint8_t {
  kUnknown = 0,  // brak kalendarza tej giełdy
  kOpen,
  kClosed,
};

MarketState marketStateAt(const CountryData* country, int64_t nowMs);

}  // namespace tablica
