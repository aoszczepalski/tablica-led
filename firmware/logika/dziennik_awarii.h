#pragma once
// Dziennik awarii przeżywający restart (zapis w NVS robi firmware/src/wspolne/pamiec.cpp). Tu tylko logika tekstu:
// ostatnie 10 wpisów, jeden wpis to jedna linia (bez znaków nowej linii), najnowszy na końcu.
#include <string>
#include <vector>

namespace tablica {
namespace fw {

constexpr int kCrashLogEntries = 10;
constexpr size_t kCrashLogEntryMax = 240;  // dłuższe wpisy są obcinane

// Dodaje wpis do zapisanego tekstu i zwraca nowy tekst (najwyżej kCrashLogEntries linii).
// merge = true: gdy poprzedni wpis ma ten sam rodzaj (drugie pole "czas | opis | ..." do pierwszego przecinka),
// zastępuje go zamiast dopisywać, żeby powtarzające się próby (np. łączenia WiFi co 10 s) nie wypchnęły reszty.
std::string appendCrashLog(const std::string& stored, const std::string& entry, bool merge = false);
// Rodzaj wpisu: drugie pole do pierwszego przecinka, pusty, gdy wpis nie ma takiego pola.
std::string crashLogKind(const std::string& entry);
// Linie zapisanego tekstu, od najstarszej do najnowszej.
std::vector<std::string> crashLogLines(const std::string& stored);

// Wpisy zrobione przed synchronizacją czasu mają zamiast godziny "bez czasu #<znacznik>" i czas pracy "praca Ns".
// Po synchronizacji uzupełnia je godziną: bootEpochS (czas startu = teraz - czas pracy) + N. Wpisy z innym znacznikiem
// (z poprzednich uruchomień) zostają bez czasu, bo nie znamy ich startu.
std::string untimedMarker(unsigned tag);  // "bez czasu #a3f1"
std::string fillUntimedEntries(const std::string& stored, unsigned tag, int64_t bootEpochS);

}  // namespace fw
}  // namespace tablica
