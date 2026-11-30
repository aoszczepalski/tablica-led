#pragma once
// Ustawienia w pamięci nieulotnej (NVS). Wspólne dla tablicy i programu testowego paneli.
// Token i hasło WiFi nigdy nie trafiają do dzienników.
#include "konfiguracja.h"

void loadConfig(tablica::fw::DeviceConfig& config);
void saveConfig(const tablica::fw::DeviceConfig& config);

// Mała liczba pamiętana między restartami (np. "wejdź w ustawienia"). Odczyt ją kasuje.
void setBootNote(const char* key, int value);
int takeBootNote(const char* key);
