#pragma once
// Ręczne sterowanie tablicą (pilot z telefonu i kontrolki symulatora): nadpisanie planu doby,
// jasność, wygaszenie, paleta Mandelbrota. Stan jest tylko w pamięci: po restarcie tablica wraca do planu.
#include <cstdint>
#include <string_view>

#include "light.h"
#include "scheduler.h"
#include "screen_choice.h"
#include "settings.h"

namespace tablica {

constexpr int64_t kUntilCancelled = INT64_MAX;  // nadpisanie bez końca, do polecenia "wróć do planu"
constexpr int kBrightnessStep = 10;             // o ile punktów procentowych zmienia jasność "jaśniej" i "ciemniej"
constexpr int kDefaultManualMin = 60;           // czas nadpisania po "następny" i "poprzedni"
constexpr int kF8TrialMin = 5;                  // próba F8
constexpr int kMaxManualMin = 7 * 24 * 60;      // najdłuższe nadpisanie z czasem
constexpr int kCinemaPercent = 5;               // tryb kino: najwyższa jasność
constexpr int kCinemaMin = 120;                 // tryb kino trwa tyle minut
constexpr int kBrightnessSoftMax = 70;          // suwak jasności bez odblokowania nie idzie wyżej
constexpr int kBrightnessUnlockMin = 60;        // odblokowanie wyższej jasności wygasa po tylu minutach
constexpr int kBrightnessOverrideMin = 60;      // jasność z suwaka wraca do planu po tylu minutach
constexpr int kTimeMachineMin = 60;             // maszyna czasu wraca do "teraz" po tylu minutach od ostatniego polecenia
constexpr int kPinMin = 60;                     // przypięty kraj i ustawienia paska wracają do rotacji po tylu minutach
constexpr int kShowSlotMs = 20000;                // pokaz: każdy ekran tyle milisekund
constexpr int kShowMin = 60;                    // pokaz wraca do planu po tylu minutach
constexpr int kTimeRates = 6;                   // tempa: minuta, godzina, dzień, tydzień, miesiąc, rok na sekundę
constexpr int64_t kTimeRateSeconds[kTimeRates] = {60, 3600, 86400, 7 * 86400, 30 * 86400, 365 * 86400};
constexpr int64_t kTimeMinMs = 946684800000LL;   // 2000-01-01 UTC: dalej wzory astronomiczne nie są sprawdzane
constexpr int64_t kTimeMaxMs = 4165430400000LL;  // 2101-12-31 UTC

struct Remote {
  bool screenSet = false;  // nadpisanie ekranu trwa
  Screen screen = Screen::kDay;
  int64_t startMs = 0;  // początek nadpisania (zegar animacji ekranu liczy się od niego)
  int64_t untilMs = 0;  // koniec nadpisania albo kUntilCancelled
  int brightnessDelta = 0;  // punkty procentowe dodane do jasności z planu, -100..100
  bool blank = false;       // tablica wygaszona
  int palette = -1;         // paleta Mandelbrota, -1 według ustawień
  int heatBoard = -2;       // plansza heat map: -2 według ustawień, -1 rotacja, 0-3 konkretna
  int sunMode = -1;         // jasność według Słońca: -1 według ustawień, 0 wyłączona (plan godzinowy), 1 włączona
  int64_t blankUntilMs = 0;   // koniec wygaszenia z czasem, 0 albo kUntilCancelled: wygaszenie bez końca (gdy blank)
  int64_t cinemaUntilMs = 0;  // koniec trybu kino, 0: wyłączony
  int brightnessSet = -1;     // jasność z suwaka (0-100), -1: według planu
  int64_t brightnessUntilMs = 0;  // kiedy suwak wraca do planu
  int64_t unlockUntilMs = 0;  // do kiedy suwak może przekraczać kBrightnessSoftMax, 0: zablokowany
  bool timeShifted = false;   // maszyna czasu: ekrany pokazują czas wirtualny
  int64_t timeBaseMs = 0;     // czas wirtualny w chwili timeAnchorMs
  int64_t timeAnchorMs = 0;   // chwila (czas rzeczywisty), od której czas wirtualny płynie z kierunkiem i tempem
  int timeDirection = 0;      // -1 wstecz, 0 stoi, 1 naprzód
  int timeRate = 2;           // indeks w kTimeRateSeconds (domyślnie dzień na sekundę)
  int64_t timeUntilMs = 0;    // kiedy maszyna czasu wraca do "teraz"
  int pinCountry = -1;        // kraj przypięty w rotacji (indeks), -1 brak
  int64_t pinUntilMs = 0;     // do kiedy kraj jest przypięty
  bool tickerPaused = false;  // pasek notowań stoi
  int tickerSpeed = 1;        // 0 = 0,5x, 1 = 1x, 2 = 2x
  int64_t tickerUntilMs = 0;  // do kiedy trwa pauza albo inne tempo paska
  int64_t showStartMs = 0;    // pokaz wszystkich ekranów: początek, 0 gdy wyłączony
  int64_t showUntilMs = 0;    // koniec pokazu (godzina bez poleceń)
  int choice = -1;            // wybrany ekran (wiersz tabeli w screen_choice), -1 brak; zostaje do zmiany, bez wygasania
  int64_t choiceSinceMs = 0;  // od kiedy (zegar animacji ekranu), 0 po restarcie
  int choiceLost = 0;         // ChoiceStatus, dla którego wybór został cofnięty do NOTOWAN (0: nie cofnięto)
  int choiceLostEntry = -1;   // który wiersz tabeli został cofnięty
  // Wybór z czasem (kPinScreen z minutami): wiersz tabeli pokazany do timedUntilMs, potem wraca wybór na stałe (choice)
  // albo plan doby. Tylko w pamięci: po restarcie znika. Wybór na stałe i ten zostają niezależne.
  int timedChoice = -1;       // wiersz tabeli, -1 brak
  int64_t timedSinceMs = 0;   // od kiedy (zegar animacji ekranu)
  int64_t timedUntilMs = 0;   // do kiedy (UTC), 0 gdy brak
  int changeColors = -1;      // kolory zmian: -1 według ustawień, 0 zielony/czerwony, 1 cyjan/pomarańcz (trwałe, nie wraca z planem)
  int64_t textStripUntilMs = 0;  // do kiedy własny napis zastępuje pasek Notowań, 0: nie; tylko w pamięci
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
  kCinema,         // tryb kino: kCinemaPercent przez kCinemaMin minut (value 0: wyłącz)
  kSetBrightness,  // value: jasność 0-100 z suwaka; powyżej kBrightnessSoftMax tylko po odblokowaniu
  kUnlockBrightness,  // value: 1 odblokuj wyższą jasność na kBrightnessUnlockMin minut, 0 zablokuj
  kChangeColors,   // value: 0 zielony/czerwony, 1 cyjan/pomarańcz
  kTimeSet,        // value: dzień (dni od 1.01.1970, czas warszawski), minutes: minuta doby; ustawia czas wirtualny
  kTimeJump,       // value: o ile miesięcy (także ujemnie) od czasu wirtualnego
  kTimeNow,        // wróć do czasu rzeczywistego
  kTimeRun,        // value: -1 wstecz, 0 pauza, 1 naprzód
  kTimeRate,       // value: indeks tempa 0..kTimeRates-1
  kPinCountry,     // value: indeks kraju z rotacji (rotationCountryCode), -1 odpina; na kPinMin minut
  kTickerPause,    // value: 1 pasek stoi, 0 rusza; na kPinMin minut
  kTickerSpeed,    // value: 0 = 0,5x, 1 = 1x, 2 = 2x; na kPinMin minut
  kShow,           // value: 1 pokaz wszystkich ekranów po kShowSlotMs przez kShowMin minut, 0 koniec
  kHeatBoard,      // value: plansza heat map 0-3 albo -1 rotacja; pokazuje ekran heat map na minutes minut (0: do odwołania,
                   // ujemne: tylko ustawia planszę dla pokazu, bez pokazywania ekranu)
  kPinScreen,      // value: wiersz tabeli wyboru (screen_choice); minutes: 0 i mniej na stałe (0 NOTOWANIA czyści wybór),
                   // więcej: na tyle minut, potem wraca wybór na stałe albo plan. Nieaktywny wiersz, a także wiersz
                   // tylko na czas (F8) bez czasu: false
  kTextStrip,      // własny napis zamiast paska: minutes 15, 60, 180 albo 1440; 0 kończy. Bez zapisanego napisu: false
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
  int heatBoard = -1;      // plansza heat map z pilota albo ustawień: -1 rotacja, 0-3 konkretna
  bool cinema = false;     // tryb kino ogranicza jasność
  bool sliderOn = false;   // jasność pochodzi z suwaka pilota
  bool show = false;       // trwa pokaz wszystkich ekranów
  bool pinned = false;     // ekran z wyboru w pilocie (na stałe albo na czas), gdy nic go nie nadpisuje
  bool timed = false;      // pinned, a wybór jest z czasem (endMs to jego koniec)
  // Ekran z planu własnego (UserPlan) z wyborem widoku: plansza heat map albo widok kalendarza, -1: nie dotyczy
  // (pokazany jest wybór z pilota albo nadpisanie, albo ekran planu bez widoku). Rysowanie: applyPlanView.
  int planBoard = -1;
  int planCalendarView = -1;
};

// Ekrany dostępne dla "następny" i "poprzedni": bez wzornika, świąteczny tylko w sezonie, F8 tylko przy f8Enabled.
// Zwraca liczbę ekranów zapisanych do out (najwyżej kScreenCount).
int cycleScreens(int64_t nowMs, const Settings& settings, Screen* out);

// Wykonuje polecenie. Zwraca false, gdy polecenie jest błędne (stan bez zmian).
// avail: co tablica ma teraz (heat mapy); tylko kPinScreen z niego korzysta. Domyślnie "nic", więc wybór ekranu
// zależnego od danych jest odrzucony, dopóki wywołujący nie poda stanu danych.
bool applyCommand(Remote& remote, const Command& command, int64_t nowMs, const Settings& settings,
                  const ChoiceAvailability& avail = ChoiceAvailability());

// Po starcie: odtwarza wybór ekranu zapisany w ustawieniach (bez sprawdzania danych: zrobi to validateChoice).
void restoreChoice(Remote& remote, const Settings& settings);

// Cofa wybór do NOTOWAN, gdy ekran stracił dane albo został wyłączony w ustawieniach (zapamiętuje powód w
// choiceLost). Brak wiedzy o danych (kWaiting) niczego nie cofa. Zwraca true, gdy wybór został cofnięty:
// wołający zapisuje wtedy pusty wybór w pamięci nieulotnej.
bool validateChoice(Remote& remote, const Settings& settings, const ChoiceAvailability& avail);

// Kończy nadpisanie, którego czas minął. Wołać przed resolve.
void expireRemote(Remote& remote, int64_t nowMs);

// light: automatyczna jasność z czujnika (core/light); gdy valid i włączona w ustawieniach, zastępuje jasność
// z planu (wygaszenie na brzegach odcinka zostaje). Jasność ręczna i wygaszenie działają jak dotąd.
// avail: tylko wybrany ekran zależy od danych; wybór bez dostępnego ekranu nie jest pokazywany (plan zamiast pustego ekranu).
Shown resolve(const Remote& remote, int64_t nowMs, const Settings& settings, const AutoLight& light = AutoLight(),
              const ChoiceAvailability& avail = ChoiceAvailability());

// Czas, który pokazują ekrany: wirtualny przy maszynie czasu, inaczej nowMs. Stoi na granicach kTimeMinMs i kTimeMaxMs.
int64_t viewTimeMs(const Remote& remote, int64_t nowMs);

// Czas dla danego ekranu: tylko Mapa, Księżyc i niebo, Układ Słoneczny i ekran świąteczny liczą się z daty.
// Dzień i F8 pokazują zawsze to, co jest teraz (dane są tylko bieżące).
int64_t screenTimeMs(const Remote& remote, Screen screen, int64_t nowMs);

// Czy suwak może teraz przekraczać kBrightnessSoftMax.
bool brightnessUnlocked(const Remote& remote, int64_t nowMs);

// Czy jasność według Słońca działa (pilot może ją przełączyć na czas nadpisania).
bool sunBrightnessOn(const Remote& remote, const Settings& settings);

// Ustawienia z paletą z pilota.
Settings withRemote(const Settings& settings, const Remote& remote);
// Dopisuje do ustawień rysowania widok ekranu z planu własnego (heat, kalendarz) z Shown. Wołać po withRemote.
void applyPlanView(Settings& settings, const Shown& shown);

// Polecenie z nazwy (adres pilota): ekran, plan, nastepny, poprzedni, jasniej, ciemniej, wygas, wlacz, paleta, f8, wybor,
// napispasek.
bool parseCommand(std::string_view name, int value, int minutes, Command& out);

}  // namespace tablica
