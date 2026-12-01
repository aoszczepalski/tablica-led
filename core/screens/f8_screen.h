#pragma once
// Ekran F8 "Warszawa z samolotami na żywo" (docs/F8_warszawa.md, makieta
// design/finalna/F8_Warszawa.dc.html). Tu rysowanie: mapa, życie miasta, samoloty, napisy,
// pogoda i zegar. Skąd samoloty i napisy wiadomo, liczy core/f8_traffic.
#include <cstddef>
#include <cstdint>

#include "../data_model.h"
#include "../framebuffer.h"

namespace tablica {

enum class F8DayPart : uint8_t { kDawn = 0, kDay = 1, kDusk = 2, kNight = 3 };

// Pora z wysokości Słońca nad Warszawą: powyżej 6 stopni dzień, poniżej -8 noc, pomiędzy świt
// (przed południem czasu warszawskiego) albo zmierzch.
F8DayPart f8DayPart(int64_t utcMs);

// Rzut mapy: środek 52,215 N 21,025 E, jedna dioda to 240 m.
double f8MapX(double longitude);
double f8MapY(double latitude);

struct F8Home {
  bool shown = false;
  int x = 0, y = 0;  // dioda
};
// Znacznik domu z położenia z ustawień; poza mapą niewidoczny.
F8Home f8HomeAt(double latitude, double longitude);

struct F8View;  // core/f8_traffic.h: samoloty i napisy na tę chwilę

struct F8Scene {
  int64_t clockMs = 0;  // zegar w prawym dolnym rogu
  int64_t animMs = 0;   // zegar animacji (auta, pociągi, fale, migotanie)
  F8DayPart part = F8DayPart::kDay;
  const Weather* weather = nullptr;
  bool denied = false;  // dane bez dostępu: temperatura na żółto
  F8Home home;
  const F8View* traffic = nullptr;  // nullptr: samo miasto
};

struct F8Layers;  // warstwa mapy bieżącej pory (ok. 25 KB)
std::size_t f8LayersSize();
F8Layers* createF8Layers(void* memory);  // memory == nullptr: z pamięci programu

void drawF8(Canvas& frame, const F8Scene& scene, F8Layers& layers);

}  // namespace tablica
