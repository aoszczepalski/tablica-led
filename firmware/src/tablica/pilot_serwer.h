#pragma once
// Pilot z telefonu: ręczne sterowanie tablicą (stan w pamięci) i serwer HTTP w sieci domowej.
// Zasady: tylko sieć lokalna, parowanie PIN-em pokazanym na tablicy, ciasteczko w telefonie, nic nie
// wystawiamy do internetu. Logika (PIN, ciasteczka, adresy, JSON) w logika/pilot.{h,cpp}, z testami.
#include <string>

#include "framebuffer.h"
#include "konfiguracja.h"
#include "pilot.h"  // logika/pilot.h (nie ten plik)
#include "remote.h"

// Stan ręcznego sterowania. Działa zawsze (też bez serwera: próba F8 z portalu), wołać raz na początku.
bool beginRemote();
bool remoteApply(const tablica::Command& command, int64_t nowMs, const tablica::Settings& settings);
// Aktualny stan; nadpisanie, którego czas minął, jest już zakończone.
tablica::Remote remoteGet(int64_t nowMs);

// Serwer pilota. `frame` to klatka rysowana przez pętlę główną (czytana bez blokady: podgląd może mieć
// drobne rozerwanie), `refreshData` budzi zadanie pobierania danych. false: nie ma jak uruchomić.
bool beginPilot(const tablica::fw::DeviceConfig& config, const tablica::FrameBuffer* frame, void (*refreshData)());

// Pętla główna podaje stan raz na sekundę (reszta pól: czas, pamięć i WiFi serwer dopisuje sam).
void pilotReport(const tablica::fw::PilotStatus& status);
// PIN do pokazania na tablicy (pusty, gdy nikt nie paruje).
std::string pilotPin();

// Wpis do dziennika awarii (NVS) z czasem pracy, wolną pamięcią i powodem ostatniego restartu; wołać tez przy starcie.
void pilotLogEvent(const char* text, bool merge = false);
// Po synchronizacji czasu: uzupełnia godziną wpisy tego uruchomienia zapisane bez czasu (raz).
void pilotFillLogTimes();
