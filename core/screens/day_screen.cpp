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
#include "alarm_banner.h"
#include "text_screen.h"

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
void drawMinuteBar(Canvas& frame, int64_t nowMs, double dim) {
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
    frame.set(x, 8, dim < 1 ? dimmed(c, dim) : c);
  }
}

// Jasność sekundnika i paska minuty poza notowaniami ciągłymi (1 = jak w NOTOWANIA, 0,7 = przygaszone o 30 %).
double gOffSessionDim = 1.0;

// Faza notowań ciągłych (sekundnik i pasek wyglądają wtedy w pełnych kolorach).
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

// Kolory zmian na czas jednego rysowania ekranu (ustawia drawDayScreen z Settings::changePalette; rysowanie jest
// jednowątkowe). Domyślnie zielony i czerwony; paleta 1: cyjan i pomarańcz.
constexpr Rgb kChangeUpAlt = rgb(0x8ff0ff);
constexpr Rgb kChangeDownAlt = rgb(0xff8a1a);
Rgb gChangeUp = color::kGreen;
Rgb gChangeDown = color::kRed;

Rgb changeColor(double change) {
  if (change > kFlatThreshold) return gChangeUp;
  return change < -kFlatThreshold ? gChangeDown : color::kGray;
}

}  // namespace

int dayWeatherIconX(const BoardData& data) {
  if (std::isnan(data.weather.temp)) return 100;
  return 123 - textWidth(toFixed(roundHalfUp(data.weather.temp), 0) + "°", kF5) - 9;
}

namespace {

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
  if (!data.loaded) phase = "--", phaseColor = color::kBeige;
  // Sekundnik i faza zawsze w tym samym miejscu (bez napisu "GPW"): za zegarem sekundy, potem kropka i nazwa fazy.
  const double dim = isLive(data, nowMs) ? 1.0 : gOffSessionDim;
  const int secondsX = clock + 1;
  drawText(frame, secondsX, 2, fmtSeconds(t.second), kF3, dimmed(color::kBlue, 0.62 * dim));
  const int dotX = secondsX + textWidth(":00", kF3) + 5;
  frame.rect(dotX, 2, 3, 3, phaseColor);
  const int phaseEnd = dotX + 5 + drawText(frame, dotX + 5, 1, phase, kF3, phaseColor);
  // Transakcje pakietowe GPW: B (akcje i kontrakty indeksowe) i FX (kontrakty walutowe), jasnoniebieski gdy trwają.
  const Rgb blockOn = rgb(0x5ab4ff), blockOff = rgb(0x3a3a3a);
  // Odstęp 2 diody od napisu fazy i między znacznikami; gdy przy najdłuższym napisie ("PRZED ZAMK.") i szerokiej
  // temperaturze zabraknie miejsca przed ikoną pogody, odstęp między B i FX spada do 1 diody.
  const int bX = phaseEnd + 2;
  const int bW = textWidth("B", kF3), fxW = textWidth("FX", kF3);
  const int innerGap = bX + bW + 2 + fxW <= dayWeatherIconX(data) - 1 ? 2 : 1;
  drawText(frame, bX, 1, "B", kF3, gpwBlockTradesOpen(data, nowMs, false) ? blockOn : blockOff);
  drawText(frame, bX + bW + innerGap, 1, "FX", kF3, gpwBlockTradesOpen(data, nowMs, true) ? blockOn : blockOff);

  if (!std::isnan(data.weather.temp)) {
    const std::string temp = toFixed(roundHalfUp(data.weather.temp), 0) + "°";
    drawTextRight(frame, 123, 0, temp, kF5, data.accessDenied ? color::kYellow : color::kWhite);
    // Mgłę osobną ikoną pokazuje tylko ekran świąteczny; tu zostaje chmura, jak dotąd.
    drawIcon(frame, dayWeatherIconX(data), 0, data.weather.icon == "fog" ? std::string_view("cloud") : data.weather.icon);
  }
}

