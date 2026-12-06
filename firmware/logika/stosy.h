#pragma once
// Rozmiary stosów zadań w jednym miejscu (audyt C-09): te same stałe idą do xTaskCreate i do etykiet w Diagnostyce,
// więc podpis rozmiaru nie rozjedzie się z prawdziwym stosem. Bajty, pamięć wewnętrzna.
#include <cstddef>
#include <cstdint>
#include <string>

namespace tablica {
namespace fw {

constexpr int kStackLoop = 16 * 1024;     // loopTask: rysowanie (SET_LOOP_TASK_STACK_SIZE w main.cpp)
constexpr int kStackFetch = 10240;        // pobieranie
constexpr int kStackSupervisor = 6144;    // nadzor
constexpr int kStackPilot = 5120;         // pilot (start serwera, tętno)
constexpr int kStackHttpd = 7168;         // httpd (esp_http_server, wszystkie zapytania pilota)
constexpr int kStackCompute = 4096;       // liczenie (druga połowa Mandelbrota)
constexpr int kStackPlanes = 8192;        // samoloty (F8)

// Jedna linia Diagnostyki: "nazwa: rozmiar stosu B, wolne co najmniej N B".
std::string taskStackLine(const char* name, int sizeBytes, uint32_t freeBytes);
// To samo do podanego bufora (bez tymczasowego napisu).
void taskStackLineInto(char* out, size_t capacity, const char* name, int sizeBytes, uint32_t freeBytes);

}  // namespace fw
}  // namespace tablica
