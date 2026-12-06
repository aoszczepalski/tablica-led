#pragma once
// Zmiana sieci WiFi z portalu (podsumowanie zapisu). Od 6.12.2026 zmiana NIE jest cofana samoczynnie: dawna próba
// 2-minutowa ("wróć do poprzedniej sieci") usunięta, bo druga sieć bywa wpisana z wyprzedzeniem, poza zasięgiem,
// i cofanie skasowałoby ją. Zostały: wykrycie zmiany i podsumowanie dla strony potwierdzenia.
// Bez Arduino: testowane na komputerze (tests/test_portal_siec.cpp).
#include <cstdint>
#include <string>

#include "konfiguracja.h"

namespace tablica {
namespace fw {

// Nazwa albo hasło sieci się różnią.
bool networkChanged(const DeviceConfig& before, const DeviceConfig& after);

// Co zmieniło zapisanie formularza, po ludzku, po jednym wierszu (bez haseł i tokenów). notes: uwagi z applyForm.
std::string changesSummary(const DeviceConfig& before, const DeviceConfig& after, const std::string& notes);

}  // namespace fw
}  // namespace tablica
