#pragma once
// Rysowanie z telefonu na tablicy (C11, docs/18_rysowanie.md): jedna usluga (logika/rysunki.h) pod jednym mutexem, pamiec
// plikow w LittleFS (/r/NN.rys) i duze bloki (plotno, kolejka cofania, bufor roboczy) w PSRAM. Zapytania pilota biora
// DrawingLock i wolaja metody uslugi; petla rysowania pokazuje plotno przez drawingTryLock i drawingPixels.
#include <cstdint>

#include "colors.h"
#include "rysunki.h"

// Po LittleFS.begin(): katalog, lista plikow, odtworzenie rysunku na stale (klucz "rysnr"). false: brak pamieci na blokady.
bool drawingBegin();

// Dostep do uslugi z zadan serwera. Konstruktor bierze mutex, destruktor odswieza liczniki dla stanu i oddaje mutex.
class DrawingLock {
 public:
  DrawingLock();
  ~DrawingLock();
  DrawingLock(const DrawingLock&) = delete;
  DrawingLock& operator=(const DrawingLock&) = delete;
  tablica::fw::DrawingService& service();
};

// Petla rysowania: probuje wziac mutex na krotko (inaczej pomija odswiezenie klatki), potem pobiera piksele do pokazania
// (timed: biezace plotno, inaczej zapisany rysunek na stale) i oddaje mutex po renderze.
bool drawingTryLock(uint32_t waitMs);
void drawingUnlock();
const tablica::Rgb* drawingPixels(bool timed);

// Co ok. 50 ms z zadania pilota: koniec sesji po 10 minutach bez rysowania (autozapis Szkicu), zwolnienie plotna, zapis numeru
// rysunku na stale w NVS. Petla rysowania zglasza drawingSetShown, czy tablica pokazuje biezace plotno (wybor na czas).
void drawingTick();
void drawingSetShown(bool liveShown);

// Liczniki do stanu i wyboru ekranu (bez blokady).
struct DrawingStats {
  bool ready;    // jest PSRAM na plotno
  bool session;  // ktos rysuje
  int saved;     // rysunki 1-16
  int pinned;    // rysunek na stale 0-16, -1 brak
  int undo;
};
DrawingStats drawingStats();