// Stan giełdy kropką 3x3 (x do x+2, y do y+2), czytelny także bez koloru (docs/01_ekrany.md, kolory dla daltonisty):
// otwarta: pełny kwadrat (zielony), zamknięta: krzyżyk (czerwony), brak kalendarza: kreska w środku (szara).
void drawMarketMark(Canvas& frame, int x, int y, MarketState state) {
  if (state == MarketState::kOpen) {
    frame.rect(x, y, 3, 3, color::kGreen);
  } else if (state == MarketState::kClosed) {
    frame.set(x, y, color::kRed);
    frame.set(x + 2, y, color::kRed);
    frame.set(x + 1, y + 1, color::kRed);
    frame.set(x, y + 2, color::kRed);
    frame.set(x + 2, y + 2, color::kRed);
  } else {
    frame.rect(x, y + 1, 3, 1, kFlat);
  }
}

void drawRow(Canvas& frame, int y, const char* code, int64_t nowMs, const BoardData& data) {
  const CountryData* c = data.country(code);
  drawFlag(frame, 0, y + 1, code);
  drawText(frame, 9, y, code, kF5, color::kWhite);

  const MarketState market = marketStateAt(c, nowMs);
  drawMarketMark(frame, 22, y + 2, market);

  if (c != nullptr && !std::isnan(c->rate)) {
    drawTextRight(frame, 53, y, fmt2(c->rate), kF5,
                  data.accessDenied || hasFailure(data, "STOPA_", code) ? color::kYellow : color::kAmber);
    drawArrow(frame, 55, y + 2, c->rateChange, gChangeUp, gChangeDown, kFlat);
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
    // Kraje miesięczne (bez dziennego benchmarku) pokazują zmianę za ostatni miesiąc, jak opóźnione.
    drawTextRight(frame, 127, y + 2, fmtSigned(c->yieldChange), kF3, changeColor(c->yieldChange));
    return;
  }
  // Bez dostępu do nowego pliku każda wartość wygląda jak przy awarii źródła: żółta, z datą.
  const bool broken = data.accessDenied || hasFailure(data, "10Y_", code);
  const Rgb valueColor = broken ? color::kYellow : yieldIsBehind(data, *c, nowMs) ? color::kWarmGray : color::kWhite;
  drawTextRight(frame, 87, y, fmt2(c->yield), kF5, valueColor);
  drawArrow(frame, 89, y + 2, c->yieldChange, gChangeUp, gChangeDown, kFlat);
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

// Płonący napis ATH (rekord). Litery to żar: każda dioda zmienia kolor losowo co 60-90 ms (złoto, pomarańcz,
// biel w środku liter). Nad literami (wiersze 52-56, nachodzą na linię SEP) płoną języki ognia z prostej
// symulacji: wiersz źródłowy pod literami, ciepło idzie w górę, losowo gaśnie i przesuwa się w bok. Wyżej
// lecą iskry. Rysunek jest bezstanowy: symulacja z kilku ostatnich kroków (70 ms) liczy się od zera z
// hashów czasu ekranu i numeru pozycji paska, więc jest powtarzalna (testy, symulator, tablica) i trzyma
// się liter, gdy pasek się przesuwa.
constexpr Rgb kFlameGold = rgb(0xffd23f);
constexpr Rgb kFlameOrange = rgb(0xff8a1a);
constexpr Rgb kFlameWhite = rgb(0xfff3b0);
constexpr Rgb kFlameDeep = rgb(0xe05a00);

constexpr int kFlameRows = 5;        // wiersze y56 (r=0) do y52 (r=4)
constexpr int kFlameStepMs = 70;
constexpr int kFlameHistory = 7;     // tyle kroków wstecz wystarcza, by ciepło dotarło na szczyt
constexpr int kFlameMaxCols = 24;

// Kolor ognia dla ciepła 0-255: białożółty, złoto, pomarańcz, ciemna czerwień, zgaśnięcie (nie rysuje).
bool flameHeatColor(int heat, Rgb& out) {
  if (heat < 28) return false;
  if (heat < 70) out = rgb(0x5a0c00);
  else if (heat < 110) out = rgb(0xa51e00);
  else if (heat < 150) out = rgb(0xe05a00);
  else if (heat < 190) out = rgb(0xff8a1a);
  else if (heat < 225) out = rgb(0xffd23f);
  else out = rgb(0xfff3b0);
  return true;
}

Rgb emberColor(uint32_t item, int dx, int dy, int64_t ms) {
  const uint32_t id = static_cast<uint32_t>(dy * 64 + dx);
  const int64_t period = 60 + hash3(item, id, 1) % 31;  // 60-90 ms osobno dla każdej diody
  const int64_t phase = hash3(item, id, 2) % static_cast<uint32_t>(period);
  const uint32_t bucket = static_cast<uint32_t>((ms + phase) / period);
  const uint32_t roll = hash3(item * 31 + id, bucket, 3) % 100;
  const int whiteChance = dy >= 1 && dy <= 3 ? 34 : 12;  // biel w środku liter
  if (roll < static_cast<uint32_t>(whiteChance)) return kFlameWhite;
  if (roll < static_cast<uint32_t>(whiteChance + 34)) return kFlameGold;
  if (roll < 92) return kFlameOrange;
  return kFlameDeep;
}

bool isBackground(const Rgb& c) { return c == Rgb{0, 0, 0} || c == color::kSep; }

void drawFlamingAth(Canvas& frame, int x, int y, int width, uint32_t item, int64_t ms) {
  // Które kolumny mają literę (maska przed zamianą na żar): źródło ognia.
  bool letter[kFlameMaxCols] = {};
  const int cols = width + 2 < kFlameMaxCols ? width + 2 : kFlameMaxCols;  // jedna dioda zapasu z każdej strony
  for (int dy = 0; dy < 5; ++dy) {
    for (int dx = 0; dx < width; ++dx) {
      const int px = x + dx, py = y + dy;
      if (px < 0 || px >= kWidth) continue;
      if (frame.get(px, py) == color::kGold) {
        frame.set(px, py, emberColor(item, dx, dy, ms));
        if (dx + 1 < kFlameMaxCols) letter[dx + 1] = true;
      }
    }
  }

  // Symulacja ognia: wiersz źródłowy (pod r=0) to litery; w każdym kroku ciepło z wiersza niżej przesuwa się
  // o -1, 0 albo +1 w bok i traci 15-45 %.
  int heat[kFlameRows][kFlameMaxCols] = {};
  const int64_t last = ms / kFlameStepMs;
  for (int64_t step = last - kFlameHistory + 1; step <= last; ++step) {
    const uint32_t s = static_cast<uint32_t>(step);
    int next[kFlameRows][kFlameMaxCols] = {};
    for (int c = 0; c < cols; ++c) {
      for (int r = 0; r < kFlameRows; ++r) {
        const uint32_t h = hash3(item * 977u + static_cast<uint32_t>(c), s * 8u + static_cast<uint32_t>(r), 21u);
        int below;
        if (r == 0) {
          below = letter[c] ? 215 + static_cast<int>(h % 41) : (c > 0 && letter[c - 1]) || (c + 1 < cols && letter[c + 1]) ? 90 : 0;
        } else {
          const int from = c + static_cast<int>((h >> 4) % 3) - 1;
          below = from >= 0 && from < cols ? heat[r - 1][from] : 0;
        }
        const int decay = 15 + static_cast<int>((h >> 8) % 31);  // procent
        next[r][c] = below * (100 - decay) / 100;
        if (r > 0 && (h >> 16) % 11 == 0) next[r][c] = 0;      // losowe zgaśnięcie języka
      }
    }
    for (int r = 0; r < kFlameRows; ++r) {
      for (int c = 0; c < cols; ++c) heat[r][c] = next[r][c];
    }
  }
  for (int r = 0; r < kFlameRows; ++r) {
    for (int c = 0; c < cols; ++c) {
      Rgb out;
      const int px = x + c - 1, py = 56 - r;
      if (px < 0 || px >= kWidth || !flameHeatColor(heat[r][c], out)) continue;
      if (isBackground(frame.get(px, py))) frame.set(px, py, out);
    }
  }

  // Iskry: trzy niezależne tory, każdy w cyklu 1500 ms; iskra rusza z wiersza 56, wznosi się co 110 ms o wiersz
  // (do y47), mruga na boki i gaśnie. Rysowana tylko na pustym tle, żeby nie psuć napisów.
  for (int channel = 0; channel < 3; ++channel) {
    const int64_t shifted = ms + channel * 500;
    const int64_t cycle = shifted / 1500;
    const int64_t age = shifted % 1500;
    const uint32_t h = hash3(item * 7u + static_cast<uint32_t>(channel), static_cast<uint32_t>(cycle), 11u);
    if (h % 100 >= 55 || age >= 1100) continue;
    const int life = static_cast<int>(age * 256 / 1100);
    const int px = x + static_cast<int>((h >> 8) % static_cast<uint32_t>(width > 0 ? width : 1)) +
                   static_cast<int>(age / 330 % 2) * (static_cast<int>((h >> 20) % 3) - 1);
    const int py = 56 - static_cast<int>(age / 110);
    const Rgb spark = lerp(kFlameWhite, Rgb{0x90, 0x20, 0x00}, life);
    if (px >= 0 && px < kWidth && py >= 47 && isBackground(frame.get(px, py))) frame.set(px, py, spark);
  }
}

// Cena z dzisiejszej sesji jest biała, cena z poprzedniego zamknięcia przygaszona (docs/01_ekrany.md). Dzień sesji to dzień
// notowania w pliku, porównywany z dzisiejszym dniem warszawskim: przed otwarciem giełdy, w weekend i w święto cena ma
// wczorajszą datę, więc jest szara; kursy walut (NBP, EBC) zbielają po dzisiejszej publikacji. Kryptowaluty handlują całą
// dobę: biała, dopóki dane nie są starsze niż godzina.
constexpr Rgb kPreviousClose = color::kWarmGray;
constexpr int64_t kCryptoFreshMs = 60 * kMinuteMs;

bool isCurrentSessionPrice(const BoardData& data, const TickerItem& item, int64_t nowMs) {
  if (item.name == "BTC" || item.name == "ETH") {
    return !item.delayed && data.generatedMs != kNoTime && nowMs - data.generatedMs <= kCryptoFreshMs;
  }
  if (item.date.month == 0) return true;  // bez daty (stare pliki): bez przygaszania
  // Reguła rynku (pipeline liczy chwilę, od której cena jest o sesję w tyle): biała do otwarcia następnej sesji
  // (kursy NBP i EBC: do następnego fixingu), potem ciepła szarość aż do nowej ceny.
  if (item.greyFromMs != kNoTime) return nowMs < item.greyFromMs;
  const LocalTime today = toWarsaw(nowMs);
  return item.date.year == today.year && item.date.month == today.month && item.date.day == today.day;
}

struct ChangeColumn {
  char letter;
  double TickerItem::*value;
  int decimals;  // M i W z jednym miejscem (krótszy pasek), D z dwoma
};

const CustomContent* gCustom = nullptr;  // z DayOptions na czas rysowania klatki

// Rysuje cały pasek od kolumny `origin` (może być poza ekranem). Zwraca jego długość.
int drawStrip(Canvas& frame, int origin, const std::vector<Warning>& warnings, const BoardData& data,
              int64_t screenMs, int64_t nowMs) {
  int x = origin + 2;
  for (const Warning& w : warnings) {
    x += drawText(frame, x, kTickerY, "! " + w.text, kF5, w.failure ? color::kRed : color::kYellow) + 10;
  }
  // Odliczania z pilota idą przed pierwszą pozycją obiegu (docs/20_c5_napis_odliczanie.md).
  if (gCustom != nullptr) x = drawStripCountdowns(frame, x, kTickerY, nowMs, *gCustom);
  uint32_t index = 0;
  for (const TickerItem& item : data.ticker) {
    ++index;
    x += drawText(frame, x, kTickerY, item.name, kF5, color::kBlue) + 4;
    const std::string value = std::isnan(item.value) ? "B/D" : toFixed(item.value, decimalsFor(item));
    x += drawText(frame, x, kTickerY, value, kF5,
                  data.accessDenied || hasFailure(data, "PASEK_", item.name) ? color::kYellow
                  : isCurrentSessionPrice(data, item, nowMs)                  ? color::kWhite
                                                                              : kPreviousClose) +
         4;
    // Wariant A: trzy zmiany w kolejności M, W, D: litera (mała, szara), 2 diody odstępu, zmiana ze znakiem i %.
    static const ChangeColumn columns[3] = {
        {'M', &TickerItem::changePct1m, 1}, {'W', &TickerItem::changePct1w, 1}, {'D', &TickerItem::changePct, 2}};
    for (const ChangeColumn& column : columns) {
      const double pct = item.*(column.value);
      if (std::isnan(pct)) continue;
      const char letter[2] = {column.letter, 0};
      x += drawText(frame, x, kTickerY + 2, letter, kF3, color::kBeige) + 2;
      const Rgb c = pct > 0 ? gChangeUp : pct < 0 ? gChangeDown : color::kBeige;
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
      x += drawText(frame, x, kTickerY + 2, "ATH " + fmtSigned(item.fromAthPct, 1) + "%", kF3, color::kBeige) + 4;
    }
    frame.set(x + 3, kTickerY + 3, kFaint);
    x += 9;
  }
  return x - origin;
}

// Przesunięcie paska względem wzoru bez pauzy i zmian tempa (diody, ułamek): rośnie przy tempie 2x, maleje przy
// 0,5x i przy pauzie, więc pasek nie skacze przy przełączaniu. Rysowanie jest jednowątkowe.
double gTickerShift = 0;
int64_t gTickerLastMs = -1;
bool gTickerPaused = false;
int gTickerSpeed = 1;

// Ciągłość położenia: pasek jest wyliczany ze wzoru (czas ekranu razy tempo, modulo długość paska), ale po pobraniu
// nowych danych długość paska się zmienia (pozycje dochodzą, giną, zmienia się szerokość liczb), a wtedy samo modulo
// dawało skok (np. z końca paska na jego początek: "znowu WIG od nowa"). Dlatego od drugiej klatki z rzędu położenie
// jest całką z przyrostów wzoru, trzymaną w zakresie bieżącej długości paska: zmiana długości nie rusza położenia
// (poza tym, że po wydłużeniu albo skróceniu zawija się o nową długość), a przy stałej długości wynik jest
// dokładnie taki jak ze wzoru (wzorce golden). Przerwa w rysowaniu ekranu (ponad 2 s) zaczyna od wzoru.
int64_t gTickerPrevPhase = 0;
int gTickerOffset = 0;
int gTickerLength = 0;
bool gTickerContinuous = false;

void advanceTickerShift(int64_t nowMs) {
  const int64_t dt = gTickerLastMs < 0 || nowMs < gTickerLastMs ? 0 : nowMs - gTickerLastMs;
  const bool restart = gTickerLastMs < 0 || nowMs < gTickerLastMs;
  gTickerLastMs = nowMs;
  if (restart) gTickerShift = 0;
  // Przerwa w rysowaniu (inny ekran, nowy pokaz, kolejny test) kończy ciągłość: pasek wraca do wzoru bez przesunięcia.
  if (dt > 2000) gTickerShift = 0;
  if (restart || dt > 2000) gTickerContinuous = false;
  const double base = dt > 2000 ? 0 : static_cast<double>(dt) * kTickerSpeed / 1000.0;  // diody przy tempie 1x
  if (gTickerPaused) gTickerShift -= base;
  else if (gTickerSpeed == 0) gTickerShift -= base / 2;
  else if (gTickerSpeed == 2) gTickerShift += base;
}

int64_t floorMod(int64_t value, int64_t length) { return ((value % length) + length) % length; }

void drawTicker(Canvas& frame, int64_t screenMs, int64_t nowMs, const std::vector<Warning>& warnings,
                const BoardData& data) {
  advanceTickerShift(nowMs);
  // Długość paska: próbny przebieg daleko poza ekranem, gdzie nic się nie rysuje.
  constexpr int kOffScreen = 100000;
  const int length = drawStrip(frame, kOffScreen, warnings, data, 0, nowMs);
  if (length <= 2) {
    gTickerContinuous = false;
    return;
  }
  const int64_t elapsed = screenMs > 0 ? screenMs : 0;
  // Faza bez modulo: ile diod pasek przeszedł od początku ekranu, z przesunięciem za pauzę i zmiany tempa.
  const int64_t phase = elapsed * kTickerSpeed / 1000 + static_cast<int64_t>(std::floor(gTickerShift));
  const int offset = static_cast<int>(floorMod(gTickerContinuous ? gTickerOffset + (phase - gTickerPrevPhase) : phase, length));
  gTickerPrevPhase = phase;
  gTickerOffset = offset;
  gTickerLength = length;
  gTickerContinuous = true;
  for (int origin = -offset; origin < kWidth; origin += length) drawStrip(frame, origin, warnings, data, elapsed, nowMs);
}

}  // namespace

