#pragma once
// Wspólne WiFi i jedna sesja TLS naraz. WiFi włącza pierwszy użytkownik, wyłącza ostatni.
// Zapytania HTTPS (dane.json, samoloty, trasy) idą po kolei pod jedną blokadą.
#include <Arduino.h>  // przed nagłówkami sieci: inaczej lwIP i Arduino definiują te same nazwy
#include <esp_http_client.h>

#include "konfiguracja.h"

bool beginLink();
bool wifiAcquire(const tablica::fw::DeviceConfig& config);  // false: nie udało się połączyć
void wifiRelease();
// Przywraca zerwane połączenie bez zmiany liczby użytkowników (pilot trzyma WiFi stale).
bool wifiEnsure(const tablica::fw::DeviceConfig& config);

// keep: połączenie, które ma zostać otwarte. Każde inne utrzymywane połączenie TLS jest zamykane,
// zanim zacznie się nowe, więc nigdy nie ma dwóch sesji naraz.
void tlsLock(esp_http_client_handle_t keep = nullptr);
void tlsUnlock();
// Połączenie utrzymywane między zapytaniami (nullptr: już go nie ma). Wołać pod blokadą.
void tlsKeeping(esp_http_client_handle_t client);
