#pragma once
// Dziennik awarii przeżywający restart (zapis w NVS robi firmware/src/wspolne/pamiec.cpp). Tu tylko logika tekstu:
// ostatnie 10 wpisów, jeden wpis to jedna linia (bez znaków nowej linii), najnowszy na końcu.
#include <string>
#include <vector>

namespace tablica {
namespace fw {

constexpr int kCrashLogEntries = 10;
constexpr size_t kCrashLogEntryMax = 200;  // dłuższe wpisy są obcinane

// Dodaje wpis do zapisanego tekstu i zwraca nowy tekst (najwyżej kCrashLogEntries linii).
std::string appendCrashLog(const std::string& stored, const std::string& entry);
// Linie zapisanego tekstu, od najstarszej do najnowszej.
std::vector<std::string> crashLogLines(const std::string& stored);

}  // namespace fw
}  // namespace tablica
