#pragma once
// Ekran dzienny (makieta F1, zrodla_js/dzien.js): zegar, faza GPW, stopy i 10Y, przewijany pasek.
#include <cstdint>
#include <vector>

#include "../custom_content.h"
#include "../data_model.h"
#include "../framebuffer.h"

namespace tablica {

// Kolumna, od której stoi ikona pogody w górnym pasku (100, gdy nie ma temperatury).
int dayWeatherIconX(const BoardData& data);

// Prędkość paska w diodach na sekundę.
constexpr int kTickerSpeed = 28;
// Położenie i długość paska z ostatnio narysowanej klatki (diody od początku paska; do testów ciągłości: po nowych
// danych pasek ma dalej płynąć od bieżącego miejsca, nie zaczynać od nowa).
int tickerOffsetNow();
int tickerLengthNow();

// PRÓG ŚWIEŻOŚCI (do zmiany tutaj): rentowność jest bieżąca (biała), gdy ma najwyżej tyle dni
// roboczych (poniedziałek-piątek, bez świąt), licząc dni po dacie wartości aż do dzisiaj włącznie.
// Przy 2: dane z czwartku są białe do poniedziałku, z piątku do wtorku.
constexpr int kFreshYieldMaxBusinessDays = 2;

// LOSOWA ROTACJA KRAJÓW (do zmiany tutaj; decyzja właściciela 3.12.2026). PL i USA stoją na stałe, dwa pozostałe
// miejsca losujemy z wagami co kRotationSlotMs (jak dotąd: co godzinę):
//   waga = (1 + godziny od ostatniego pokazania kraju) x kFreshRotationWeight, gdy ma świeżą dzienną rentowność
//          x kNewDataBoost, gdy kraj nie był na ekranie od >= kBoostAbsentSlots i jego wartość dotarła do pliku
//          nie dalej niż kNewDataBoostMs temu (pole "nowe_od_utc").
// Ten sam kraj nigdy w obu wierszach naraz ani w dwóch kolejnych zmianach. Losowanie jest deterministyczne:
// ziarno z numeru godziny, a "ostatnie pokazanie" odtwarza się od początku epoki długiej na kRotationReplaySlots godzin
// (epoki mają stałe granice, ostatnia godzina epoki omija parę otwierającą następną).
constexpr int kFreshRotationWeight = 3;
constexpr int kNewDataBoost = 3;
constexpr int64_t kNewDataBoostMs = 2 * 3600 * 1000;
constexpr int kBoostAbsentSlots = 12;
constexpr int64_t kRotationSlotMs = 3600 * 1000;
constexpr int kRotationReplaySlots = 240;

// Kraje w rotacji (bez PL i USA, które są zawsze na ekranie).
constexpr int kRotationCountries = 36;

// Czy rentowność jest starsza niż ostatnia zakończona sesja giełdy kraju (zamknięcia z pliku, `closes`);
// bez nich i jako bezpiecznik dla starego pliku: więcej niż kFreshYieldMaxBusinessDays dni roboczych (data liczona
// w Warszawie). Dane przykładowe nie starzeją się: liczone są względem chwili ich wygenerowania. Bez daty: false.
bool yieldIsOutdated(const BoardData& data, const CountryData& country, int64_t nowMs);

// Rentowność o jedną sesję w tyle (szara): minął termin kolejnej publikacji, a nowej wartości jeszcze nie ma.
bool yieldIsBehind(const BoardData& data, const CountryData& country, int64_t nowMs);

// Kraj z bieżącą, dzienną rentownością (częściej pokazywany w rotacji).
bool yieldIsFresh(const BoardData& data, const CountryData* country, int64_t nowMs);

// Dwa kraje z rotacji pokazywane o danej chwili (zmieniają się co kRotationSlotMs).
struct RotationPair {
  const char* first = nullptr;
  const char* second = nullptr;
};
RotationPair rotationPair(const BoardData& data, int64_t nowMs);

// Czy cena na pasku jest z bieżącej sesji (biała), a nie o sesję w tyle (ciepła szarość): wg `szara_od_utc` z pliku,
// bez niego wg dnia notowania. Kryptowaluty: młodsze niż godzina.
bool tickerPriceIsCurrent(const BoardData& data, const TickerItem& item, int64_t nowMs);

// Liczba miejsc po przecinku ceny na pasku (z pliku, a bez niej według nazwy).
int tickerDecimals(const TickerItem& item);

// Ustawienia ekranu Notowania z pilota (Settings): kolory zmian, kraj przypięty, pasek (pauza i tempo).
struct DayOptions {
  int changePalette = 0;    // 0 zielony i czerwony, 1 cyjan i pomarańcz
  int pinnedCountry = -1;   // indeks kraju z rotacji pokazywany stale w pierwszym wierszu rotacji, -1 brak
  bool tickerPaused = false;
  int tickerSpeed = 1;      // 0 = 0,5x, 1 = 1x, 2 = 2x
  const CustomContent* custom = nullptr;  // napis i odliczania z pilota (C5), nullptr: brak
  bool textOnStrip = false;               // napis zamiast paska
};
void drawDayScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data, const DayOptions& options);

// Kod kraju z rotacji o danym indeksie (nullptr poza zakresem) i liczba krajów rotacji.
const char* rotationCountryCode(int index);

// changePalette: kolory zmian (Settings::changePalette): 0 zielony i czerwony, 1 cyjan i pomarańcz.
void drawDayScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data, int changePalette = 0);

// Jasnosc sekundnika i paska minuty poza notowaniami ciaglymi (domyslnie 1; podglad wariantow).
void setOffSessionDim(double dim);

}  // namespace tablica
