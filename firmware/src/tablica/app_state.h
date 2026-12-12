#pragma once
// Stan programu tablicy wspólny dla main.cpp (start), frame_loop.cpp (klatka), frame_report.cpp (stan dla pilota)
// i fetch_task.cpp (pobieranie). Zmienne są `inline` (C++17), więc wszystkie pliki widzą te same obiekty.
#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <esp_heap_caps_init.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>

#include <memory>
#include <new>
#include <string>

#include "aktualizacja_sprzet.h"
#include "data_model.h"
#include "ekrany_pomocnicze.h"
#include "f8_siec.h"
#include "fonts/fonts_gen.h"
#include "f8_traffic.h"
#include "lacze.h"
#include "licznik_pobran.h"
#include "nadzor_petli.h"
#include "pliki_dodatkowe.h"
#include "light.h"
#include "portal.h"
#include "pamiec_modelu.h"
#include "pilot_serwer.h"
#include "potwierdzenie.h"
#include "power_estimate.h"
#include "rdzenie.h"
#include "remote.h"
#include "rysowanie.h"
#include "render.h"
#include "samoloty.h"
#include "scheduler.h"
#include "screens/f8_screen.h"
#include "screens/mandelbrot_screen.h"
#include "screens/xmas_screen.h"
#include "siec.h"
#include "stosy.h"
#include "tekst_pierscien.h"
#include "swiatlo.h"
#include "wifi_icon.h"
#include "text.h"
#include "tls_pamiec.h"
#include "wspolne/pamiec.h"
#include "wspolne/panele.h"
#include "wspolne/przycisk.h"

