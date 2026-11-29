#pragma once
// Formatowanie liczb i godzin. Wyniki identyczne z fmt2/sgn/hm z core.js (zaokrąglenia jak w JavaScripcie).
#include <string>

namespace tablica {

// Math.round z JavaScriptu: połówki w górę (-2,5 daje -2).
double roundHalfUp(double x);

// Number.prototype.toFixed dla 0-6 miejsc po przecinku. Dla NaN i nieskończoności "?".
std::string toFixed(double value, int decimals);

// Dwa miejsca po przecinku: 4.00, -0.18.
std::string fmt2(double value);

// Ze znakiem: +0.31, -4.2, 0.00.
std::string fmtSigned(double value, int decimals = 2);

// Minuty od północy (dowolne, zawijane do doby) jako GG:MM. Dla NaN i nieskończoności "--:--".
std::string fmtHm(double minutes);

// Sekundy zegara: ":SS", zawsze dwie cyfry (w F3 wszystkie cyfry mają tę samą szerokość).
std::string fmtSeconds(int second);

}  // namespace tablica
