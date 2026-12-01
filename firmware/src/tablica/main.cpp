// Program tablicy: rysuje ekrany z tego samego rdzenia co symulator, pobiera dane w tle,
// pilnuje limitu prądu. Przytrzymany BOOT (3 s) otwiera ustawienia na telefonie.
#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>

#include <memory>
#include <new>
#include <string>

#include "data_model.h"
#include "ekrany_pomocnicze.h"
#include "f8_siec.h"
#include "f8_traffic.h"
#include "lacze.h"
#include "portal.h"
#include "power_estimate.h"
#include "rdzenie.h"
#include "render.h"
#include "samoloty.h"
#include "scheduler.h"
#include "screens/f8_screen.h"
#include "screens/mandelbrot_screen.h"
#include "screens/xmas_screen.h"
#include "siec.h"
#include "wspolne/pamiec.h"
#include "wspolne/panele.h"
#include "wspolne/przycisk.h"

using namespace tablica;

SET_LOOP_TASK_STACK_SIZE(16 * 1024);  // rysowanie i czytanie pliku mają głębsze wywołania niż zwykły szkic

namespace {

constexpr const char* kDataFile = "/dane.json";

fw::DeviceConfig config;
Panels panels;
Button button(3000);
FrameBuffer frame;
RenderCache* cache = nullptr;
BoardData board;
SemaphoreHandle_t boardLock = nullptr;
volatile const char* netStatus = "CZEKAM NA WIFI";
// Próba ekranu F8 z portalu: przez 5 minut zamiast planu.
bool f8Trial = false;
int64_t f8StartMs = -1;
F8View* f8View = nullptr;

// ---------- ostatni dobry plik w pamięci nieulotnej ----------
std::string readStored() {
  File file = LittleFS.open(kDataFile, "r");
  if (!file) return {};
  std::string text(file.size(), '\0');
  const std::size_t got = file.read(reinterpret_cast<uint8_t*>(&text[0]), text.size());
  file.close();
  text.resize(got);
  return text;
}

void store(const std::string& text) {
  if (text == readStored()) return;  // oszczędzamy pamięć flash
  File file = LittleFS.open("/dane.tmp", "w");
  if (!file) return;
  const bool whole = file.write(reinterpret_cast<const uint8_t*>(text.data()), text.size()) == text.size();
  file.close();
  if (whole) LittleFS.rename("/dane.tmp", kDataFile);
}

void setDenied(bool denied) {
  xSemaphoreTake(boardLock, portMAX_DELAY);
  board.accessDenied = denied;
  xSemaphoreGive(boardLock);
}

// ---------- pobieranie w osobnym zadaniu (drugi rdzeń) ----------
void fetchTask(void*) {
  std::string etag;
  int failures = 0;
  for (;;) {
    fw::FetchOutcome outcome = fw::FetchOutcome::kRetry;
    netStatus = "LACZE Z WIFI";
    const bool online = wifiAcquire(config);
    if (!online) {
      netStatus = "BRAK WIFI: SPRAWDZ HASLO";
    } else {
      netStatus = "USTAWIAM CZAS";
      if (syncClock()) {
        if (config.token.empty()) {
          outcome = fw::FetchOutcome::kAccessDenied;
        } else {
          tlsLock();  // nigdy dwie sesje TLS naraz
          Download got = downloadData(config.token, etag);
          tlsUnlock();
          outcome = got.outcome;
          Serial.printf("pobieranie: HTTP %d\n", got.status);
          if (outcome == fw::FetchOutcome::kNewData) {
            std::unique_ptr<BoardData> fresh(new BoardData());
            if (parseBoardData(got.body, *fresh) == ParseStatus::kOk) {
              xSemaphoreTake(boardLock, portMAX_DELAY);
              board = std::move(*fresh);
              if (cache != nullptr) cache->invalidate();
              xSemaphoreGive(boardLock);
              store(got.body);
              etag = got.etag;
            } else {
              outcome = fw::FetchOutcome::kRetry;
            }
          }
        }
      } else {
        netStatus = "BRAK CZASU Z SIECI";
      }
    }
    if (online) wifiRelease();
    // Odrzucony albo brakujący token: dane zostają, tablica pokazuje je na żółto.
    if (outcome == fw::FetchOutcome::kAccessDenied) setDenied(true);
    else if (outcome != fw::FetchOutcome::kRetry) setDenied(false);
    failures = outcome == fw::FetchOutcome::kRetry ? failures + 1 : 0;
    const int minutes = utcNowMs() < 0 ? 1 : fw::minutesToNextFetch(outcome, failures, config.fetchMinutes);
    vTaskDelay(pdMS_TO_TICKS(static_cast<uint32_t>(minutes) * 60000u));
  }
}

void showMessage(const char* line) {
  fw::drawMessage(frame, "TABLICA", line, "WERSJA " WERSJA, "BOOT 3 S: USTAWIENIA");
  panels.show(frame, config.layout, config.colorOrder,
              limitedBrightness(frame, panels.colorBits(), config.settings.brightnessDay,
                                config.settings.powerLimitAmps, config.settings.power));
}

}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // bez podłączonego komputera dziennik nie może wstrzymywać tablicy
  button.begin();
  loadConfig(config);
  const bool wantsSettings = takeBootNote("portal") != 0;
  if (!panels.begin(config.driver)) Serial.println("BLAD: brak pamieci na bufory paneli");
  // Szacunek prądu liczony dla głębi koloru, której faktycznie używają panele.
  config.settings.colorBits = panels.colorBits();
  config.settings.power = calibratedPower(config.wattsBlack, config.wattsGray, config.settings.colorBits);
  config.settings = sanitized(config.settings);
  if (wantsSettings || !config.hasWifi()) runPortal(config, panels, button);

  if (!LittleFS.begin(true)) Serial.println("BLAD: pamiec plikow");
  parseBoardData(readStored(), board);  // po zaniku prądu ostatnie dane od razu
  void* memory = ps_malloc(sizeof(RenderCache));
  if (memory != nullptr) cache = new (memory) RenderCache();
  if (cache != nullptr) {
    void* layers = ps_malloc(xmasLayersSize());
    if (layers != nullptr) cache->xmas = createXmasLayers(layers);
    void* fractal = ps_malloc(mandelbrotLayersSize());
    if (fractal != nullptr) cache->mandelbrot = createMandelbrotLayers(fractal);
    // Mandelbrot liczy się na obu rdzeniach; bez drugiego zadania po prostu wolniej.
    if (cache->mandelbrot != nullptr && beginSecondCore()) setMandelbrotRunner(*cache->mandelbrot, &runOnBothCores);
  }
  boardLock = xSemaphoreCreateMutex();
  if (!beginLink()) Serial.println("BLAD: brak pamieci na blokady sieci");
  if (takeBootNote("f8") != 0 && config.settings.f8Enabled && cache != nullptr) {
    void* map = ps_malloc(f8LayersSize());
    void* view = ps_malloc(sizeof(F8View));
    if (map != nullptr && view != nullptr) {
      cache->f8 = createF8Layers(map);
      f8View = new (view) F8View();
      f8Trial = true;
      if (beginPlanes(config)) planesWanted(true);
      else Serial.println("BLAD: zadanie samolotow, F8 bez samolotow");
    }
  }
  xTaskCreatePinnedToCore(fetchTask, "pobieranie", 16384, nullptr, 1, nullptr, 0);
}

