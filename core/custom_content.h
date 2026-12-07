#pragma once
// Treści własne z pilota (C5, docs/20_c5_napis_odliczanie.md): jeden napis do 40 znaków i do trzech odliczań do daty.
// Stałe, kopiowalne struktury bez alokacji: siedzą w Settings (jak plan własny doby), zapis w pamięci nieulotnej robi
// firmware/logika/napis_zapis. Teksty są zawsze znormalizowane (core/text_input).
#include <cstdint>

#include "colors.h"
#include "text_input.h"

namespace tablica {

constexpr int kCountdownSlots = 3;
constexpr int kCustomColors = 4;           // 0 bursztyn (domyślny), 1 biały, 2 błękit, 3 żółty
constexpr int kCountdownMaxDays = 9999;    // najdalsza data odliczania, licząc od dziś

struct CustomText {
  char text[kCustomTextMax + 1] = {};  // puste: brak napisu
  uint8_t color = 0;
};

struct Countdown {
  char name[kCountdownNameMax + 1] = {};  // puste: miejsce wolne
  int32_t day = 0;                        // data docelowa: dni od 1.01.1970 (data warszawska)
  uint8_t color = 0;
  bool strip = true;  // także jako pozycja paska Notowań
};

struct CustomContent {
  CustomText text;
  Countdown countdowns[kCountdownSlots];
};

Rgb customColor(int index);

// Dzień warszawski chwili nowMs (dni od 1.01.1970). Zmiana czasu nie przesuwa dni.
int32_t warsawDay(int64_t nowMs);

// Czy odliczanie jest w użyciu i jeszcze nie minęło; days: ile dni zostało (0: dziś). Dzień po dacie odliczanie znika,
// a jego miejsce jest wolne.
bool countdownActive(const Countdown& countdown, int64_t nowMs, int& days);

// Numery aktywnych odliczań (0..kCountdownSlots-1), w kolejności miejsc. Zwraca liczbę.
int activeCountdowns(const CustomContent& content, int64_t nowMs, int* slots);

// Liczba stron ekranu NAPIS I ODLICZANIE: napis (gdy jest) i aktywne odliczania.
int customPages(const CustomContent& content, int64_t nowMs);

// "RRRRMMDD" jako liczba na numer dnia. false dla daty, której nie ma w kalendarzu, albo spoza lat 2000-2149.
bool dayFromYmd(int64_t ymd, int32_t& day);
int64_t ymdFromDay(int32_t day);

// Czy treść jest poprawna (napisy znormalizowane i zakończone zerem, kolory w zakresie): sprawdza zapis z pamięci.
bool customTextValid(const CustomText& text);
bool countdownValid(const Countdown& countdown);

}  // namespace tablica