namespace tablica {
namespace app {

inline constexpr const char* kDataFile = "/dane.json";
inline constexpr const char* kSpolkiFile = "/spolki.json";
inline constexpr const char* kCalendarFile = "/kalendarz.json";
inline constexpr const char* kHeatFile = "/heatmapy.json";

inline fw::DeviceConfig config;
inline Panels panels;
inline Button button(3000);
inline FrameBuffer frame;
inline RenderCache* cache = nullptr;
inline BoardData board;
inline SemaphoreHandle_t boardLock = nullptr;
// Alarmy cen (C6): kopia banerów dla klatki i pól stanu pilota, jeden blok w PSRAM (setup).
struct FrameAlarms {
  AlarmBanners banners;
  fw::AlarmStatus status;
};
inline FrameAlarms* frameAlarms = nullptr;
inline volatile const char* netStatus = "CZEKAM NA WIFI";
inline volatile bool fetchNoWifi = false;  // ostatnia próba pobrania nie połączyła się z WiFi
// Próba F8 z portalu (przycisk po restarcie): zastosowana jako polecenie pilota, gdy zegar jest ustawiony.
inline bool f8TrialPending = false;
// Zasoby F8 powstają przy pierwszym pokazie (mapa i widok w PSRAM, zadanie samolotów).
inline F8View* f8View = nullptr;
inline bool f8Ready = false;
inline bool f8Tried = false;
inline bool planesOk = false;
// Ostatnie pobranie dane.json (dla strony pilota): chwila UTC i wynik (0 błąd, 1 nowe, 2 bez zmian, 3 token).
inline volatile int64_t lastFetchMs = 0;
inline volatile int lastFetchState = -1;
inline volatile int64_t lastFetchErrorMs = 0;
// Pliki dodatkowe (spolki.json, kalendarz.json): ostatnia dobra treść i kolejka pobrań (pliki_dodatkowe.h).
// Obie struktury i kolejka są chronione przez boardLock; board.spolki i board.calendar wskazują na te obiekty.
inline std::unique_ptr<SpolkiData> spolkiHeld;
inline std::unique_ptr<CalendarData> calendarHeld;
// Heat mapy (heatmapy.json): plansze i bufory parsowania w PSRAM (ModelInPsram), pamięć wewnętrzna prawie nietknięta.
inline std::unique_ptr<HeatBoards> heatHeld;
inline fw::FetchQueue fetchQueue;
inline volatile bool heatEnabledNow = false;  // Settings::heatEnabled (domyślnie wyłączone): bez tego heat mapy się nie pobierają
inline std::string extraEtag[fw::kExtraFiles];  // tylko zadanie pobierania
inline fw::FetchCounter fetchCounter;  // pobrania na dobę (chroniony przez boardLock), tylko w RAM
inline bool tlsExternal = false;      // bufory mbedTLS w PSRAM (tls_pamiec.cpp)
inline std::string fetchTraceText;    // describeHeapTrace ostatniego pobrania (chroniona przez boardLock; pojemność zarezerwowana w setup)
inline fw::TextRing fetchHistory;  // 5 ostatnich pobrań: czasy etapów i pamięć (chroniona przez boardLock; stałe sloty w PSRAM)
inline std::string fetchFailureText;  // przyczyna ostatniego nieudanego pobrania (chroniona przez boardLock; pojemność zarezerwowana w setup)
inline bool networkReverted = false;          // zawsze false: powrót do poprzedniej sieci usunięty 6.12.2026 (pole stanu zostaje)
inline volatile bool wifiOnlineOnce = false;  // od startu połączono z siecią WiFi
inline volatile uint32_t fetchStackFree = 0;  // najmniejszy wolny stos zadania pobierania (bajty)
inline volatile bool fetchAnswered = false;  // od startu serwer danych odpowiedzial (WiFi dziala)
inline bool panelsStarted = false;
inline bool rolledBack = false;              // poprzednia aktualizacja odrzucona (byl powrot do starszej wersji)
inline bool updatePending = false;           // ten program czeka na potwierdzenie (po aktualizacji OTA)
inline uint32_t framesDrawn = 0;
inline volatile uint32_t loopBeats = 0;  // początek każdego obiegu loop(): nadzór pętli (nadzor_petli.h)
struct ScreenStats {
  volatile uint32_t frames = 0;
  volatile uint64_t totalUs = 0, showUs = 0;
  volatile uint32_t maxUs = 0;
  volatile uint32_t stackFree = 0;  // zapas stosu loopTask po ostatniej klatce tego ekranu, która go obniżyła (Diagnostyka)
};
inline ScreenStats screenStats[kScreenCount];  // czas klatek per ekran od startu (do Diagnostyki)
// Pamięć wewnętrzna w punktach startu i co 10 minut (Diagnostyka): wolne KB, największy blok KB, bloki zajęte i wolne.
// Wszystkie te listy mają stałe sloty zarezerwowane raz, na starcie, w PSRAM (initDiagnosticsStorage): wpis nie alokuje,
// więc Diagnostyka nie zjada pamięci wewnętrznej w miarę upływu czasu (wcześniej każdy nowy wpis to był osobny blok
// w pamięci wewnętrznej, a lista rosła przez 3 godziny, w trzech kopiach: tu, w stanie pętli i w buforze pilota).
inline fw::TextRing memStages;
inline constexpr int kMemHistory = 18;
inline fw::TextRing memHistoryRing;

// Tekst pamięci wewnętrznej do podanego bufora (bez tymczasowego napisu).
inline void memTextInto(char* text, size_t capacity) {
  multi_heap_info_t info;
  heap_caps_get_info(&info, MALLOC_CAP_INTERNAL);
  snprintf(text, capacity, "%u KB / %u KB / %u / %u (najmniej %u KB)", static_cast<unsigned>(info.total_free_bytes / 1024),
           static_cast<unsigned>(info.largest_free_block / 1024), static_cast<unsigned>(info.allocated_blocks),
           static_cast<unsigned>(info.free_blocks), static_cast<unsigned>(info.minimum_free_bytes / 1024));
}

inline void memMark(const char* name) {  // wołane z setup() i z zadania pobierania, nie z kilku wątków naraz
  char text[160];
  const int head = snprintf(text, sizeof text, "%s: ", name);
  if (head > 0 && static_cast<size_t>(head) < sizeof text) memTextInto(text + head, sizeof text - static_cast<size_t>(head));
  memStages.push(text);
}

inline uint32_t lastSleepLateMs = 0;  // o ile ostatnie uśpienie pętli trwało dłużej niż trzeba
inline constexpr int kStallLog = 5;
inline fw::TextRing stallLog;  // pisane i czytane tylko w pętli rysowania
inline volatile int frameMsMax = 0;  // najdluzsza klatka od ostatniego raportu stanu
inline TaskHandle_t fetchHandle = nullptr;
inline volatile bool refreshAsked = false;  // "odśwież dane" z pilota (to samo powiadomienie budzi też aktualizację)

}  // namespace app
}  // namespace tablica
