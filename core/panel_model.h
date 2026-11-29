#pragma once
// Model tego, co robi panel LED z kolorem: korekcja CIE 1931 (tak jak biblioteka HUB75),
// ograniczona głębia koloru i jasność. Przybliżenie do potwierdzenia na sprzęcie (Etap 6).
#include <cstdint>

namespace tablica {

// Wypełnienie diody 0..1 dla wartości kanału przy pełnej jasności i `bits` bitach na kanał.
double panelDuty(uint8_t value, int bits);

// Wartość kanału do pokazania na monitorze (sRGB), która oddaje jasność diody.
uint8_t previewChannel(uint8_t value, int bits, double brightnessPercent);

}  // namespace tablica
