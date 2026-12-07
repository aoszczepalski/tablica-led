#pragma once
// Ustawienia tablicy (później edytowane w panelu na telefonie). Wartości domyślne: docs/01_ekrany.md.
#include <cstdint>

#include "custom_content.h"

namespace tablica {

// Plan własny użytkownika (edytor w pilocie, docs/19_plan_doby_edytor.md). Dwa rodzaje dni: dni robocze (pon-pt, także
// święta w środku tygodnia) i weekend (sob-nd), każdy to cykl przedziałów pokrywający dobę kalendarzową (czas warszawski).
// Przedział i trwa od start[i] do start[i+1], ostatni do północy, a od północy do start[0] obowiązuje ostatni (więc 22-7 to
// jeden wpis). O północy obowiązuje plan następnego dnia. Siatka 15 minut (start 0-95). Bez alokacji, kopiowalne.
constexpr int kPlanSlotMin = 15;
constexpr int kPlanSlots = 96;
constexpr int kPlanMaxEntries = 12;  // na rodzaj dnia
constexpr int kPlanCodeNight = 200;  // wzór CYKL NOCNY (niebo 30 min, potem Układ, mapa, niebo, mapa); inne kody to wiersz tabeli wyboru
constexpr int kPlanFlagMapWindows = 1;  // tylko przy Notowaniach: mapa o :00 i :30 na 2 minuty (w sezonie F5)
struct PlanEntry {
  unsigned char start = 0;  // kwadrans doby 0-95
  unsigned char code = 0;   // wiersz tabeli wyboru (core/screen_choice, 0 = NOTOWANIA jako ekran) albo kPlanCodeNight
  unsigned char flags = 0;
};
struct UserPlan {
  bool enabled = false;      // false: plan domyślny (pozostałe pola ignorowane)
  bool holidayF5 = true;     // od 1.12 do 6.01 w okienkach mapy ekran F5 zamiast mapy
  unsigned char count[2] = {0, 0};  // liczba przedziałów: [0] dni robocze, [1] weekend
  PlanEntry entries[2][kPlanMaxEntries];
};

// Plan doby, czas warszawski. Godziny w minutach od północy, długości w minutach.
struct Schedule {
  int dayStartMin = 7 * 60;
  int nightStartMin = 22 * 60;
  int mapEveryMin = 30;  // w dzień mapa co tyle minut od północy (30: o :00 i :30), 0 = nigdy
  int mapDayMin = 2;
  int skyIntroMin = 30;  // sam Księżyc na początku nocy
  // Cykl nocny: Układ, mapa, Księżyc, mapa.
  int solarMin = 5;
  int mapNightMin = 15;
  int skyMin = 5;
  // Zamiast planu przez całą dobę ekran Mandelbrota (jasność dzienna i nocna według godzin).
  bool onlyMandelbrot = false;
  // Zamiast planu przez całą dobę sam ekran Notowania (w nocy przyciemniony wg jasności nocnej). Mapa, niebo, Układ, F5
  // i Mandelbrot wtedy tylko na żądanie z pilota. Rdzeń ma tu false (pełny plan); tablica ustawia true (pamiec.cpp).
  bool onlyQuotes = false;
  // Plan własny z pilota (UserPlan). Pierwszeństwo: onlyMandelbrot, potem plan własny, potem onlyQuotes, potem plan wbudowany.
  UserPlan plan;
};

// Model poboru prądu paneli (ampery przy 5 V). Domyślne wartości to szacunek z docs/02_sprzet.md;
// po pomiarze watomierzem można je skalibrować (core/power_estimate: calibratedPower).
struct PowerModel {
  double idleAmps = 0.8;        // cztery panele, czarny ekran
  double fullWhiteAmps = 16.0;  // ile dochodzi przy pełnej bieli na pełnej jasności
};

struct Settings {
  Schedule schedule;
  int brightnessDay = 100;  // procent
  int brightnessNight = 25;
  int colorBits = 8;  // głębia koloru panelu na kanał, 1-8
  // Kolory zmian na ekranie Dzień (strzałki, zmiany w %): 0 zielony i czerwony, 1 cyjan i pomarańcz (dla osób słabo
  // odróżniających czerwień i zieleń). Stan i otwarcie rynku zostają zielone i czerwone.
  int changePalette = 0;
  // Własny napis i odliczania z pilota (C5, docs/20_c5_napis_odliczanie.md): trwałe, tablica wczytuje je z pamięci.
  CustomContent custom;
  // Poniższe dwa ustawia pilot przy rysowaniu (withRemote, applyPlanView), nie są zapisywane.
  bool textOnStrip = false;  // napis zamiast paska Notowań
  int64_t viewEndMs = 0;     // koniec wyboru ekranu na czas (UTC), 0: nie dotyczy
  // Maszyna czasu pilota: ekrany pokazują czas inny niż bieżący, więc zamiast zegara jest data (ustawia withRemote, nie zapisuje się).
  int pinnedCountry = -1;     // pilot: kraj przypięty w pierwszym wierszu rotacji (indeks kRotation), -1 brak
  bool tickerPaused = false;  // pilot: pasek notowań stoi
  int tickerSpeed = 1;        // pilot: tempo paska, 0 = 0,5x, 1 = 1x, 2 = 2x
  bool timeShifted = false;
  // Wybór ekranu w pilocie (core/screen_choice): grupa i widok, -1 i -1 to brak wyboru (plan doby). To jest stan
  // trwały (zapis w pamięci nieulotnej), niezależny od czasowego nadpisania ekranu w Remote. Wybrany ekran zostaje
  // do zmiany przez właściciela; po starcie Remote odtwarza go z tych pól (restoreChoice).
  int pinnedGroup = -1;
  int pinnedView = -1;
  int fadeMs = 0;     // wygaszenie na zmianie ekranu, 0 = zwykłe przełączenie
  // Klatki, które wzięłyby więcej, są automatycznie przyciemniane (ampery przy 5 V).
  double powerLimitAmps = 3.5;
  PowerModel power;
  // Paleta ekranu Mandelbrota: 0 złoto i błękit, 1 lód, 2 szarości.
  int mandelbrotPalette = 0;
  // Ekran heat map: numer planszy (0 S&P500, 1 WIG, 2 STOXX600, 3 KRYPTO) albo -1 rotacja co kHeatBoardMs.
  int heatBoard = -1;
  // Heat mapy w liście pilota: domyślnie wyłączone (tablica pobiera heatmapy.json tylko, gdy ekran jest w planie albo włączony).
  bool heatEnabled = false;
  // Ekran KALENDARZ: widok 0 dzień, 1 tydzień, 2 miesiąc (ustawia go wybór ekranu w pilocie, core/screen_choice).
  int calendarView = 0;
  // Ekran F8: próby z samolotami na żywo i znacznik domu na mapie (tylko w ustawieniach tablicy).
  bool f8Enabled = false;
  bool homeShown = false;
  // Pilot z telefonu: serwer HTTP w sieci domowej, WiFi stale włączone (docs/06_decyzje.md).
  bool remoteEnabled = false;
  double homeLatitude = 0, homeLongitude = 0;
  // Automatyczna jasność z czujnika światła (core/light, docs/12_obudowa_czujnik_zasilanie.md). Domyślnie
  // wyłączona. Liczby poniżej to punkt startowy do dostrojenia na sprzęcie (za akrylem trzeba więcej jasności).
  bool autoBrightness = false;
  double lightDarkLux = 5;       // poniżej tego światła jasność minimalna
  double lightBrightLux = 400;   // od tego światła jasność maksymalna
  int lightMinPercent = 5;
  int lightMaxPercent = 100;
  double lightSmoothSec = 10;    // stała czasu wygładzania odczytu (sekundy)
  double lightHysteresis = 3;    // zmiana jasności zaczyna się dopiero od takiej różnicy (punkty procentowe)
  double lightSlewPerSec = 5;    // najszybsza zmiana jasności (punkty procentowe na sekundę)
  double lightSelfLuxFull = 0;   // lux zmierzone przez czujnik od samych paneli przy pełnej bieli i jasności; 0 = bez korekty
  // Jasność według Słońca (core/light, docs/01_ekrany.md): płynnie między nocną a dzienną zależnie od wysokości
  // Słońca w miejscu tablicy. Plan ekranów (godziny dnia i nocy) bez zmian. Czujnik światła ma pierwszeństwo.
  bool sunBrightness = true;
  double sunDayAltitude = 6;     // od tej wysokości Słońca (stopnie) pełna jasność dzienna
  double sunNightAltitude = -6;  // poniżej tej wysokości jasność nocna
  // Miejsce obserwacji nieba (domyślnie Warszawa), stopnie.
  double latitude = 52.23;
  double longitude = 21.01;
};

// Poprawia wartości spoza zakresu, żeby reszta rdzenia nie musiała ich sprawdzać.
Settings sanitized(const Settings& in);

}  // namespace tablica
