#include "day_screen.h"

#include <cmath>
#include <string>
#include <vector>

#include "../civil_time.h"
#include "../fonts/fonts_gen.h"
#include "../format.h"
#include "../market_clock.h"
#include "../symbols.h"
#include "../text.h"

namespace tablica {
namespace {

constexpr Rgb kFlat = rgb(0x4a4a4a);
constexpr Rgb kFaint = rgb(0x3a3a3a);
constexpr int kTickerY = 55;
constexpr Rgb kBarHead = rgb(0x9fdcff);

// Kolor przyciemniony do ułamka k, zaokrąglany jak w makiecie.
Rgb dimmed(Rgb c, double k) {
  const auto channel = [k](uint8_t v) { return static_cast<uint8_t>(roundHalfUp(v * k)); };
  return {channel(c.r), channel(c.g), channel(c.b)};
}

// Linia w y8 jako pasek minuty: 128 diod to 60 sekund, jasna główka płynie dzięki milisekundom.
void drawMinuteBar(Canvas& frame, int64_t nowMs) {
  const int64_t inMinute = ((nowMs % kMinuteMs) + kMinuteMs) % kMinuteMs;
  const double position = static_cast<double>(inMinute / 1000) / 60 * kWidth +
                          static_cast<double>(inMinute % 1000) / 1000 / 60 * kWidth;
  const int head = static_cast<int>(std::floor(position));
  const double fraction = position - head;
  for (int x = 0; x < kWidth; ++x) {
    Rgb c = x < head ? dimmed(color::kBlue, 0.28) : color::kSep;
    if (x == head) c = dimmed(kBarHead, 1 - fraction * 0.35);
    else if (x == head + 1) c = dimmed(kBarHead, fraction * 0.65);
    else if (x == head - 1) c = dimmed(kBarHead, 0.45);
    frame.set(x, 8, c);
  }
}

// Sekundnik widać tylko w fazie notowań ciągłych.
bool isLive(const BoardData& data, int64_t nowMs) {
  return data.loaded && gpwPhaseAt(data, nowMs) == GpwPhase::kTrading;
}

// Kraje OECD bez PL i USA, w kolejności rotacji (po dwa).
const char* const kRotation[kRotationCountries] = {
    "DE", "GB", "JP", "FR", "IT", "ES", "NL", "CH", "SE", "NO", "DK", "FI", "AT", "BE", "IE", "PT", "GR", "CZ",
    "HU", "SK", "SI", "EE", "LV", "LT", "LU", "CA", "MX", "CL", "CO", "CR", "AU", "NZ", "KR", "IL", "TR", "IS"};

// Liczba miejsc po przecinku w pasku, gdy dane nie mówią inaczej.
int decimalsFor(const TickerItem& item) {
  if (item.decimals >= 0) return item.decimals;
  if (item.name == "EURUSD" || item.name == "EURPLN" || item.name == "USDPLN") return 4;
  if (item.name == "STOXX600") return 1;
  if (item.name == "SREBRO" || item.name == "ROPA") return 2;
  return std::fabs(item.value) >= 1000 ? 0 : 2;
}

std::string shortDate(const DataDate& d) {
  if (d.month == 0) return "--.--";
  return {static_cast<char>('0' + d.day / 10), static_cast<char>('0' + d.day % 10), '.',
          static_cast<char>('0' + d.month / 10), static_cast<char>('0' + d.month % 10)};
}

Rgb changeColor(double change) {
  if (change > kFlatThreshold) return color::kGreen;
  return change < -kFlatThreshold ? color::kRed : color::kGray;
}

void drawHeader(Canvas& frame, int64_t nowMs, const LocalTime& t, const BoardData& data) {
  const int clock = drawText(frame, 0, 0, fmtHm(t.hour * 60 + t.minute), kF5, color::kBlue);

  const char* phase = "ZAMKNIETA";
  Rgb phaseColor = color::kRed;
  switch (gpwPhaseAt(data, nowMs)) {
    case GpwPhase::kPreOpen: phase = "PRZED OTW.", phaseColor = color::kYellow; break;
    case GpwPhase::kTrading: phase = "NOTOWANIA", phaseColor = color::kGreen; break;
    case GpwPhase::kPreClose: phase = "PRZED ZAMK.", phaseColor = color::kYellow; break;
    case GpwPhase::kAfterHours: phase = "DOGRYWKA", phaseColor = color::kYellow; break;
    case GpwPhase::kClosed: break;
  }
  // Przed pierwszym pobraniem nie wiadomo, czy giełda działa.
  if (!data.loaded) phase = "--", phaseColor = color::kGray;
  if (isLive(data, nowMs)) {
    // Bez napisu "GPW": za zegarem sekundy, potem kropka i nazwa fazy.
    const int secondsX = clock + 1;
    drawText(frame, secondsX, 2, fmtSeconds(t.second), kF3, dimmed(color::kBlue, 0.62));
    const int dotX = secondsX + textWidth(":00", kF3) + 5;
    frame.rect(dotX, 2, 3, 3, phaseColor);
    drawText(frame, dotX + 5, 1, phase, kF3, phaseColor);
  } else {
    drawText(frame, 33, 1, "GPW", kF3, color::kGray);
    frame.rect(47, 2, 3, 3, phaseColor);
    drawText(frame, 52, 1, phase, kF3, phaseColor);
  }

  if (!std::isnan(data.weather.temp)) {
    const std::string temp = toFixed(roundHalfUp(data.weather.temp), 0) + "°";
    const int width = textWidth(temp, kF5);
    drawTextRight(frame, 123, 0, temp, kF5, data.accessDenied ? color::kYellow : color::kWhite);
    // Mgłę osobną ikoną pokazuje tylko ekran świąteczny; tu zostaje chmura, jak dotąd.
    drawIcon(frame, 123 - width - 9, 0, data.weather.icon == "fog" ? std::string_view("cloud") : data.weather.icon);
  }
}

void drawRow(Canvas& frame, int y, const char* code, int64_t nowMs, const BoardData& data) {
  const CountryData* c = data.country(code);
  drawFlag(frame, 0, y + 1, code);
  drawText(frame, 9, y, code, kF5, color::kWhite);

  const MarketState market = marketStateAt(c, nowMs);
  frame.rect(22, y + 2, 2, 3,
             market == MarketState::kOpen ? color::kGreen : market == MarketState::kClosed ? color::kRed : kFlat);

  if (c != nullptr && !std::isnan(c->rate)) {
    drawTextRight(frame, 53, y, fmt2(c->rate), kF5,
                  data.accessDenied || hasFailure(data, "STOPA_", code) ? color::kYellow : color::kAmber);
    drawArrow(frame, 55, y + 2, c->rateChange, color::kGreen, color::kRed, kFlat);
  } else {
    drawTextRight(frame, 53, y + 2, "B/D", kF3, color::kGray);
  }

  if (c == nullptr || std::isnan(c->yield)) {
    drawTextRight(frame, 87, y + 2, "B/D", kF3, color::kGray);
    drawTextRight(frame, 127, y + 2, "BRAK 10Y", kF3, kFlat);
    return;
  }
  // Wartość opóźniona albo miesięczna: na żółto, z datą w miejscu strzałki (docs/01_ekrany.md).
  const bool outdated = yieldIsOutdated(data, *c, nowMs);
  if (c->noBenchmark || outdated) {
    drawTextRight(frame, 87, y, fmt2(c->yield), kF5, color::kYellow);
    drawText(frame, 90, y + 2, shortDate(c->yieldDate), kF3, color::kYellow);
    if (c->noBenchmark) {
      drawTextRight(frame, 127, y + 2, "MIES.", kF3, color::kYellow);
    } else {
      drawTextRight(frame, 127, y + 2, fmtSigned(c->yieldChange), kF3, changeColor(c->yieldChange));
    }
    return;
  }
  // Bez dostępu do nowego pliku każda wartość wygląda jak przy awarii źródła: żółta, z datą.
  const bool broken = data.accessDenied || hasFailure(data, "10Y_", code);
  drawTextRight(frame, 87, y, fmt2(c->yield), kF5, broken ? color::kYellow : color::kWhite);
  drawArrow(frame, 89, y + 2, c->yieldChange, color::kGreen, color::kRed, kFlat);
  if (broken) {
    drawTextRight(frame, 127, y + 2, "Z " + shortDate(c->yieldDate), kF3, color::kYellow);
  } else {
    drawTextRight(frame, 127, y, fmtSigned(c->yieldChange), kF5, changeColor(c->yieldChange));
  }
}

// Rysuje cały pasek od kolumny `origin` (może być poza ekranem). Zwraca jego długość.
int drawStrip(Canvas& frame, int origin, const std::vector<Warning>& warnings, const BoardData& data) {
  int x = origin + 2;
  for (const Warning& w : warnings) {
    x += drawText(frame, x, kTickerY, "! " + w.text, kF5, w.failure ? color::kRed : color::kYellow) + 10;
  }
  for (const TickerItem& item : data.ticker) {
    x += drawText(frame, x, kTickerY, item.name, kF5, color::kBlue) + 4;
    const std::string value = std::isnan(item.value) ? "B/D" : toFixed(item.value, decimalsFor(item));
    x += drawText(frame, x, kTickerY, value, kF5,
                  data.accessDenied || hasFailure(data, "PASEK_", item.name) ? color::kYellow : color::kWhite) +
         4;
    if (!std::isnan(item.changePct)) {
      const double pct = item.changePct;
      const Rgb c = pct > 0 ? color::kGreen : pct < 0 ? color::kRed : color::kGray;
      x += drawText(frame, x, kTickerY, fmtSigned(pct) + "%", kF5, c) + 4;
    }
    // Notowanie opóźnione względem rynku: data, z której pochodzi (docs/01_ekrany.md).
    if ((item.delayed || data.accessDenied) && item.date.month != 0) {
      x += drawText(frame, x, kTickerY + 2, "Z " + shortDate(item.date), kF3, color::kYellow) + 4;
    }
    // Rekord: wartość dobiła do zapisanego szczytu (także w ciągu dnia) albo odległość od niego to zero.
    const bool record = (!std::isnan(item.ath) && item.value >= item.ath) ||
                        (!std::isnan(item.fromAthPct) && item.fromAthPct >= 0);
    if (record) {
      frame.set(x + 1, kTickerY + 2, color::kGold);
      frame.rect(x, kTickerY + 3, 3, 1, color::kGold);
      frame.set(x + 1, kTickerY + 4, color::kGold);
      x += 5;
      x += drawText(frame, x, kTickerY + 2, "ATH", kF3, color::kGold) + 4;
    } else if (!std::isnan(item.fromAthPct)) {
      x += drawText(frame, x, kTickerY + 2, "ATH " + fmtSigned(item.fromAthPct, 1) + "%", kF3, color::kGray) + 4;
    }
    frame.set(x + 3, kTickerY + 3, kFaint);
    x += 9;
  }
  return x - origin;
}

void drawTicker(Canvas& frame, int64_t screenMs, const std::vector<Warning>& warnings, const BoardData& data) {
  // Długość paska: próbny przebieg daleko poza ekranem, gdzie nic się nie rysuje.
  constexpr int kOffScreen = 100000;
  const int length = drawStrip(frame, kOffScreen, warnings, data);
  if (length <= 2) return;
  const int64_t elapsed = screenMs > 0 ? screenMs : 0;
  const int offset = static_cast<int>(elapsed % (static_cast<int64_t>(length) * 1000) * kTickerSpeed / 1000 % length);
  for (int origin = -offset; origin < kWidth; origin += length) drawStrip(frame, origin, warnings, data);
}

}  // namespace

bool yieldIsOutdated(const BoardData& data, const CountryData& country, int64_t nowMs) {
  const DataDate& d = country.yieldDate;
  if (d.year == 0) return false;
  const LocalTime today = toWarsaw(data.mock && data.generatedMs != kNoTime ? data.generatedMs : nowMs);
  return weekdaysAfter(daysFromCivil(d.year, d.month, d.day),
                       daysFromCivil(today.year, today.month, today.day)) > kFreshYieldMaxBusinessDays;
}

bool yieldIsFresh(const BoardData& data, const CountryData* country, int64_t nowMs) {
  return country != nullptr && !std::isnan(country->yield) && !country->noBenchmark &&
         !yieldIsOutdated(data, *country, nowMs);
}

std::vector<const char*> countryRotation(const BoardData& data, int64_t nowMs) {
  int weight[kRotationCountries];
  int fresh = 0;
  for (int i = 0; i < kRotationCountries; ++i) {
    const bool is = yieldIsFresh(data, data.country(kRotation[i]), nowMs);
    weight[i] = is ? kFreshRotationWeight : 1;
    fresh += is ? 1 : 0;
  }
  int total = 0;
  for (int& w : weight) {
    if (fresh == 0 || fresh == kRotationCountries) w = 1;
    total += w;
  }
  // Płynna rotacja ważona: w każdym kroku wygrywa kraj z największym "długiem", przy remisie wcześniejszy
  // na liście. Przy równych wagach wychodzi po prostu kolejność z listy.
  int credit[kRotationCountries] = {};
  std::vector<const char*> order;
  order.reserve(static_cast<std::size_t>(total));
  for (int n = 0; n < total; ++n) {
    int best = 0;
    for (int i = 0; i < kRotationCountries; ++i) {
      credit[i] += weight[i];
      if (credit[i] > credit[best]) best = i;
    }
    credit[best] -= total;
    order.push_back(kRotation[best]);
  }
  return order;
}

int countryPairIndex(int dayOfYear, int hour, int pairs) {
  const int index = (dayOfYear * 15 + (hour - 7)) % pairs;
  return index < 0 ? index + pairs : index;
}

void drawDayScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data) {
  const LocalTime t = toWarsaw(nowMs);
  const std::vector<Warning> warnings = activeWarnings(data, nowMs);

  drawHeader(frame, nowMs, t, data);
  if (!warnings.empty()) frame.rect(126, 0, 2, 2, warnings.front().failure ? color::kRed : color::kYellow);
  if (isLive(data, nowMs)) drawMinuteBar(frame, nowMs);
  else frame.rect(0, 8, 128, 1, color::kSep);

  const std::vector<const char*> order = countryRotation(data, nowMs);
  const int count = static_cast<int>(order.size());
  const int pairs = (count + 1) / 2;
  const int pair = countryPairIndex(t.dayOfYear, t.hour, pairs);
  const char* first = order[static_cast<std::size_t>(2 * pair)];
  // Nieparzysta liczba miejsc: ostatnia para domyka się początkiem. Ten sam kraj nie stoi w obu wierszach.
  const char* second = order[static_cast<std::size_t>((2 * pair + 1) % count)];
  if (second == first) second = order[static_cast<std::size_t>((2 * pair + 2) % count)];
  drawTextRight(frame, 53, 10, "STOPA", kF3, color::kGray);
  drawTextRight(frame, 87, 10, "10Y", kF3, color::kGray);
  drawTextRight(frame, 127, 10, "ZM. 1M", kF3, color::kGray);
  drawText(frame, 0, 10, std::to_string(pair + 1) + "/" + std::to_string(pairs), kF3, kFaint);

  const char* rows[4] = {"PL", "US", first, second};
  for (int i = 0; i < 4; ++i) drawRow(frame, 17 + i * 9, rows[i], nowMs, data);

  frame.rect(0, 52, 128, 1, color::kSep);
  drawTicker(frame, screenMs, warnings, data);
}

}  // namespace tablica
