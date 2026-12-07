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
// Co tablica ma teraz do pokazania (heat mapy); pętla rysowania podaje to co obieg. Bez tego wybór ekranu zależnego
// od danych jest odrzucany.
void remoteSetAvailability(const tablica::ChoiceAvailability& avail);
// Odtwarza wybór ekranu zapisany w ustawieniach (raz po wczytaniu ustawień).
void remoteRestoreChoice(const tablica::Settings& settings);
// Cofa wybór do NOTOWAN, gdy ekran stracił dane albo został wyłączony. true: cofnięto (trzeba zapisać pusty wybór).
bool remoteValidateChoice(const tablica::Settings& settings);
// Zapisuje bieżący wybór ekranu w pamięci nieulotnej (po zmianie wyboru i po jego cofnięciu).
void remoteSaveChoice();
// Plan własny doby (edytor w pilocie, docs/19_plan_doby_edytor.md): raz po wczytaniu ustawień (z pamięci nieulotnej),
// potem zmienia go pilot (POST /api/plan). Pętla rysowania pobiera aktualny plan co obieg (kopia, bez alokacji) i numer
// zapisu (rośnie z każdą zmianą; nullptr: bez numeru).
void remoteInitPlan(const tablica::UserPlan& plan);
void remoteGetPlan(tablica::UserPlan& out, uint32_t* version);
// Własny napis i odliczania (C5): raz po wczytaniu ustawień, potem zmienia je pilot. Pętla rysowania kopiuje je co obieg.
void remoteInitContent(const tablica::CustomContent& content);
// Alarmy cen (C6): progi po starcie, a potem w każdym obiegu pętli rysowania (z blokadą danych) ocena i banery.
void remoteInitAlarms(const tablica::AlarmConfig& config);
void remoteUpdateAlarms(const tablica::BoardData& data, int64_t nowMs, tablica::AlarmBanners& banners,
                        tablica::fw::AlarmStatus& status);
void remoteGetContent(tablica::CustomContent& out);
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