int tickerOffsetNow() { return gTickerOffset; }
int tickerLengthNow() { return gTickerLength; }

bool yieldIsOutdated(const BoardData& data, const CountryData& country, int64_t nowMs) {
  const DataDate& d = country.yieldDate;
  if (d.year == 0) return false;
  const int64_t now = data.mock && data.generatedMs != kNoTime ? data.generatedMs : nowMs;
  const LocalTime today = toWarsaw(now);
  // Reguła rynku (docs/01_ekrany.md): pipeline liczy chwilę, od której wartość jest o dwie sesje w tyle lub więcej
  // (kolejna sesja kraju plus typowe opóźnienie publikacji źródła). Bez niej (stare pliki, dane przykładowe,
  // kraje miesięczne): więcej niż kFreshYieldMaxBusinessDays dni roboczych od daty wartości.
  if (country.yieldYellowFromMs != kNoTime) return now >= country.yieldYellowFromMs;
  return weekdaysAfter(daysFromCivil(d.year, d.month, d.day),
                       daysFromCivil(today.year, today.month, today.day)) > kFreshYieldMaxBusinessDays;
}

bool yieldIsBehind(const BoardData& data, const CountryData& country, int64_t nowMs) {
  const int64_t now = data.mock && data.generatedMs != kNoTime ? data.generatedMs : nowMs;
  return country.yieldGreyFromMs != kNoTime && now >= country.yieldGreyFromMs;
}

