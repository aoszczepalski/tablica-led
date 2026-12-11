#pragma once
// Jedno wejście do rysowania dla tablicy i symulatora. Czas i dane wchodzą parametrami.
#include <cstdint>

#include "data_model.h"
#include "framebuffer.h"
#include "render_cache.h"
#include "scheduler.h"
#include "settings.h"

namespace tablica {

// Po ilu dniach od epoki orbity ISS przestajemy ją pokazywać.
constexpr int kTleMaxAgeDays = 3;

// nowMs: chwila UTC pokazywana na ekranie. screenMs: ile milisekund ekran jest już widoczny
// (zegar animacji, w symulatorze biegnie w prawdziwym tempie także przy przyspieszonym czasie).
// data: ostatnio wczytany dane.json; przed pierwszym pobraniem puste BoardData.
// cache: opcjonalna pamięć długich obliczeń (tablica); symulator i testy mogą ją pominąć.
void renderScreen(Canvas& frame, Screen screen, int64_t nowMs, int64_t screenMs, const BoardData& data,
                  const Settings& settings, RenderCache* cache = nullptr);

// Jeden kawałek pracy z wyprzedzeniem dla ekranów, które liczą się długo (zadanie 3, 11.12.2026: pierwsza klatka po
// wejściu na ekran nie ma przekraczać 100 ms): w sezonie świątecznym niebo F5 (po 1 wierszu), poza nim mapa na następną
// minutę (po 1 wierszu). Wołać z pętli klatek w jej wolnej chwili, dopóki zwraca true i jest czas; zwraca false, gdy nie
// ma nic do zrobienia. Wynik jest taki sam jak rysowanie bezpośrednie. Wołać pod blokadą danych (używa pogody).
bool prewarmCaches(const Settings& settings, const BoardData& data, int64_t nowMs, RenderCache* cache);

// Za ile milisekund (liczone od screenMs) rysować następną klatkę. Ekrany z przewijanym paskiem (Notowania przy
// tempie 1x, WIG20, MAG 7) budzą się na granicach diod paska: każda klatka to dokładnie jedna dioda w równych
// odstępach (zadanie 1, 11.12.2026). Reszta: Notowania przy pauzie i tempie 0,5x/2x 33 ms, świąteczny i Mandelbrot
// 50 ms, pozostałe 100 ms. Pętla odejmuje czas, który klatka już zajęła.
int64_t frameWaitMs(Screen screen, const Settings& settings, int64_t screenMs);

}  // namespace tablica