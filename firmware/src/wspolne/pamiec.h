#pragma once
// Ustawienia w pamięci nieulotnej (NVS). Wspólne dla tablicy i programu testowego paneli.
// Token i hasło WiFi nigdy nie trafiają do dzienników.
#include "konfiguracja.h"

void loadConfig(tablica::fw::DeviceConfig& config);
void saveConfig(const tablica::fw::DeviceConfig& config);

// Numer ostatniej działającej sieci WiFi (0: pierwsza, 1: druga), zapisywany tylko przy zmianie.
void saveLastNetwork(int number);
// Ostatni adres IP tablicy w sieci domowej (zapisywany tylko przy zmianie, czyta go loadConfig).
void saveLastIp(const std::string& ip);
// Kolory zmian z pilota (0 zielony/czerwony, 1 cyjan/pomarańcz): trwały wybór, przeżywa restart.
void saveChangePalette(int palette);
// Wybór ekranu z pilota (core/screen_choice: pinnedChoiceText, pusty napis = brak wyboru). Osobny klucz "wybor",
// którego saveConfig nie rusza (portal i powrót do starej sieci nie cofają wyboru). Brak klucza w starych
// ustawieniach to brak wyboru.
void savePinnedChoice(const std::string& text);

// Sparowane telefony pilota (ciasteczka, tekst z logika/pilot): przeżywają restart.
std::string loadPilotTokens();
void savePilotTokens(const std::string& tokens);

// Próbna zmiana sieci WiFi (firmware/logika/siec_probna): poprzednie dane sieci i znacznik próby.
// Poprzednia sieć to nazwa i hasło (bez tokenu), zapis jednym kluczem z sumą kontrolną.
bool networkTrialPending();
bool loadPreviousNetwork(std::string& name, std::string& password);
void startNetworkTrial(const std::string& previousName, const std::string& previousPassword, bool keepOlder);
void endNetworkTrial();

// Mała liczba pamiętana między restartami (np. "wejdź w ustawienia"). Odczyt ją kasuje.
void setBootNote(const char* key, int value);
int takeBootNote(const char* key);

// Dziennik awarii (10 ostatnich wpisów, jedna linia każdy, logika/dziennik_awarii): przeżywa restart.
std::string loadCrashLog();
void appendCrashLogEntry(const std::string& entry, bool merge = false);
void saveCrashLog(const std::string& text);
