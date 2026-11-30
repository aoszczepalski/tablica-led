// Program testowy paneli: numery i orientacja, układ 2x2, kolory, sterownik i wzory do pomiaru
// watomierzem. Bez WiFi. Krótko BOOT: następna strona. Przytrzymany BOOT: zmiana na tej stronie
// (zapisywana, korzysta z niej też program tablicy). Instrukcja: docs/INSTRUKCJA.md.
#include <Arduino.h>

#include "ekrany_pomocnicze.h"
#include "power_estimate.h"
#include "wspolne/pamiec.h"
#include "wspolne/panele.h"
#include "wspolne/przycisk.h"

using namespace tablica;

namespace {

constexpr int kPages = 6;
constexpr double kTestBrightness = 25;  // strony kolorowe
const char* const kNames[kPages] = {"NUMERY PANELI", "UKLAD 2x2", "KOLORY", "STEROWNIK", "KALIBRACJA: CZARNY",
                                    "KALIBRACJA: SZARY"};

fw::DeviceConfig config;
Panels panels;
Button button(1500);
FrameBuffer frame;
Rgb chainPixels[fw::kChainWidth * fw::kPanelHeight];
Canvas chain(chainPixels, fw::kChainWidth, fw::kPanelHeight);
int page = 0;

void draw() {
  if (page == 0) {
    fw::drawSegmentNumbers(chain);
    panels.showChain(chain, config.colorOrder, kTestBrightness);
    return;
  }
  double brightness = kTestBrightness;
  if (page == 1) fw::drawLayoutCheck(frame, fw::presetOf(config.layout));
  if (page == 2) fw::drawColorCheck(frame, config.colorOrder);
  if (page == 3) fw::drawDriverPage(frame, fw::driverName(config.driver));
  if (page == 4) fw::drawCalibrationBlack(frame), brightness = 100;
  if (page == 5) fw::drawCalibrationGray(frame), brightness = 100;
  // Ogranicznik z modelem domyślnym: wzór kalibracyjny mieści się w nim z zapasem.
  brightness = limitedBrightness(frame, panels.colorBits(), brightness, 3.5);
  panels.show(frame, config.layout, config.colorOrder, brightness);
}

void describe() {
  Serial.printf("Strona %d/%d: %s\n", page + 1, kPages, kNames[page]);
  if (page == 1) Serial.printf("  uklad: %d (przytrzymaj BOOT, aby zmienic)\n", fw::presetOf(config.layout) + 1);
  if (page == 2) Serial.printf("  kolejnosc: %s (przytrzymaj BOOT, aby zmienic)\n", fw::colorOrderName(config.colorOrder));
  if (page == 3) Serial.printf("  sterownik: %s (przytrzymaj BOOT, aby zmienic)\n", fw::driverName(config.driver));
  if (page == 5) {
    Serial.printf("  szacowany pobor: %.2f A przy 5 V\n", estimateAmps(frame, panels.colorBits(), 100));
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);
  button.begin();
  loadConfig(config);
  page = takeBootNote("strona") % kPages;
  if (!panels.begin(config.driver)) {
    Serial.println("BLAD: brak pamieci na bufory paneli");
    return;
  }
  Serial.println("Program testowy paneli. BOOT krotko: nastepna strona, dlugo: zmiana.");
  draw();
  describe();
}

void loop() {
  const Press press = button.poll();
  if (press == Press::kShort) {
    page = (page + 1) % kPages;
    draw();
    describe();
  } else if (press == Press::kLong) {
    if (page == 1) {
      const int preset = fw::presetOf(config.layout);
      config.layout = fw::layoutPreset(preset + 1);
    } else if (page == 2) {
      config.colorOrder = (config.colorOrder + 1) % fw::kColorOrders;
    } else if (page == 3) {
      config.driver = (config.driver + 1) % fw::kDriverVariants;
    } else {
      return;
    }
    saveConfig(config);
    if (page == 3) {
      // Sterownik ustawia się przy starcie.
      setBootNote("strona", page);
      while (button.held()) delay(20);
      ESP.restart();
    }
    draw();
    describe();
  }
  delay(10);
}
