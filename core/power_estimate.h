#pragma once
// Szacunek poboru prądu paneli z klatki. Wzór: docs/02_sprzet.md, "Zasilanie i bezpieczeństwo".
#include "framebuffer.h"

namespace tablica {

constexpr int kPanelCount = 4;
constexpr double kIdleAmpsPerPanel = 0.2;  // spoczynek 0,1-0,2 A, przyjęta górna granica
constexpr double kFullWhiteAmps = 16.0;    // cztery panele, pełna biel, pełna jasność
constexpr double kWarnAmps = 3.5;          // ostrzeżenie w symulatorze
constexpr double kFuseAmps = 5.0;          // bezpiecznik w linii paneli
constexpr double kSupplyVolts = 5.0;

// Ampery przy 5 V dla klatki o rozmiarze tablicy.
double estimateAmps(const Canvas& frame, int bits, double brightnessPercent);

// Ogranicznik: największa jasność, nie większa niż requestedPercent, przy której szacowany prąd klatki
// nie przekracza limitAmps. Przyciemnienie zaokrąglone w dół do 0,1%. Tablica i symulator pytają o to
// każdą klatkę.
double limitedBrightness(const Canvas& frame, int bits, double requestedPercent, double limitAmps);

}  // namespace tablica