void loop() {
  const uint32_t started = millis();
  if (button.poll() == Press::kLong) {
    setBootNote("portal", 1);
    showMessage("PUSC PRZYCISK");
    while (button.held()) delay(20);
    ESP.restart();
  }

  const int64_t now = utcNowMs();
  if (now < 0) {
    showMessage(const_cast<const char*>(netStatus));
    delay(250);
    return;
  }

  const Settings& settings = config.settings;
  Segment segment = segmentAt(now, settings.schedule);
  if (f8Trial) {
    if (f8StartMs < 0) f8StartMs = now;
    if (now - f8StartMs < fw::kF8TrialMs) {
      segment.screen = Screen::kWarsaw;  // jasność jak w planie o tej porze
      segment.startMs = f8StartMs;
      planesView(now, *f8View);
      cache->f8View = f8View;
    } else {
      f8Trial = false;
      cache->f8View = nullptr;
      planesWanted(false);
    }
  }
  // Zegar animacji rusza od zera przy każdym nowym pokazie ekranu.
  static int64_t shownSince = 0;
  static uint32_t screenStarted = 0;
  if (segment.startMs != shownSince) {
    shownSince = segment.startMs;
    screenStarted = millis();
  }
  xSemaphoreTake(boardLock, portMAX_DELAY);
  renderScreen(frame, segment.screen, now, static_cast<int64_t>(millis() - screenStarted), board, settings, cache);
  xSemaphoreGive(boardLock);

  double brightness = brightnessAt(segment, now, settings);
  brightness = limitedBrightness(frame, settings.colorBits, brightness, settings.powerLimitAmps, settings.power);
  panels.show(frame, config.layout, config.colorOrder, brightness);

  // Ekran dzienny ok. 30 klatek/s (pasek notowań i minuty), świąteczny i Mandelbrot do 20, pozostałe 10.
  const uint32_t interval = segment.screen == Screen::kDay ? 33
                            : segment.screen == Screen::kXmas || segment.screen == Screen::kMandelbrot ? 50
                                                                                                       : 100;
  const uint32_t spent = millis() - started;
  static uint32_t reported = 0;
  if (millis() - reported > 60000) {
    reported = millis();
    Serial.printf("klatka %u ms, ekran %d, jasnosc %.0f%%, wolna pamiec %u B (wewnetrzna najmniej %u B)\n",
                  static_cast<unsigned>(spent), static_cast<int>(segment.screen), brightness,
                  static_cast<unsigned>(ESP.getFreeHeap()),
                  static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
  }
  delay(spent < interval ? interval - spent : 1);
}
