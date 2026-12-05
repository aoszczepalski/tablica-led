#pragma once
// Kolory bazowe ekranów (sRGB, przed korekcją gamma panelu). Tabela: docs/01_ekrany.md.
#include <cstdint>

namespace tablica {

struct Rgb {
  uint8_t r, g, b;
};

// Symulator i firmware czytają bufor jako ciąg bajtów R, G, B.
static_assert(sizeof(Rgb) == 3, "Rgb musi zajmowac dokladnie 3 bajty");

constexpr bool operator==(Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
constexpr bool operator!=(Rgb a, Rgb b) { return !(a == b); }

// Zapis jak w makietach: rgb(0x5ab4ff).
constexpr Rgb rgb(uint32_t hex) {
  return Rgb{static_cast<uint8_t>((hex >> 16) & 0xFF), static_cast<uint8_t>((hex >> 8) & 0xFF),
             static_cast<uint8_t>(hex & 0xFF)};
}

namespace color {
constexpr Rgb kBlack = rgb(0x000000);
constexpr Rgb kBlue = rgb(0x5ab4ff);    // zegary, nazwy w pasku
constexpr Rgb kSeconds = rgb(0x3a7fc0);  // sekundy przy zegarach (mapa, niebo, Układ)
constexpr Rgb kWhite = rgb(0xe6e6e6);   // wartości
constexpr Rgb kAmber = rgb(0xffb000);   // stopy procentowe, nazwy miast
constexpr Rgb kGreen = rgb(0x39ff6a);   // wzrost, otwarte, dobre
constexpr Rgb kRed = rgb(0xff3b2f);     // spadek, zamknięte, złe
constexpr Rgb kYellow = rgb(0xffc400);  // ostrzeżenie, stare dane, fazy przejściowe
constexpr Rgb kOrange = rgb(0xff9f43);  // zachód, "średnio słabe"
constexpr Rgb kGray = rgb(0x7a7a7a);    // etykiety
constexpr Rgb kWarmGray = rgb(0xb0a690);  // ciepły szary: wartość o jedną sesję w tyle (cena na pasku, rentowność)
constexpr Rgb kBeige = rgb(0xb09a7a);   // ciepły beż: daty i pomocnicze napisy obok niebieskiego zegara (zamiast szarego)
constexpr Rgb kSep = rgb(0x262626);     // linie podziału
constexpr Rgb kGold = rgb(0xffd23f);    // ATH, Słońce
}  // namespace color

}  // namespace tablica
