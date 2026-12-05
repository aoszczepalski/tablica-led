#pragma once
// Szacunek poboru prądu paneli z klatki. Wzór: docs/02_sprzet.md, "Zasilanie i bezpieczeństwo".
#include "framebuffer.h"
#include "settings.h"

namespace tablica {

constexpr double kWarnAmps = 3.5;          // ostrzeżenie w symulatorze
constexpr double kFuseAmps = 5.0;          // bezpiecznik w linii paneli
constexpr double kSupplyVolts = 5.0;
// Twardy sufit szacowanego prądu paneli (bezpiecznik 5 A, zasilacz 10 A). Ogranicznik nigdy go nie przekracza, bez
// względu na ustawienia, suwak i polecenia z pilota: nic poza zmianą tej stałej w kodzie go nie podnosi.
constexpr double kHardCurrentLimitAmps = 4.0;

// Limit faktycznie stosowany: mniejszy z limitu z ustawień i twardego sufitu (zła wartość daje sufit).
double effectiveLimitAmps(double limitAmps);

// Ampery przy 5 V dla klatki o rozmiarze tablicy.
double estimateAmps(const Canvas& frame, int bits, double brightnessPercent, const PowerModel& model = {});

// Ogranicznik: największa jasność, nie większa niż requestedPercent, przy której szacowany prąd klatki
// nie przekracza limitAmps (i twardego sufitu kHardCurrentLimitAmps). Przyciemnienie zaokrąglone w dół do 0,1%. Tablica i symulator pytają o to
// każdą klatkę.
double limitedBrightness(const Canvas& frame, int bits, double requestedPercent, double limitAmps,
                         const PowerModel& model = {});

// Kalibracja watomierzem z gniazdka (docs/INSTRUKCJA.md): pobór zasilacza paneli przy czarnym ekranie
// i przy równym szarym wzorze (kCalibrationGray na wszystkich diodach, jasność 100%). Pomiary spoza
// sensownego zakresu dają model domyślny.
constexpr int kCalibrationGray = 96;
constexpr double kSupplyEfficiency = 0.9;
PowerModel calibratedPower(double wattsBlack, double wattsGray, int bits);

}  // namespace tablica