bool yieldIsFresh(const BoardData& data, const CountryData* country, int64_t nowMs) {
  return country != nullptr && !std::isnan(country->yield) && !country->noBenchmark &&
         !yieldIsOutdated(data, *country, nowMs) && !yieldIsBehind(data, *country, nowMs);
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

  // Wynik zależy tylko od godziny i od tego, co czyta losowanie (świeżość i czas nadejścia wartości każdego kraju),
  // więc zmienia się najwyżej raz na godzinę albo po nowych danych. Odtwarzanie do 240 godzin w każdej klatce
  // kosztowało na tablicy kilkadziesiąt milisekund (pomiar właściciela 4.12.2026).
  static bool cached = false;
  static int64_t cachedSlot = 0;
  static uint64_t cachedKey = 0;
  static RotationPair cachedPair;
  uint64_t key = 1469598103934665603ull;
  const auto mix = [&key](uint64_t v) { key = (key ^ v) * 1099511628211ull; };
  for (int i = 0; i < kRotationCountries; ++i) {
    mix(st.fresh[i] ? 1 : 0);
    const CountryData* c = data.country(kRotation[i]);
    mix(c != nullptr ? static_cast<uint64_t>(c->yieldNewMs) : 0);
  }
  if (cached && cachedSlot == slot && cachedKey == key) return cachedPair;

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
  cached = true;
  cachedSlot = slot;
  cachedKey = key;
  cachedPair = pair;
  return pair;
}

