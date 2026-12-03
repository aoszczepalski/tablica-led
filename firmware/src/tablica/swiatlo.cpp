#include "swiatlo.h"

#include <Arduino.h>
#include <Wire.h>

namespace tablica {
namespace {

constexpr int kSda = 13;  // wolne na nakładce Seengreat, ale wymaga przylutowania przewodu do płytki ESP32
constexpr int kScl = 14;
constexpr uint8_t kAddress = 0x23;  // ADDR do GND (domyślnie w module)
constexpr uint8_t kPowerOn = 0x01;
constexpr uint8_t kContinuousHigh = 0x10;  // rozdzielczość 1 lx, pomiar ok. 120 ms
constexpr uint32_t kReadEveryMs = 1000;
constexpr uint32_t kRetryEveryMs = 30000;
constexpr uint32_t kStaleMs = 5000;

bool started = false;
uint32_t lastTry = 0;
uint32_t lastRead = 0;
uint32_t lastGood = 0;
double lastLux = -1;

bool command(uint8_t value) {
  Wire.beginTransmission(kAddress);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

}  // namespace

double lightSensorPoll(bool enabled) {
  if (!enabled) {
    if (started) {
      Wire.end();
      started = false;
    }
    lastLux = -1;
    return -1;
  }
  const uint32_t now = millis();
  if (!started) {
    if (lastTry != 0 && now - lastTry < kRetryEveryMs) return -1;
    lastTry = now == 0 ? 1 : now;
    Wire.begin(kSda, kScl, 100000);
    Wire.setTimeOut(50);
    if (!command(kPowerOn) || !command(kContinuousHigh)) {
      Wire.end();
      return -1;
    }
    started = true;
    lastRead = now;
    return -1;
  }
  if (now - lastRead >= kReadEveryMs) {
    lastRead = now;
    if (Wire.requestFrom(kAddress, static_cast<uint8_t>(2)) == 2) {
      const uint16_t raw = static_cast<uint16_t>(Wire.read() << 8 | Wire.read());
      lastLux = raw / 1.2;
      lastGood = now;
    } else if (now - lastGood > kStaleMs) {
      Wire.end();  // czujnik zniknął: wracamy do prób co 30 s
      started = false;
      lastLux = -1;
    }
  }
  return (lastLux >= 0 && now - lastGood <= kStaleMs) ? lastLux : -1;
}

}  // namespace tablica
