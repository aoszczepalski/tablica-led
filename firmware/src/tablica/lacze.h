#pragma once
// Wspólne WiFi i jedna sesja TLS naraz. WiFi włącza pierwszy użytkownik, wyłącza ostatni.
// Zapytania HTTPS (dane.json, samoloty, trasy) idą po kolei pod jedną blokadą.
#include <Arduino.h>  // przed nagłówkami sieci: inaczej lwIP i Arduino definiują te same nazwy
#include <esp_http_client.h>

#include <string>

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

// Zdarzenia WiFi liczone od startu (callback systemowy): ile razy sieć się rozłączyła i z jakiego powodu
// (kod esp-idf, np. 2 = utrata uwierzytelnienia, 8 = my sami, 201 = nie znaleziono sieci, 200 = utrata sygnału).
struct WifiEvents {
  uint32_t disconnects = 0;
  int lastReason = 0;             // 0: jeszcze nie było
  uint32_t lastDisconnectS = 0;   // czas pracy (s), w którym to było (ważne, gdy disconnects > 0)
  uint32_t gotIp = 0;             // ile razy dostaliśmy adres
};
WifiEvents wifiEvents();
// Adres IPv4 jako tekst ("" gdy WiFi nie działa) i jako liczba (0 gdy brak).
std::string wifiIpText();
uint32_t wifiIpValue();
