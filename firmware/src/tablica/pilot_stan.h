#pragma once
// Wspólny stan serwera pilota: czytają go i serwer (pilot_serwer.cpp), i trasy (pilot_trasy.cpp). Zmienne są
// `inline` (C++17), więc oba pliki widzą te same obiekty.

#include "pilot_serwer.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <esp_system.h>
#include <esp_timer.h>

#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <string_view>

#include "aktualizacja_sprzet.h"
#include "alarmy_zapis.h"
#include "dziennik_awarii.h"
#include "lacze.h"
#include "nadzor_lacza.h"
#include "pamiec_modelu.h"
#include "pilot_odpowiedz.h"
#include "napis_zapis.h"
#include "plan_zapis.h"
#include "rysowanie.h"
#include "samotest.h"
#include "pomiar_ciszy.h"
#include "stosy.h"
#include "pilot_strona.h"
#include "samoloty.h"
#include "siec.h"
#include "wifi_sieci.h"
#include "wspolne/pamiec.h"

namespace tablica {
namespace pilot_detail {


inline constexpr size_t kCrashLogLineMax = 240;

inline const char* resetReasonName(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "wlaczenie zasilania";
    case ESP_RST_EXT: return "reset zewnetrzny";
    case ESP_RST_SW: return "restart z programu";
    case ESP_RST_PANIC: return "awaria programu (panic)";
    case ESP_RST_INT_WDT: return "watchdog przerwan";
    case ESP_RST_TASK_WDT: return "watchdog zadania";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "wybudzenie ze snu";
    case ESP_RST_BROWNOUT: return "spadek napiecia (brownout)";
    case ESP_RST_SDIO: return "reset SDIO";
    default: return "nieznany";
  }
}

inline SemaphoreHandle_t lock = nullptr;  // chroni stan sterowania, stan do pokazania i parowanie
inline Remote remote;
inline ChoiceAvailability choiceAvail;  // pod Guard; ustawiane z pętli rysowania (remoteSetAvailability)
inline fw::StatusBuffer* statusBuffer = nullptr;  // stan do pokazania i stały bufor JSON; tworzony w beginRemote (po ustawieniu progu PSRAM)
inline fw::PilotAuth auth;
inline fw::RefreshLimiter refreshLimiter;
// Plan własny doby (edytor w pilocie): źródłem prawdy w czasie pracy jest ten obiekt (pod Guard), zapis w pamięci
// nieulotnej robi handler. Pętla rysowania kopiuje go co obieg (remoteGetPlan). Bufory odpowiedzi i szkicu są stałe:
// używa ich tylko zadanie serwera (jedno), więc zapytania o plan nie alokują.
inline UserPlan livePlan;
inline uint32_t planVersion = 0;
inline std::string drawJson;  // stały bufor odpowiedzi /api/rysunki (kDrawListJsonCapacity, jeden blok w PSRAM)
inline std::string planJson;  // stały bufor odpowiedzi /api/plan (kPlanJsonCapacity, jeden blok w PSRAM)
inline UserPlan planDraft;
inline CustomContent liveContent;  // napis i odliczania (C5), pod Guard; zapis w pamięci nieulotnej robi handler

// Alarmy cen (C6), pod Guard: progi, stany i chwila ostatniej oceny. Jeden obiekt w PSRAM (beginRemote).
struct AlarmEngine {
  AlarmConfig config;
  AlarmState state;
  int64_t evaluatedMs = 0;
  bool dirty = true;  // zmienione progi: ocenić w najbliższym obiegu
};
inline AlarmEngine* alarmEngine = nullptr;
inline std::string alarmJson;  // stały bufor odpowiedzi /api/alarmy (kAlarmJsonCapacity, jeden blok w PSRAM)
inline Settings planScratch;
inline int64_t lastPlanSaveMs = -1000000;

inline const fw::DeviceConfig* config = nullptr;
inline const FrameBuffer* frameSource = nullptr;
inline void (*refreshHook)() = nullptr;
inline httpd_handle_t httpServer = nullptr;  // esp_http_server: kilka połączeń naraz, najstarsze nieużywane zamykane (lru_purge)
inline httpd_req_t* req = nullptr;           // zapytanie obsługiwane teraz; wszystkie obsługuje jedno zadanie serwera
inline volatile bool mdnsRunning = false;
// Pamięć wewnętrzna zmieniona przez ponowne uruchomienia mDNS (bez pierwszego): suma różnic wolnej pamięci i bloków (Diagnostyka).
inline int32_t mdnsRestartFreeDelta = 0;
inline int32_t mdnsRestartBlockDelta = 0;
inline uint32_t mdnsMeasuredRestarts = 0;

inline fw::LinkSupervisor supervisor;  // używany w zadaniu nadzoru; odczyt w handleStatus pod blokadą
// Zadanie serwera zwiększa licznik obiegów, nadzór patrzy, czy rośnie (bez żadnych zapytań HTTP do siebie).
inline volatile uint32_t serverHeartbeat = 0;
inline volatile uint32_t requestsHandled = 0;
inline volatile bool serverRestartRequested = false;
inline std::string savedIp;            // ostatni adres zapisany w pamięci nieulotnej

// Czas monotoniczny (nie zawija się po 49 dniach jak millis()): okna PIN-u i przerwy.
inline int64_t monotonicMs() { return esp_timer_get_time() / 1000; }

struct Guard {
  Guard() { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(lock); }
};

inline void securityHeaders(bool page) {
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(req, "Referrer-Policy", "no-referrer");
  if (page) {
    httpd_resp_set_hdr(req, "Content-Security-Policy",
                       "default-src 'self'; img-src 'self' data:; style-src 'self'; script-src 'self'; "
                       "connect-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'");
  }
}

inline const char* statusLine(int code) {
  switch (code) {
    case 200: return "200 OK";
    case 400: return "400 Bad Request";
    case 401: return "401 Unauthorized";
    case 403: return "403 Forbidden";
    case 404: return "404 Not Found";
    case 409: return "409 Conflict";
    case 413: return "413 Payload Too Large";
    case 410: return "410 Gone";
    case 421: return "421 Misdirected Request";
    case 429: return "429 Too Many Requests";
    case 503: return "503 Service Unavailable";
    default: return "500 Internal Server Error";
  }
}

// Nagłówek zapytania do bufora na stosie (bez alokacji). Zwraca długość, 0: brak nagłówka, -1: za długi na bufor.
inline int headerInto(const char* name, char* buffer, size_t capacity) {
  const size_t length = httpd_req_get_hdr_value_len(req, name);
  if (length == 0) return 0;
  if (length + 1 > capacity) return -1;
  if (httpd_req_get_hdr_value_str(req, name, buffer, capacity) != ESP_OK) return 0;
  return static_cast<int>(length);
}

inline bool hasHeader(const char* name) { return httpd_req_get_hdr_value_len(req, name) > 0; }

// Parametr z już wczytanego adresu (?c=...&v=...); wartości pilota to nazwy, liczby i PIN, więc bez dekodowania znaków %.
// Widok wskazuje na `value` (pusty, gdy parametru nie ma).
inline std::string_view queryArg(const char* query, const char* key, char* value, size_t capacity) {
  if (query == nullptr || httpd_query_key_value(query, key, value, capacity) != ESP_OK) return std::string_view();
  return std::string_view(value);
}

// Pamięć wewnętrzna wokół obsługi zapytań (Diagnostyka). Mierzymy stan netto: po serii zapytań i pauzie
// kPauseMs, a nie w trakcie (w trakcie zajęte są bufory gniazd, które po zapytaniu wracają).
inline constexpr uint32_t kPauseMs = 2000;
struct RequestMemory {
  uint32_t count = 0;           // zapytań od startu
  uint32_t bursts = 0;          // zakończonych serii (zapytania rozdzielone pauzą)
  int32_t lastNet = 0;          // bajty: wolne po pauzie minus wolne przed serią (ujemne: zajęło)
  int32_t worstNet = 0;         // największe zajęcie netto po serii (bajty, dodatnie)
  int32_t sinceStartNet = 0;    // wolne po ostatniej pauzie minus wolne przed pierwszym zapytaniem
  int32_t worstDrop = 0;        // największe zajęcie w trakcie jednego zapytania (bajty)
  uint32_t worstBlockLoss = 0;  // największy spadek największego wolnego bloku w jednym zapytaniu
  uint32_t stackFree = 0xffffffffu;  // najmniej wolnego stosu zadania serwera (bajty)
  uint32_t openSockets = 0;     // otwarte połączenia klientów teraz (po ostatnim zapytaniu)
  uint32_t peakSockets = 0;     // najwięcej naraz
};
inline RequestMemory requestMemory;
inline bool burstOpen = false;
inline bool startFreeKnown = false;
inline uint32_t burstStartFree = 0, startFree = 0, burstLastMs = 0, requestFree = 0, requestBlock = 0;
inline fw::SilenceMeter silence;                          // pamięć po 130 s ciszy, tylko przy zamkniętych gniazdach (inaczej: pomiar niemożliwy)
inline volatile uint32_t socketsOpen = 0, lastCloseMs = 0;  // liczone przez open_fn i close_fn serwera
// Połączenie zamknięte jako pierwsze przez tablicę zostaje po jej stronie w TIME_WAIT przez 2 x MSL. W lwIP (ESP-IDF)
// MSL to CONFIG_LWIP_TCP_MSL, domyślnie 60 s, więc TIME_WAIT trwa 120 s, a nie 60 s: pomiar po 70 s ciszy (do 6.12.2026, kSettleMs 70000)
// był za wczesny i pokazywał jeszcze nie zwolnione bloki (-4,8 KB po 93 zapytaniach). Okno pomiaru: 2 x 60 s plus zapas.
inline constexpr uint32_t kSettleMs = 130000;
inline constexpr int kMaxSockets = 4;

// Kto zamknął połączenie pierwszy (close_fn serwera): klient (FIN przed naszym zamknięciem: po naszej stronie nie
// ma TIME_WAIT) albo my (czas oczekiwania, wyparcie najstarszego gniazda przy pełnej tablicy, błąd: TIME_WAIT 120 s po
// naszej stronie, kilkaset bajtów pamięci wewnętrznej na połączenie). Liczone z podglądu gniazda (MSG_PEEK) tuż przed close().
inline volatile uint32_t closedByClient = 0, closedByServer = 0, closedOther = 0;
inline esp_err_t openSession(httpd_handle_t, int) {
  socketsOpen = socketsOpen + 1;
  return ESP_OK;
}
inline void closeSession(httpd_handle_t, int fd) {
  if (socketsOpen > 0) socketsOpen = socketsOpen - 1;
  lastCloseMs = millis();
  char probe;
  const int got = recv(fd, &probe, 1, MSG_PEEK | MSG_DONTWAIT);
  if (got == 0) closedByClient = closedByClient + 1;
  else if (got < 0 && (errno == EWOULDBLOCK || errno == EAGAIN)) closedByServer = closedByServer + 1;
  else closedOther = closedOther + 1;  // reset, błąd albo nieodczytane dane
  close(fd);
}

inline void noteRequestStart() {
  requestFree = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  requestBlock = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  silence.cancel();  // nowa seria przed upływem 130 s: poprzedniej nie rozliczamy po ciszy
  if (!burstOpen) {
    burstOpen = true;
    burstStartFree = requestFree;
    if (!startFreeKnown) {
      startFreeKnown = true;
      startFree = requestFree;
    }
  }
}

inline void noteRequestEnd() {
  const uint32_t freeNow = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  const uint32_t blockNow = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  requestMemory.count = requestMemory.count + 1;
  const int32_t drop = static_cast<int32_t>(requestFree) - static_cast<int32_t>(freeNow);
  if (drop > requestMemory.worstDrop) requestMemory.worstDrop = drop;
  if (requestBlock > blockNow && requestBlock - blockNow > requestMemory.worstBlockLoss) {
    requestMemory.worstBlockLoss = requestBlock - blockNow;
  }
  const uint32_t stack = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr));
  if (stack < requestMemory.stackFree) requestMemory.stackFree = stack;
  burstLastMs = millis();
  int fds[kMaxSockets];
  size_t clients = kMaxSockets;
  if (httpServer != nullptr && httpd_get_client_list(httpServer, &clients, fds) == ESP_OK) {
    requestMemory.openSockets = static_cast<uint32_t>(clients);
    if (requestMemory.openSockets > requestMemory.peakSockets) requestMemory.peakSockets = requestMemory.openSockets;
  }
}

