#pragma once
// Wspolny ruch przewijanego paska na dole ekranow Notowania, WIG20 i MAG 7 (zadanie 1, 11.12.2026).
// Wczesniej kazdy ekran mial wlasne liczenie polozenia, a WIG20 i MAG 7 rysowaly tylko 10 klatek/s, wiec
// przy 22 diodach/s pasek skakal o 2-3 diody naraz. Teraz: jedna klasa liczy polozenie ze wzoru
// (czas ekranu razy tempo), a pacing klatek (stripStepWaitMs) budzi petle dokladnie na granicach diod.
#include <cstdint>

namespace tablica {

class StripMotion {
 public:
  // speed: diody na sekunde przy tempie 1x.
  explicit StripMotion(int speed) : speed_(speed) {}

  // Raz na klatke, przed place(): przesuniecie wzoru za pauze i zmiany tempa (0 = 0,5x, 1 = 1x, 2 = 2x).
  // Przerwa w rysowaniu ekranu (ponad 2 s) i cofniecie zegara zaczynaja od wzoru.
  void tick(int64_t nowMs, bool paused, int speedMode);

  // Polozenie poczatku paska w zakresie 0..length-1 albo -1, gdy pasek jest za krotki. Od drugiej klatki z rzedu
  // polozenie jest calka z przyrostow wzoru, wiec zmiana dlugosci paska po pobraniu danych nie powoduje skoku;
  // przy stalej dlugosci wynik jest taki sam jak ze wzoru. Cofniecie zegara ekranu albo przerwa ponad 2 s tez zaczyna od wzoru.
  int place(int64_t screenMs, int length);

  int offset() const { return offset_; }
  int length() const { return length_; }
  int speed() const { return speed_; }

 private:
  int speed_;
  double shift_ = 0;
  int64_t lastMs_ = -1;
  int64_t prevPhase_ = 0;
  int64_t prevScreenMs_ = -1;
  int offset_ = 0;
  int length_ = 0;
  bool continuous_ = false;
};

// Ile milisekund od `screenMs` do chwili, w ktorej pasek (tempo 1x, bez pauzy) przesunie sie o nastepna diode.
// Petla klatek spi do tej chwili: kazda klatka to dokladnie jedna dioda, w rownych odstepach (45 i 46 ms przy 22/s).
// Zawsze co najmniej 1.
int64_t stripStepWaitMs(int64_t screenMs, int speed);

}  // namespace tablica
