#pragma once
// Plan własny doby w firmware: format zapisu w pamięci nieulotnej (blob "planu"), format treści polecenia z pilota
// (to samo w zapisie szesnastkowym, bez sumy kontrolnej) i odpowiedź GET /api/plan. Bez Arduino, testowane na komputerze
// (tests/test_plan_uzytkownika.cpp). Opis: docs/19_plan_doby_edytor.md.
//
// Format ładunku (payload), bajty:
//   0: wersja formatu (1)
//   1: flagi globalne, bit 0: F5 zamiast mapy w okienkach w sezonie świątecznym
//   2: liczba przedziałów dni roboczych (1-12)
//   3: liczba przedziałów weekendu (1-12)
//   potem 3 bajty na przedział (najpierw dni robocze, potem weekend): kwadrans początku (0-95), kod ekranu, flagi
// Blob w NVS to ładunek i dwa bajty sumy CRC16 (CCITT-FALSE, big endian). Rozmiar: 4 + 3 n + 2, od 12 do 78 bajtów.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "screen_choice.h"
#include "settings.h"

namespace tablica {
namespace fw {

constexpr uint8_t kPlanFormatVersion = 1;
constexpr size_t kPlanHeaderBytes = 4;
constexpr size_t kPlanPayloadMax = kPlanHeaderBytes + 3 * 2 * kPlanMaxEntries;  // 76
constexpr size_t kPlanBlobMax = kPlanPayloadMax + 2;                            // 78
constexpr size_t kPlanHexMax = kPlanPayloadMax * 2;                             // 152 znaki
constexpr size_t kPlanBodyMax = 256;  // najdłuższa treść polecenia (hex z zapasem na białe znaki); dłuższe: odrzucone
constexpr size_t kPlanJsonCapacity = 2048;  // stały bufor odpowiedzi /api/plan (najdłuższa ok. 0,8 KB)

enum class PlanDecode : uint8_t { kOk, kBadLength, kBadVersion, kBadCrc, kInvalid, kBadHex };

uint16_t crc16(const uint8_t* data, size_t size);

// Ładunek planu do bufora (cap >= kPlanPayloadMax). Zwraca długość, 0 gdy plan niepoprawny albo wyłączony.
size_t encodePlanPayload(const UserPlan& plan, uint8_t* out, size_t cap);
// Ładunek plus CRC (cap >= kPlanBlobMax): to, co idzie do NVS.
size_t encodePlanBlob(const UserPlan& plan, uint8_t* out, size_t cap);

PlanDecode decodePlanPayload(const uint8_t* data, size_t size, UserPlan& out);
PlanDecode decodePlanBlob(const uint8_t* data, size_t size, UserPlan& out);
// Treść polecenia z pilota: ładunek w zapisie szesnastkowym (małe lub duże litery, białe znaki na końcu ignorowane).
PlanDecode decodePlanHex(std::string_view hex, UserPlan& out);

// Powód odrzucenia po polsku (bez znaków cudzysłowu, do pola "powod" w odpowiedzi 400).
const char* planDecodeText(PlanDecode result);

// Odpowiedź GET /api/plan i podglądu: plan w postaci przedziałów oraz to, co plan pokazuje teraz, za godzinę i kiedy się
// zmieni (liczy rdzeń, user_plan.h). `settings` niesie plan (też niezapisany szkic przy podglądzie). Wpisuje do `out`
// bez zwalniania pojemności (stały bufor).
void planJsonInto(std::string& out, const Settings& settings, bool preview, uint32_t version, int64_t nowMs,
                  const ChoiceAvailability& avail);

}  // namespace fw
}  // namespace tablica