// Wołane z zadania pilota co 50 ms: po pauzie bez zapytań zamyka serię i liczy stan netto.
inline void noteQuietPeriod() {
  if (!burstOpen) {
    silence.tick(millis(), static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)), socketsOpen, lastCloseMs, kSettleMs);
  }
  if (!burstOpen || millis() - burstLastMs < kPauseMs) return;
  burstOpen = false;
  silence.arm(burstStartFree, burstLastMs);
  const int32_t freeNow = static_cast<int32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  requestMemory.bursts = requestMemory.bursts + 1;
  requestMemory.lastNet = freeNow - static_cast<int32_t>(burstStartFree);
  if (-requestMemory.lastNet > requestMemory.worstNet) requestMemory.worstNet = -requestMemory.lastNet;
  requestMemory.sinceStartNet = freeNow - static_cast<int32_t>(startFree);
}
inline std::string startStages[6];  // pamięć wewnętrzna na kolejnych etapach startu pilota
inline int startStageCount = 0;

inline void markStart(const char* name) {
  if (startStageCount >= 6) return;
  multi_heap_info_t info;
  heap_caps_get_info(&info, MALLOC_CAP_INTERNAL);
  char text[96];
  snprintf(text, sizeof text, ": %u B wolne, blok %u B, bloki zajęte %u", static_cast<unsigned>(info.total_free_bytes),
           static_cast<unsigned>(info.largest_free_block), static_cast<unsigned>(info.allocated_blocks));
  startStages[startStageCount++] = std::string(name) + text;
}

inline fw::LineList crashLogCached;
inline volatile bool crashLogDirty = true;

}  // namespace pilot_detail
}  // namespace tablica
