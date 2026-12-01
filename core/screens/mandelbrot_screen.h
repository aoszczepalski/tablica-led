#pragma once
// Ekran hobby F7 "Mandelbrot" (makieta design/finalna/F7_Mandelbrot.dc.html, logika w
// zrodla_js/mandelbrot.js): 110 s zoomu od całego zbioru do x100 000, potem 10 s stoi,
// a kolory płyną. Widok liczony w podwójnej precyzji, iteracja i kolor w float.
#include <cstddef>
#include <cstdint>

#include "../framebuffer.h"
#include "../settings.h"

namespace tablica {

constexpr int kMandelbrotPlaces = 3;
constexpr int kMandelbrotPalettes = 3;  // złoto i błękit, lód, szarości

struct MandelbrotView {
  int place;          // 0 koniki morskie, 1 spirala, 2 dolina słoni
  double zoom;
  double left, top;   // lewy górny róg widoku na płaszczyźnie
  double step;        // bok diody
  int maxIterations;
};

// seconds: czas od wejścia na ekran; place: miejsce w pierwszym cyklu 120 s, w następnych kolejne.
MandelbrotView mandelbrotView(double seconds, int place);

struct MandelbrotLayers;  // liczby iteracji ostatniego widoku (ok. 50 KB)
std::size_t mandelbrotLayersSize();
MandelbrotLayers* createMandelbrotLayers(void* memory);  // memory == nullptr: z pamięci programu

// Podział pracy na części liczone równolegle (na tablicy dwa rdzenie). job(context, part, parts)
// liczy wiersze part, part + parts, ...; runner wywołuje wszystkie części i czeka na koniec.
using MandelbrotJob = void (*)(void* context, int part, int parts);
using MandelbrotRunner = void (*)(MandelbrotJob job, void* context);
void setMandelbrotRunner(MandelbrotLayers& layers, MandelbrotRunner runner);

// Co kosztowała ostatnia klatka, dla testów.
struct MandelbrotStats {
  bool computed = false;   // false: te same liczby iteracji, tylko nowe kolory
  uint32_t iterations = 0;  // wykonane kroki pętli
};

// Klatka dla miejsca `place` (pierwszy cykl) po `screenMs` od wejścia na ekran; nowMs daje zegar.
void drawMandelbrot(Canvas& frame, int64_t nowMs, int64_t screenMs, int place, int palette,
                    MandelbrotLayers& layers, MandelbrotStats* stats = nullptr);

// Jak wyżej, ale miejsce wybiera licznik pokazów: każde kolejne wejście na ekran to następne miejsce.
// Nowe wejście poznajemy po tym, że screenMs zaczyna od nowa.
void drawMandelbrotScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const Settings& settings,
                          MandelbrotLayers& layers);

}  // namespace tablica
