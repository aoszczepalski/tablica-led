#pragma once
// Fazy sesji GPW i otwarcie giełd, wyłącznie z przedziałów UTC zapisanych w danych.
#include <cstdint>

#include "data_model.h"

namespace tablica {

// kClosed także w dni wolne i poza zakresem danych.
GpwPhase gpwPhaseAt(const BoardData& data, int64_t nowMs);

enum class MarketState : uint8_t {
  kUnknown = 0,  // brak kalendarza tej giełdy
  kOpen,
  kClosed,
};

MarketState marketStateAt(const CountryData* country, int64_t nowMs);

}  // namespace tablica
