#pragma once
// Ręczne sterowanie tablicą (pilot z telefonu i kontrolki symulatora): nadpisanie planu doby,
// jasność, wygaszenie, paleta Mandelbrota. Stan jest tylko w pamięci: po restarcie tablica wraca do planu.
#include <cstdint>
#include <string_view>

#include "light.h"
#include "scheduler.h"
#include "settings.h"

namespace tablica {

constexpr int64_t kUntilCancelled = INT64_MAX;  // nadpisanie bez końca, do polecenia "wróć do planu"
constexpr int kBrightnessStep = 10;             // o ile punktów procentowych zmienia jasność "jaśniej" i "ciemniej"
constexpr int kDefaultManualMin = 60;           // czas nadpisania po "następny" i "poprzedni"
constexpr int kF8TrialMin = 5;                  // próba F8
constexpr int kMaxManualMin = 7 * 24 * 60;      // najdłuższe nadpisanie z czasem

struct Remote {
  bool screenSet = false;  // nadpisanie ekranu trwa
  Screen screen = Screen::kDay;
  int64_t startMs = 0;  // początek nadpisania (zegar animacji ekranu liczy się od niego)
  int64_t untilMs = 0;  // koniec nadpisania albo kUntilCancelled
  int brightnessDelta = 0;  // punkty procentowe dodane do jasności z planu, -100..100
  bool blank = false;       // tablica wygaszona
  int palette = -1;         // paleta Mandelbrota, -1 według ustawień
  int sunMode = -1;         // jasność według Słońca: -1 według ustawień, 0 wyłączona (plan godzinowy), 1 włączona
};

enum class CommandKind : uint8_t {
  kShowScreen,  // value: numer ekranu, minutes: czas (0 i mniej: do odwołania)
  kResume,      // wróć do planu: kończy nadpisanie ekranu, zeruje jasność ręczną i wygaszenie
  kNext,        // następny ekran z listy (kCycle)
  kPrevious,    // poprzedni ekran z listy
  kBrighter,    // jasność o kBrightnessStep w górę
  kDimmer,      // jasność o kBrightnessStep w dół
  kBlank,       // wygaś
  kUnblank,     // włącz
  kPalette,     // value: 0-2
  kF8Trial,     // próba F8 przez kF8TrialMin minut
  kSunBrightness,  // value: 0 wyłącz (plan godzinowy), 1 włącz; do polecenia "plan"
};

struct Command {
  CommandKind kind = CommandKind::kResume;
  int value = 0;
  int minutes = 0;
};

// Co faktycznie pokazać o chwili nowMs.
struct Shown {
  Screen screen = Screen::kDay;
  Screen planned = Screen::kDay;  // co pokazywałby plan
  bool manual = false;            // ekran z nadpisania
  bool night = false;             // pora doby wg planu (dobiera jasność bazową)
  int64_t startMs = 0;            // początek bieżącego ekranu (plan albo nadpisanie)
  int64_t endMs = 0;              // koniec ekranu: plan albo koniec nadpisania (kUntilCancelled)
  double brightness = 0;          // procent po jasności ręcznej i wygaszeniu, przed ogranicznikiem prądu
  bool blank = false;
  int palette = 0;
};

// Ekrany dostępne dla "następny" i "poprzedni": bez wzornika, świąteczny tylko w sezonie, F8 tylko przy f8Enabled.
// Zwraca liczbę ekranów zapisanych do out (najwyżej kScreenCount).
int cycleScreens(int64_t nowMs, const Settings& settings, Screen* out);

// Wykonuje polecenie. Zwraca false, gdy polecenie jest błędne (stan bez zmian).
bool applyCommand(Remote& remote, const Command& command, int64_t nowMs, const Settings& settings);

// Kończy nadpisanie, którego czas minął. Wołać przed resolve.
void expireRemote(Remote& remote, int64_t nowMs);

// light: automatyczna jasność z czujnika (core/light); gdy valid i włączona w ustawieniach, zastępuje jasność
// z planu (wygaszenie na brzegach odcinka zostaje). Jasność ręczna i wygaszenie działają jak dotąd.
Shown resolve(const Remote& remote, int64_t nowMs, const Settings& settings, const AutoLight& light = AutoLight());

// Czy jasność według Słońca działa (pilot może ją przełączyć na czas nadpisania).
bool sunBrightnessOn(const Remote& remote, const Settings& settings);

// Ustawienia z paletą z pilota.
Settings withRemote(const Settings& settings, const Remote& remote);

// Polecenie z nazwy (adres pilota): ekran, plan, nastepny, poprzedni, jasniej, ciemniej, wygas, wlacz, paleta, f8.
bool parseCommand(std::string_view name, int value, int minutes, Command& out);

}  // namespace tablica
