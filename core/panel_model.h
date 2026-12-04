#pragma once
// Model tego, co robi panel LED z kolorem: korekcja CIE 1931 (tak jak biblioteka HUB75),
// ograniczona głębia koloru i jasność. Przybliżenie do potwierdzenia na sprzęcie (Etap 6).
#include <cstdint>

namespace tablica {

// Wypełnienie diody 0..1 dla wartości kanału przy pełnej jasności i `bits` bitach na kanał.
double panelDuty(uint8_t value, int bits);

// Wartość kanału do pokazania na monitorze (sRGB), która oddaje jasność diody.
uint8_t previewChannel(uint8_t value, int bits, double brightnessPercent);

// Kod kanału (0..2^bits-1) dla diody (x, y): gamma CIE liczona w ułamkach PRZED obcięciem do `bits` bitów,
// potem porządkowy dithering 4x4 (macierz Bayera), żeby gładkie gradienty nie miały schodków przy 6 bitach.
// Średnia z bloku 4x4 odpowiada nieobciętej wartości. Czysty kolor (0 i pełna wartość) zostaje bez szumu.
// Kanał poniżej kDitherMinChannel (i każdy, gdy dither == false) jest tylko obcinany w dół, a przy dither == false pozostałe kanały zaokrąglane: bez jasnych kropek w ciemnych
// obszarach (gwiazdy na nocnej mapie). Dithering ma sens tylko na gradientach nieba (ekrany F5 i Księżyc i niebo).
constexpr int kDitherMinChannel = 24;
int ditheredCode(uint8_t value, int bits, int x, int y, bool dither = true);
// Wartość 0..255 do przekazania bibliotece paneli skompilowanej z NO_CIE1931 tak, żeby po jej obcięciu
// do `bits` bitów wyszedł dokładnie ten kod.
uint8_t codeToPanelValue(int code, int bits);
// Jak previewChannel, ale z ditheringiem dla diody (x, y).
uint8_t previewChannelDithered(uint8_t value, int bits, double brightnessPercent, int x, int y, bool dither = true);

}  // namespace tablica