bool tickerPriceIsCurrent(const BoardData& data, const TickerItem& item, int64_t nowMs) {
  return isCurrentSessionPrice(data, item, nowMs);
}

int tickerDecimals(const TickerItem& item) { return decimalsFor(item); }

const char* rotationCountryCode(int index) { return index >= 0 && index < kRotationCountries ? kRotation[index] : nullptr; }

void drawDayScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data, int changePalette) {
  DayOptions options;
  options.changePalette = changePalette;
  drawDayScreen(frame, nowMs, screenMs, data, options);
}

void drawDayScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data, const DayOptions& options) {
  const int changePalette = options.changePalette;
  gTickerPaused = options.tickerPaused;
  gTickerSpeed = options.tickerSpeed;
  gChangeUp = changePalette == 1 ? kChangeUpAlt : color::kGreen;
  gChangeDown = changePalette == 1 ? kChangeDownAlt : color::kRed;
  const LocalTime t = toWarsaw(nowMs);
  const std::vector<Warning> warnings = activeWarnings(data, nowMs);

  drawHeader(frame, nowMs, t, data);
  if (!warnings.empty()) frame.rect(126, 0, 2, 2, warnings.front().failure ? color::kRed : color::kYellow);
  drawMinuteBar(frame, nowMs, isLive(data, nowMs) ? 1.0 : gOffSessionDim);

  RotationPair pair = rotationPair(data, nowMs);
  if (options.pinnedCountry >= 0 && options.pinnedCountry < kRotationCountries) {
    // Przypięty kraj zajmuje pierwszy wiersz rotacji; drugi nadal się zmienia (bez powtórzenia przypiętego).
    const char* pinned = kRotation[options.pinnedCountry];
    if (pair.second == pinned) pair.second = pair.first;
    pair.first = pinned;
  }
  drawTextRight(frame, 53, 10, "STOPA", kF3, color::kBeige);
  // Data z dniem tygodnia (jak na F5) w miejscu dawnego licznika; bez dnia tygodnia, gdy zbliża się do STOPA (min 2 diody odstępu).
  {
    static const char* const weekdays[7] = {"PN", "WT", "SR", "CZ", "PT", "SB", "ND"};
    const std::string dm = std::string{static_cast<char>('0' + t.day / 10), static_cast<char>('0' + t.day % 10), '.',
                                       static_cast<char>('0' + t.month / 10), static_cast<char>('0' + t.month % 10)};
    const std::string full = std::string(weekdays[t.weekday]) + " " + dm;
    const int limit = 53 - textWidth("STOPA", kF3) + 1 - 2;
    drawText(frame, 0, 10, textWidth(full, kF3) <= limit ? full : dm, kF3, color::kBeige);
  }
  drawTextRight(frame, 87, 10, "10Y", kF3, color::kBeige);
  drawTextRight(frame, 127, 10, "ZM. 1M", kF3, color::kBeige);

  const char* rows[4] = {"PL", "US", pair.first, pair.second};
  for (int i = 0; i < 4; ++i) drawRow(frame, 17 + i * 9, rows[i], nowMs, data);

  frame.rect(0, 52, 128, 1, color::kSep);
  if (data.alarms != nullptr && data.alarms->count > 0) {  // alarm ceny ważniejszy niż pasek i własny napis (C6)
    drawAlarmBanner(frame, screenMs, *data.alarms);
  } else if (options.textOnStrip && options.custom != nullptr && options.custom->text.text[0] != '\0') {
    drawStripText(frame, screenMs, options.custom->text, kTickerSpeed);
  } else {
    gCustom = options.custom;
    drawTicker(frame, screenMs, nowMs, warnings, data);
    gCustom = nullptr;
  }
}

// Tylko do podgladu wariantow (docs/01_ekrany.md): jasnosc sekundnika i paska poza notowaniami.
void setOffSessionDim(double dim) { gOffSessionDim = dim; }

}  // namespace tablica
