#pragma once
// Plan własny użytkownika (UserPlan z settings.h): sprawdzanie poprawności, zasada "brak danych: NOTOWANIA" i podgląd
// "co plan pokazuje teraz, za godzinę i kiedy się zmieni" (liczy rdzeń, strona pilota tylko pokazuje wynik).
// Opis: docs/19_plan_doby_edytor.md.
#include <cstdint>

#include "scheduler.h"
#include "screen_choice.h"
#include "settings.h"

namespace tablica {

// Czy kod ekranu może być w planie: wiersz tabeli wyboru zaprogramowany i nie "tylko na czas" (F8, Rysowanie odpadają)
// albo wzór CYKL NOCNY. Wzornika diod nie ma w tabeli wyboru, więc też odpada.
bool planCodeAllowed(int code);

// Czy plan jest poprawny: dla obu rodzajów dnia 1-12 przedziałów, początki rosnące (0-95), kody dozwolone, flaga okienek
// mapy tylko przy NOTOWANIACH. Plan wyłączony (enabled == false) jest zawsze poprawny.
bool planValid(const UserPlan& plan);

// Odcinek planu własnego po sprawdzeniu danych: ekran zależny od danych (heat, WIG20, MAG 7, kalendarz) bez danych albo
// wyłączony w ustawieniach zamienia się na NOTOWANIA (jak przy wyborze ekranu). Inne odcinki bez zmian.
Segment planAvailable(const Segment& segment, const Settings& settings, const ChoiceAvailability& avail);

// Co pokazuje plan (nie pilot) o danej chwili, po zasadzie braku danych.
struct PlanMoment {
  Screen screen = Screen::kDay;
  int row = -1;  // wiersz tabeli wyboru (widok kalendarza, plansza heat), -1: ekran bez widoku
  int64_t startMs = 0;
  int64_t endMs = 0;
};
PlanMoment planMomentAt(const Settings& settings, int64_t utcMs, const ChoiceAvailability& avail);

// Pierwszy odcinek po nowMs z innym ekranem albo widokiem (do 24 godzin naprzód). false: plan nie zmienia ekranu.
bool planNextChange(const Settings& settings, int64_t nowMs, const ChoiceAvailability& avail, PlanMoment& out);

// Plansza heat map i widok kalendarza z odcinka planu własnego (dla remote.cpp): -1, gdy nie dotyczy.
int planViewBoard(const Segment& segment);
int planViewCalendar(const Segment& segment);

}  // namespace tablica
