#pragma once
// Kiedy nowa wersja programu (po aktualizacji OTA) może zostać uznana za dobrą. Do tego momentu
// każdy restart przywraca poprzednią wersję (docs/11_odpornosc.md, punkt 3).
#include <cstdint>

namespace tablica {
namespace fw {

// Tyle stabilnej pracy trzeba przed potwierdzeniem (decyzja właściciela: "kilka minut").
constexpr int64_t kConfirmAfterMs = 5 * 60 * 1000;
// Najmniej narysowanych klatek: przy najwolniejszych ekranach (ok. 8 na sekundę) w 5 minut jest ich ok. 2400.
constexpr uint32_t kConfirmMinFrames = 1000;

struct ConfirmInputs {
  int64_t uptimeMs = 0;       // czas od uruchomienia tej wersji
  bool panelsStarted = false; // sterownik paneli wystartował (są bufory DMA)
  uint32_t frames = 0;        // klatki narysowane od startu (pętla ekranu działa)
  bool wifiAnswered = false;  // od startu był połączony WiFi i serwer danych odpowiedział (także odmową tokenu)
};

bool readyToConfirm(const ConfirmInputs& in);

// Sekundy do najwcześniejszego możliwego potwierdzenia (0, gdy czas minął; sam czas, bez warunków).
int secondsToConfirm(int64_t uptimeMs);

}  // namespace fw
}  // namespace tablica
