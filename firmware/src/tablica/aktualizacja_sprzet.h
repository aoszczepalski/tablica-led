#pragma once
// Aktualizacja programu z pilota (C2): sprzętowa strona logiki z firmware/logika/aktualizacja.h. Pobieranie i zapis
// idą w istniejącym zadaniu pobierania (nie ma nowego zadania ani nowego stosu). Na sprzęcie nieuruchomione.
#include <cstddef>
#include <string>

#include "aktualizacja.h"
#include "konfiguracja.h"

// Raz w setup(). wake: budzi zadanie pobierania, gdy telefon zlecił sprawdzenie albo instalację.
void updateBegin(void (*wake)());
// Polecenie z /api/polecenie. false: to nie jest polecenie aktualizacji.
bool updateCommand(const char* query, tablica::fw::UpdateReply& reply);
// Treść GET /api/akt w stałym buforze (czyta go tylko zadanie serwera).
const std::string& updateStatusJson();
// Czterocyfrowy kod do pokazania na panelu; false: nie ma. Kod nie trafia do dziennika ani do telefonu.
bool updateCode(char (&out)[5]);
// Panele mają być czarne (zapis do pamięci programu, sprawdzanie, restart).
bool updateBlanking();
// Woła zadanie pobierania: wykonuje zlecenie, a po udanej instalacji restartuje tablicę.
void updateRunPending(const tablica::fw::DeviceConfig& config);
