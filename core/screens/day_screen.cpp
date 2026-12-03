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
  if (item.name == "EURUSD" || item.name == "EURPLN" || item.name == "USDPLN" || item.name == "GBPPLN") return 4;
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

uint32_t hash3(uint32_t a, uint32_t b, uint32_t c) {
  uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ (c + 0x165667B1u) * 0xC2B2AE35u;
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  h ^= h >> 12;
  h *= 0x297A2D39u;
  h ^= h >> 15;
  return h;
}

Rgb lerp(const Rgb& a, const Rgb& b, int part256) {
  const auto mix = [part256](int x, int y) { return static_cast<uint8_t>((x * (256 - part256) + y * part256) / 256); };
  return Rgb{mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
}

// Płonący napis ATH (rekord): każda dioda liter zmienia kolor losowo co 80-120 ms w palecie płomienia,
// nad literami (wiersze 53-54) pojawiają się i gasną iskry. Wszystko liczone z czasu ekranu i numeru pozycji
// paska, więc jest powtarzalne (testy, symulator), a płomień trzyma się liter, gdy pasek się przesuwa.
constexpr Rgb kFlameGold = rgb(0xffd23f);
constexpr Rgb kFlameOrange = rgb(0xff8a1a);
constexpr Rgb kFlameWhite = rgb(0xfff3b0);
constexpr Rgb kFlameDeep = rgb(0xe05a00);

Rgb flameColor(uint32_t item, int dx, int dy, int64_t ms) {
  const uint32_t id = static_cast<uint32_t>(dy * 64 + dx);
  const int64_t period = 80 + hash3(item, id, 1) % 41;  // 80-120 ms osobno dla każdej diody
  const int64_t phase = hash3(item, id, 2) % static_cast<uint32_t>(period);
  const uint32_t bucket = static_cast<uint32_t>((ms + phase) / period);
  const uint32_t roll = hash3(item * 31 + id, bucket, 3) % 100;
  if (roll < 38) return kFlameGold;
  if (roll < 74) return kFlameOrange;
  if (roll < 96) return kFlameWhite;
  return kFlameDeep;  // rzadko
}

void drawFlamingAth(Canvas& frame, int x, int y, int width, uint32_t item, int64_t ms) {
  for (int dy = 0; dy < 5; ++dy) {
    for (int dx = 0; dx < width; ++dx) {
      const int px = x + dx, py = y + dy;
      if (px < 0 || px >= kWidth) continue;
      if (frame.get(px, py) == color::kGold) frame.set(px, py, flameColor(item, dx, dy, ms));
    }
  }
  // Iskry: trzy niezależne tory, każdy żyje 600 ms w cyklu 900 ms; unoszą się z wiersza 54 do 53 i gasną.
  for (int channel = 0; channel < 3; ++channel) {
    const int64_t shifted = ms + channel * 300;
    const int64_t cycle = shifted / 900;
    const int64_t age = shifted % 900;
    const uint32_t h = hash3(static_cast<uint32_t>(item) * 7u + static_cast<uint32_t>(channel), static_cast<uint32_t>(cycle), 11u);
    if (h % 100 >= 65 || age >= 600) continue;
    const int px = x + static_cast<int>((h >> 8) % static_cast<uint32_t>(width > 0 ? width : 1));
    const int row = age < 300 ? 54 : 53;
    const int fade = static_cast<int>(age * 256 / 600);
    const Rgb spark = lerp(kFlameWhite, kFlameDeep, fade);
    const Rgb dim = lerp(spark, Rgb{0, 0, 0}, fade / 2);
    if (px >= 0 && px < kWidth) frame.set(px, row, dim);
    if ((h >> 16) % 3 == 0 && px + 1 < kWidth) frame.set(px + 1, row, lerp(dim, Rgb{0, 0, 0}, 90));  // druga dioda
  }
}

struct ChangeColumn {
  char letter;
  double TickerItem::*value;
  int decimals;  // M i W z jednym miejscem (krótszy pasek), D z dwoma
};

// Rysuje cały pasek od kolumny `origin` (może być poza ekranem). Zwraca jego długość.
int drawStrip(Canvas& frame, int origin, const std::vector<Warning>& warnings, const BoardData& data,
              int64_t screenMs) {
  int x = origin + 2;
  for (const Warning& w : warnings) {
    x += drawText(frame, x, kTickerY, "! " + w.text, kF5, w.failure ? color::kRed : color::kYellow) + 10;
  }
  uint32_t index = 0;
  for (const TickerItem& item : data.ticker) {
    ++index;
    x += drawText(frame, x, kTickerY, item.name, kF5, color::kBlue) + 4;
    const std::string value = std::isnan(item.value) ? "B/D" : toFixed(item.value, decimalsFor(item));
    x += drawText(frame, x, kTickerY, value, kF5,
                  data.accessDenied || hasFailure(data, "PASEK_", item.name) ? color::kYellow : color::kWhite) +
         4;
    // Wariant A: trzy zmiany w kolejności M, W, D: litera (mała, szara), 2 diody odstępu, zmiana ze znakiem i %.
    static const ChangeColumn columns[3] = {
        {'M', &TickerItem::changePct1m, 1}, {'W', &TickerItem::changePct1w, 1}, {'D', &TickerItem::changePct, 2}};
    for (const ChangeColumn& column : columns) {
      const double pct = item.*(column.value);
      if (std::isnan(pct)) continue;
      const char letter[2] = {column.letter, 0};
      x += drawText(frame, x, kTickerY + 2, letter, kF3, color::kGray) + 2;
      const Rgb c = pct > 0 ? color::kGreen : pct < 0 ? color::kRed : color::kGray;
      x += drawText(frame, x, kTickerY, fmtSigned(pct, column.decimals) + "%", kF5, c) + 4;
    }
    // Notowanie opóźnione względem rynku: data, z której pochodzi (docs/01_ekrany.md).
    if ((item.delayed || data.accessDenied) && item.date.month != 0) {
      x += drawText(frame, x, kTickerY + 2, "Z " + shortDate(item.date), kF3, color::kYellow) + 4;
    }
    // Rekord: wartość dobiła do zapisanego szczytu (także w ciągu dnia) albo odległość od niego to zero.
    const bool record = (!std::isnan(item.ath) && item.value >= item.ath) ||
                        (!std::isnan(item.fromAthPct) && item.fromAthPct >= 0);
    if (record) {
      // Gwiazdka pulsuje między złotem a gorącą bielą (okres 1,2 s).
      const int pulse = static_cast<int>(128 + 127 * std::sin(static_cast<double>(screenMs) * 2 * 3.14159265358979323846 / 1200.0));
      const Rgb star = lerp(color::kGold, kFlameWhite, pulse);
      frame.set(x + 1, kTickerY + 2, star);
      frame.rect(x, kTickerY + 3, 3, 1, star);
      frame.set(x + 1, kTickerY + 4, star);
      x += 5;
      const int width = drawText(frame, x, kTickerY + 2, "ATH", kF3, color::kGold);
      drawFlamingAth(frame, x, kTickerY + 2, width, index, screenMs);
      x += width + 4;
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
  const int length = drawStrip(frame, kOffScreen, warnings, data, 0);
  if (length <= 2) return;
  const int64_t elapsed = screenMs > 0 ? screenMs : 0;
  const int offset = static_cast<int>(elapsed % (static_cast<int64_t>(length) * 1000) * kTickerSpeed / 1000 % length);
  for (int origin = -offset; origin < kWidth; origin += length) drawStrip(frame, origin, warnings, data, elapsed);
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

namespace {
// Prosty, przenośny generator (splitmix64): to samo ziarno daje ten sam wynik na tablicy i w symulatorze.
uint64_t splitmix(uint64_t& state) {
  state += 0x9E3779B97F4A7C15ull;
  uint64_t z = state;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

// Losuje indeks z wagami, pomijając kraje z listy wykluczonych (-1 pomijane jako puste miejsce).
int pickWeighted(const int64_t (&weight)[kRotationCountries], uint64_t& rng, const int (&skip)[6]) {
  const auto skipped = [&](int i) {
    for (int s : skip) {
      if (s == i) return true;
    }
    return false;
  };
  int64_t total = 0;
  for (int i = 0; i < kRotationCountries; ++i) total += skipped(i) ? 0 : weight[i];
  int64_t r = static_cast<int64_t>(splitmix(rng) % static_cast<uint64_t>(total));
  for (int i = 0; i < kRotationCountries; ++i) {
    if (skipped(i)) continue;
    if (r < weight[i]) return i;
    r -= weight[i];
  }
  return 0;
}

struct RotationState {
  const BoardData* data;
  bool fresh[kRotationCountries];
  int64_t lastShown[kRotationCountries];
};

void weightsAt(const RotationState& st, int64_t t, int64_t (&weight)[kRotationCountries]) {
  const int64_t slotMs = t * kRotationSlotMs;
  for (int i = 0; i < kRotationCountries; ++i) {
    int64_t w = 1 + (t - st.lastShown[i]);
    if (st.fresh[i]) w *= kFreshRotationWeight;
    const CountryData* c = st.data->country(kRotation[i]);
    const bool arrived = c != nullptr && c->yieldNewMs != kNoTime && slotMs >= c->yieldNewMs &&
                         slotMs - c->yieldNewMs < kNewDataBoostMs;
    if (arrived && t - st.lastShown[i] >= kBoostAbsentSlots) w *= kNewDataBoost;
    weight[i] = w;
  }
}

// Wybór pary na godzinę t: pierwszy nie powtarza poprzedniej zmiany, drugi nie powtarza ani pierwszego, ani jej.
// `avoid` to dodatkowe wykluczenia (para następnej epoki, patrz niżej).
void pickPair(const RotationState& st, int64_t t, const int (&prev)[2], const int (&avoid)[2], int (&out)[2]) {
  int64_t weight[kRotationCountries];
  weightsAt(st, t, weight);
  uint64_t rng = static_cast<uint64_t>(t) * 0x2545F4914F6CDD1Dull + 12345;
  const int firstSkip[6] = {prev[0], prev[1], avoid[0], avoid[1], -1, -1};
  out[0] = pickWeighted(weight, rng, firstSkip);
  const int secondSkip[6] = {out[0], prev[0], prev[1], avoid[0], avoid[1], -1};
  out[1] = pickWeighted(weight, rng, secondSkip);
}
}  // namespace

// Rotacja liczona bez zapamiętanego stanu, ale spójnie z godziny na godzinę: czas dzieli się na epoki po
// kRotationReplaySlots godzin. Każda epoka zaczyna od równych wag i odtwarza swój przebieg od początku do
// bieżącej godziny. Żeby na styku epok nie powtórzyć kraju, ostatnia godzina epoki omija parę, która
// otwiera następną epokę (tę da się policzyć niezależnie, bo następna epoka zaczyna od równych wag).
RotationPair rotationPair(const BoardData& data, int64_t nowMs) {
  const int64_t slot = nowMs / kRotationSlotMs;
  const int64_t epochStart = slot - slot % kRotationReplaySlots;
  const int64_t epochLast = epochStart + kRotationReplaySlots - 1;
  RotationState st;
  st.data = &data;
  for (int i = 0; i < kRotationCountries; ++i) st.fresh[i] = yieldIsFresh(data, data.country(kRotation[i]), nowMs);

  const auto reset = [&](int64_t start) {
    for (int64_t& l : st.lastShown) l = start - kRotationReplaySlots;
  };
  const int none[2] = {-1, -1};
  int nextOpening[2] = {-1, -1};
  if (slot == epochLast) {
    reset(epochLast + 1);
    pickPair(st, epochLast + 1, none, none, nextOpening);
  }
  reset(epochStart);
  int prev[2] = {-1, -1};
  int cur[2] = {0, 1};
  for (int64_t t = epochStart; t <= slot; ++t) {
    pickPair(st, t, prev, t == epochLast ? nextOpening : none, cur);
    st.lastShown[cur[0]] = t;
    st.lastShown[cur[1]] = t;
    prev[0] = cur[0];
    prev[1] = cur[1];
  }
  RotationPair pair;
  pair.first = kRotation[cur[0]];
  pair.second = kRotation[cur[1]];
  return pair;
}

void drawDayScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data) {
  const LocalTime t = toWarsaw(nowMs);
  const std::vector<Warning> warnings = activeWarnings(data, nowMs);

  drawHeader(frame, nowMs, t, data);
  if (!warnings.empty()) frame.rect(126, 0, 2, 2, warnings.front().failure ? color::kRed : color::kYellow);
  if (isLive(data, nowMs)) drawMinuteBar(frame, nowMs);
  else frame.rect(0, 8, 128, 1, color::kSep);

  const RotationPair pair = rotationPair(data, nowMs);
  drawTextRight(frame, 53, 10, "STOPA", kF3, color::kGray);
  // Data z dniem tygodnia (jak na F5) w miejscu dawnego licznika; bez dnia tygodnia, gdy zbliża się do STOPA (min 2 diody odstępu).
  {
    static const char* const weekdays[7] = {"PN", "WT", "SR", "CZ", "PT", "SB", "ND"};
    const std::string dm = std::string{static_cast<char>('0' + t.day / 10), static_cast<char>('0' + t.day % 10), '.',
                                       static_cast<char>('0' + t.month / 10), static_cast<char>('0' + t.month % 10)};
    const std::string full = std::string(weekdays[t.weekday]) + " " + dm;
    const int limit = 53 - textWidth("STOPA", kF3) + 1 - 2;
    drawText(frame, 0, 10, textWidth(full, kF3) <= limit ? full : dm, kF3, color::kGray);
  }
  drawTextRight(frame, 87, 10, "10Y", kF3, color::kGray);
  drawTextRight(frame, 127, 10, "ZM. 1M", kF3, color::kGray);

  const char* rows[4] = {"PL", "US", pair.first, pair.second};
  for (int i = 0; i < 4; ++i) drawRow(frame, 17 + i * 9, rows[i], nowMs, data);

  frame.rect(0, 52, 128, 1, color::kSep);
  drawTicker(frame, screenMs, warnings, data);
}

}  // namespace tablica
