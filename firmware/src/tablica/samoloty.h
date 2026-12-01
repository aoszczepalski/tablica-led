#pragma once
// Zadanie "samoloty" (rdzeń 0): pyta o samoloty co 10 s i o trasy, tylko gdy F8 jest potrzebny.
// Wyniki trzyma pod blokadą; pętla programu bierze z nich widok do narysowania.
#include "f8_traffic.h"
#include "konfiguracja.h"

// Tworzy zadanie i pamięć (PSRAM). false: nie ma jak. Wywołać raz.
bool beginPlanes(const tablica::fw::DeviceConfig& config);
// Czy F8 jest na ekranie albo zaraz będzie.
void planesWanted(bool wanted);
// Samoloty i napisy na chwilę nowMs.
void planesView(int64_t nowMs, tablica::F8View& out);
