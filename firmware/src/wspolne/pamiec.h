#pragma once
// Ustawienia w pamięci nieulotnej (NVS). Wspólne dla tablicy i programu testowego paneli.
// Token i hasło WiFi nigdy nie trafiają do dzienników.
#include "alarms.h"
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

// Plan własny doby (edytor w pilocie): blob "planu" (logika/plan_zapis: 6 B + 3 B na przedział, CRC16). Osobny klucz,
// którego saveConfig nie rusza. loadConfig wczytuje go do config.settings.schedule.plan. saveUserPlan: false, gdy plan
// niepoprawny albo zapis się nie udał. clearUserPlan: plan domyślny (brak klucza).
bool saveUserPlan(const tablica::UserPlan& plan);
// Własny napis i odliczania (C5): klucze "napis" i "odlicz" (logika/napis_zapis, z CRC16). loadConfig wczytuje je do
// config.settings.custom, saveConfig ich nie rusza. Pusta treść kasuje klucz. false: zapis się nie udał.
bool saveCustomText(const tablica::CustomText& text);
bool saveCountdowns(const tablica::CustomContent& content);
// Progi alarmów cen (C6): klucz "alarmy" (logika/alarmy_zapis, z CRC16). Brak albo uszkodzony zapis: bez progów.
void loadAlarms(tablica::AlarmConfig& out);
bool saveAlarms(const tablica::AlarmConfig& config);
void clearUserPlan();

// Numer rysunku pokazywanego na stałe (C11 Rysowanie): 0 Szkic, 1-16 rysunki, -1 brak. Osobny klucz "rysnr", którego saveConfig
// nie rusza. Sam wybór ekranu RYSOWANIE na stałe zapisuje savePinnedChoice.
int loadDrawingPin();
void saveDrawingPin(int slot);

// Sparowane telefony pilota (ciasteczka, tekst z logika/pilot): przeżywają restart.
std::string loadPilotTokens();
void savePilotTokens(const std::string& tokens);

// Dawna próbna zmiana sieci (do 6.12.2026 tablica wracała do poprzedniej sieci po 2 minutach): zostały tylko
// funkcje kasujące znacznik zapisany przez starszy program, żeby nie leżał w pamięci bez końca.
bool networkTrialPending();
void endNetworkTrial();

// Mała liczba pamiętana między restartami (np. "wejdź w ustawienia"). Odczyt ją kasuje.
void setBootNote(const char* key, int value);
int takeBootNote(const char* key);

// Dziennik awarii (10 ostatnich wpisów, jedna linia każdy, logika/dziennik_awarii): przeżywa restart.
std::string loadCrashLog();
void appendCrashLogEntry(const std::string& entry, bool merge = false);
void saveCrashLog(const std::string& text);
