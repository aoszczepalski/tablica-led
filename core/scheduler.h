#pragma once
// Plan doby: co pokazać o danej chwili i z jaką jasnością.
#include <cstdint>

#include "settings.h"

namespace tablica {

enum class Screen : uint8_t {
  kDay = 0,    // ekran dzienny
  kMap = 1,    // mapa świata
  kSky = 2,    // Księżyc i niebo
  kSolar = 3,  // Układ Słoneczny
  kTest = 4,   // wzornik diod (poza planem)
  kXmas = 5,   // świąteczny F5, w sezonie zamiast mapy w dzień
  kMandelbrot = 6,  // hobby F7, na razie poza planem
  kWarsaw = 7,      // hobby F8, Warszawa z samolotami, poza planem
  kHeat = 8,        // heat mapy (4 plansze w rotacji), poza planem
  kWig20 = 9,       // WIG20 (siatka 20 spolek), poza planem, tylko z wyboru w pilocie
  kMag7 = 10,       // MAG 7 (siedem spolek), poza planem, tylko z wyboru w pilocie
  kCalendar = 11,   // kalendarz (dzień, tydzień, miesiąc wg Settings::calendarView), poza planem
  kDrawing = 12,    // rysunek z telefonu (C11), poza planem i pokazem, tylko z wyboru w pilocie
  kText = 13,       // własny napis i odliczania (C5), poza planem domyślnym i pokazem, z wyboru w pilocie i z planu własnego
};
constexpr int kScreenCount = 14;

// Nieprzerwany pokaz jednego ekranu: startMs <= t < endMs (UTC).
struct Segment {
  Screen screen;
  bool night;  // jasność nocna
  int64_t startMs;
  int64_t endMs;
  // Plan własny: wiersz tabeli wyboru (core/screen_choice), z którego pochodzi odcinek, gdy ekran zależy od danych albo
  // widoku (heat, WIG20, MAG 7, kalendarz); -1: nie dotyczy. resolve zamienia go na NOTOWANIA, gdy brak danych.
  int choice = -1;
};

// Sezon świąteczny (czas warszawski): od 1.12 do 6.01 włącznie.
constexpr bool isHolidaySeason(int month, int day) { return month == 12 || (month == 1 && day <= 6); }

// Odcinek planu obejmujący chwilę utcMs. `schedule` musi być po sanitized().
Segment segmentAt(int64_t utcMs, const Schedule& schedule);

// Kolejne odcinki doby warszawskiej, przycięte do jej granic. Zwraca ich liczbę (najwyżej maxCount).
int daySegments(int year, int month, int day, const Schedule& schedule, Segment* out, int maxCount);

// Jasność w procentach w chwili utcMs należącej do odcinka, z wygaszeniem na jego brzegach.
double brightnessAt(const Segment& segment, int64_t utcMs, const Settings& settings);

}  // namespace tablica
