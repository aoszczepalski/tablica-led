#include "alarms.h"

#include <cmath>

#include "civil_time.h"
#include "screens/day_screen.h"

namespace tablica {

const char* const kAlarmNames[kAlarmItems] = {"SPX",    "NASDAQ", "STOXX600", "NIKKEI", "KOSPI",  "WIG",    "WIG20",
                                              "MWIG40", "SWIG80", "DAX",      "MDAX",   "BTC",    "ETH",    "EURUSD",
                                              "EURPLN", "USDPLN", "GBPPLN",   "ZLOTO",  "SREBRO", "ROPA"};

namespace {

constexpr float kThresholdMax = 1e9f;

bool oneValid(float v) { return v == 0 || (std::isfinite(v) && v > 0 && v <= kThresholdMax); }

// Czy cena osiągnęła próg (równość też).
bool reached(int side, float value, float threshold) {
  return side == kAlarmUpper ? value >= threshold : value <= threshold;
}

// Czy cena cofnęła się za próg o histerezę.
bool retreated(int side, float value, float threshold) {
  const float margin = threshold * (kAlarmHysteresisPct / 100.0f);
  return side == kAlarmUpper ? value < threshold - margin : value > threshold + margin;
}

const TickerItem* findItem(const BoardData& data, int id) {
  for (const TickerItem& item : data.ticker) {
    if (item.name == kAlarmNames[id]) return &item;
  }
  return nullptr;
}

}  // namespace

int alarmId(std::string_view name) {
  for (int i = 0; i < kAlarmItems; ++i) {
    if (name == kAlarmNames[i]) return i;
  }
  return -1;
}

bool alarmThresholdValid(const AlarmThreshold& threshold) {
  const float upper = threshold.value[kAlarmUpper], lower = threshold.value[kAlarmLower];
  return oneValid(upper) && oneValid(lower) && (upper == 0 || lower == 0 || lower < upper);
}

bool alarmConfigured(const AlarmThreshold& threshold) {
  return threshold.value[kAlarmUpper] > 0 || threshold.value[kAlarmLower] > 0;
}

int alarmConfiguredCount(const AlarmConfig& config) {
  int count = 0;
  for (const AlarmThreshold& t : config.item) count += alarmConfigured(t) ? 1 : 0;
  return count;
}

bool setAlarmThreshold(AlarmConfig& config, AlarmState& state, int id, const AlarmThreshold& threshold) {
  if (id < 0 || id >= kAlarmItems || !alarmThresholdValid(threshold)) return false;
  AlarmThreshold& current = config.item[id];
  const bool changed = current.value[0] != threshold.value[0] || current.value[1] != threshold.value[1];
  current = threshold;
  if (changed) state.side[id][0] = state.side[id][1] = AlarmSide();
  return true;
}

bool silenceAlarm(AlarmState& state, int id) {
  if (id < 0 || id >= kAlarmItems) return false;
  bool any = false;
  for (AlarmSide& side : state.side[id]) {
    if (side.phase != AlarmPhase::kTriggered) continue;
    side.phase = AlarmPhase::kSilenced;
    any = true;
  }
  return any;
}

bool alarmQuoteReliable(const BoardData& data, const TickerItem& item, int64_t nowMs) {
  if (std::isnan(item.value) || item.delayed || data.accessDenied) return false;
  for (const SeriesNote& note : data.seriesNotes) {
    if (note.name == item.name) return false;
  }
  if (hasFailure(data, "PASEK_", item.name)) return false;
  if (data.mock) return true;  // dane przykładowe nie starzeją się (symulator)
  if (data.generatedMs == kNoTime) return false;
  if (nowMs - data.generatedMs > kStaleAfterHours * 60 * kMinuteMs && toWarsaw(nowMs).weekday < 5) return false;
  return tickerPriceIsCurrent(data, item, nowMs);
}

void evaluateAlarms(const BoardData& data, const AlarmConfig& config, AlarmState& state, int64_t nowMs) {
  const bool newFile = data.generatedMs != kNoTime && data.generatedMs != state.seenGeneratedMs;
  if (newFile) state.seenGeneratedMs = data.generatedMs;
  for (int id = 0; id < kAlarmItems; ++id) {
    const TickerItem* item = findItem(data, id);
    AlarmQuote& quote = state.quote[id];
    bool reliable = false;
    if (item != nullptr && !std::isnan(item->value)) {
      reliable = alarmQuoteReliable(data, *item, nowMs);
      quote.value = item->value;
      quote.known = true;
      quote.decimals = static_cast<uint8_t>(tickerDecimals(*item));
      quote.day = static_cast<uint8_t>(item->date.day);
      quote.month = static_cast<uint8_t>(item->date.month);
    }
    quote.stale = !reliable;
    for (int s = 0; s < 2; ++s) {
      AlarmSide& side = state.side[id][s];
      const float threshold = config.item[id].value[s];
      if (!(threshold > 0)) {
        side = AlarmSide();
        continue;
      }
      // 6 godzin liczy się od wywołania także wtedy, gdy dane przestały przychodzić.
      if (side.phase == AlarmPhase::kTriggered && nowMs - side.sinceMs >= kAlarmExpiryMs) side.phase = AlarmPhase::kSilenced;
      if (!reliable || (!newFile && side.phase != AlarmPhase::kUnset)) continue;
      const float value = static_cast<float>(quote.value);  // porównanie w precyzji progu (równość działa)
      switch (side.phase) {
        case AlarmPhase::kUnset:
          side.phase = reached(s, value, threshold) ? AlarmPhase::kBeyond : AlarmPhase::kArmed;
          break;
        case AlarmPhase::kArmed:
          if (reached(s, value, threshold)) {
            side.phase = AlarmPhase::kTriggered;
            side.sinceMs = nowMs;
          }
          break;
        case AlarmPhase::kBeyond:
        case AlarmPhase::kTriggered:
        case AlarmPhase::kSilenced:
          if (retreated(s, value, threshold)) side.phase = AlarmPhase::kArmed;
          break;
      }
    }
  }
}

void alarmBanners(const AlarmConfig& config, const AlarmState& state, AlarmBanners& out) {
  out.count = 0;
  for (int id = 0; id < kAlarmItems; ++id) {
    for (int s = 0; s < 2; ++s) {
      const AlarmSide& side = state.side[id][s];
      if (side.phase != AlarmPhase::kTriggered || !(config.item[id].value[s] > 0)) continue;
      const AlarmQuote& quote = state.quote[id];
      AlarmBanner& banner = out.item[out.count++];
      banner.id = static_cast<uint8_t>(id);
      banner.upper = s == kAlarmUpper;
      banner.stale = quote.stale;
      banner.decimals = quote.decimals;
      banner.day = quote.day;
      banner.month = quote.month;
      banner.value = quote.value;
      banner.threshold = config.item[id].value[s];
      banner.sinceMs = side.sinceMs;
    }
  }
}

int alarmPausedCount(const AlarmConfig& config, const AlarmState& state) {
  int count = 0;
  for (int id = 0; id < kAlarmItems; ++id) count += alarmConfigured(config.item[id]) && state.quote[id].stale ? 1 : 0;
  return count;
}

}  // namespace tablica
