#pragma once
// Kalendarz (docs/15_kalendarz_makiety.md): plik kalendarz.json (wersja 1) z gotową listą zdarzeń. Czasy w UTC, strefy
// i przesunięcie czasu liczy automat (pipeline/kalendarz.py, zoneinfo), tablica tylko czyta i rysuje. Format: docs/03_dane.md.
// Dni giełd (zamknięte, skrócone) wchodzą do tej samej listy jako zdarzenia typu sesja (waga 0).
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "data_model.h"

namespace tablica {

constexpr int kCalLabelMax = 11;   // etykieta w widoku dnia, np. "REW.WIG20"
constexpr int kCalWeekMax = 5;     // skrót w widoku tygodnia
constexpr int kCalMonthMax = 3;    // trzy znaki w widoku miesiąca
constexpr int kCalValueMax = 7;    // POP i WYN, np. "+100K"
constexpr int kCalNoteMax = 11;    // "POSIEDZENIE"
constexpr int kCalMaxUndated = 12;

struct CalEvent {
  int32_t day = 0;               // dni od 1.01.1970, data w Warszawie
  int64_t utcMs = kNoTime;       // kNoTime: brak godziny (sesja skrócona: godzina zamknięcia)
  int16_t minute = -1;           // minuta doby w Warszawie albo -1, gdy brak godziny
  uint8_t importance = 0;        // 0-3 (0: sesja giełdy)
  uint8_t hourStatus = 0;        // 0 brak, 1 zwyczajowa, 2 potwierdzona (godzina_status)
  bool bank = false;             // decyzja banku: "POP>WYN"
  bool star = false;             // data przykładowa: gwiazdka przy etykiecie
  bool session = false;          // dzień giełdy (zamknięty albo skrócony)
  bool closed = false;           // sesja: zamknięta cały dzień
  bool noResult = false;         // bank bez źródła WYN (pole bez_zrodla): nie ostrzegamy o braku WYN
  char country[3] = {};
  char label[kCalLabelMax + 1] = {};
  char week[kCalWeekMax + 1] = {};
  char month[kCalMonthMax + 1] = {};  // puste: zdarzenie bez miejsca w widoku miesiąca
  char pop[kCalValueMax + 1] = {};
  char actual[kCalValueMax + 1] = {};  // WYN, puste do publikacji
  char note[kCalNoteMax + 1] = {};     // tekst w kolumnie wartości zamiast POP i WYN
  char timeText[kCalWeekMax + 1] = {};  // tekst w kolumnie godziny, gdy godziny nie ma (np. "DZIEN")
};

struct CalendarData {
  int64_t generatedMs = kNoTime;
  bool mock = false;
  std::vector<CalEvent> events;  // w kolejności pliku: zdarzenia, potem sesje
  // Pozycje listy YAML bez daty (diagnostyka pilota): "KRAJ ETYKIETA".
  std::vector<std::string> undated;
};

// Przy błędzie `out` zostaje bez zmian.
ParseStatus parseCalendar(std::string_view json, CalendarData& out);

// Zdarzenia jednego dnia w kolejności z makiety: według godziny (bez godziny na końcu), potem ważność malejąco;
// remis zostaje w kolejności pliku. `monthOnly`: tylko zdarzenia z etykietą miesiąca.
std::vector<const CalEvent*> calendarDay(const CalendarData& data, int32_t day, bool monthOnly = false);

// Diagnostyka decyzji banków: zdarzenie rodzaju bank z godziną i ważnością >= 2, bez WYN, którego termin minął o więcej niż
// kBankLateAfterMs i mniej niż kBankLateUntilMs temu, daje jedną linię "KRAJ ETYKIETA: decyzja GG:MM (DD.MM), brak WYN N min po
// terminie" (czas warszawski). Znika po pojawieniu się WYN albo po 14 dniach. Pozycje bez godziny (BoJ, RPP) i z polem bez_zrodla
// (np. konferencja NBP, która nie ma źródła WYN) nie dają ostrzeżenia. nowMs < 0 (czas nieznany): brak linii.
constexpr int64_t kBankLateAfterMs = 30 * 60 * 1000;
constexpr int64_t kBankLateUntilMs = 14LL * 24 * 60 * 60 * 1000;
constexpr int kCalMaxLate = 6;
std::vector<std::string> calendarDiagnostics(const CalendarData& data, int64_t nowMs);

// Minuta od 1.01.1970 (UTC), w której zdarzenie się zaczyna, albo -1.
int64_t calendarEventMinute(const CalEvent& e);

}  // namespace tablica
