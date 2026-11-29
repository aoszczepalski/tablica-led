#include "format.h"

#include <cmath>
#include <cstdint>

namespace tablica {

double roundHalfUp(double x) {
  const double down = std::floor(x);
  return x - down >= 0.5 ? down + 1.0 : down;
}

std::string toFixed(double value, int decimals) {
  if (!std::isfinite(value) || decimals < 0 || decimals > 6) return "?";
  const double magnitude = std::fabs(value);
  double scale = 1.0;
  for (int i = 0; i < decimals; ++i) scale *= 10.0;

  // toFixed zaokrągla dokładną wartość binarną, a połówki w górę. `error` to reszta zgubiona
  // przy mnożeniu: rozstrzyga, po której stronie połówki leży liczba. printf robi to inaczej.
  const double product = magnitude * scale;
  if (product >= 1e15) return "?";
  const double error = std::fma(magnitude, scale, -product);
  double whole = std::floor(product);
  const double fraction = product - whole;
  if (fraction > 0.5 || (fraction == 0.5 && error >= 0.0)) whole += 1.0;

  std::string digits = std::to_string(static_cast<uint64_t>(whole));
  const auto places = static_cast<std::string::size_type>(decimals);
  if (digits.size() <= places) digits.insert(0, places + 1 - digits.size(), '0');
  if (places > 0) digits.insert(digits.size() - places, 1, '.');
  if (value < 0) digits.insert(0, 1, '-');
  return digits;
}

std::string fmt2(double value) { return toFixed(roundHalfUp(value * 100.0) / 100.0, 2); }

std::string fmtSigned(double value, int decimals) {
  const char* sign = value > 0 ? "+" : (value < 0 ? "-" : "");
  return sign + toFixed(std::fabs(value), decimals);
}

std::string fmtHm(double minutes) {
  if (!std::isfinite(minutes)) return "--:--";
  double inDay = std::fmod(roundHalfUp(minutes), 1440.0);
  if (inDay < 0) inDay += 1440.0;
  const int total = static_cast<int>(inDay);
  const int h = total / 60;
  const int m = total % 60;
  const char out[6] = {static_cast<char>('0' + h / 10), static_cast<char>('0' + h % 10), ':',
                       static_cast<char>('0' + m / 10), static_cast<char>('0' + m % 10), '\0'};
  return out;
}

std::string fmtSeconds(int second) {
  const int s = second < 0 ? 0 : second % 60;
  return {':', static_cast<char>('0' + s / 10), static_cast<char>('0' + s % 10)};
}

}  // namespace tablica
