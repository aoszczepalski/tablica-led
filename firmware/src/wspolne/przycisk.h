#pragma once
// Przycisk BOOT na płytce (GPIO0, wciśnięty = stan niski).
#include <Arduino.h>

enum class Press : uint8_t { kNone, kShort, kLong };

class Button {
 public:
  explicit Button(uint32_t longMs) : longMs_(longMs) {}
  void begin() { pinMode(kPin, INPUT_PULLUP); }
  bool held() const { return digitalRead(kPin) == LOW; }

  // Wywoływać często. kLong zgłaszane raz, jeszcze przy wciśniętym; kShort po puszczeniu.
  Press poll() {
    const bool down = held();
    const uint32_t now = millis();
    if (down && !was_) {
      since_ = now;
      reported_ = false;
    }
    Press result = Press::kNone;
    if (down && !reported_ && now - since_ >= longMs_) {
      reported_ = true;
      result = Press::kLong;
    } else if (!down && was_ && !reported_ && now - since_ >= 40) {
      result = Press::kShort;
    }
    was_ = down;
    return result;
  }

 private:
  static constexpr int kPin = 0;
  uint32_t longMs_;
  uint32_t since_ = 0;
  bool was_ = false;
  bool reported_ = false;
};
