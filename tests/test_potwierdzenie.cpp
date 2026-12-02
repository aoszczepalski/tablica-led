// Kiedy nowa wersja po aktualizacji OTA jest uznana za dobra (firmware/logika/potwierdzenie).
#include "potwierdzenie.h"
#include "testing.h"

using namespace tablica::fw;

namespace {
ConfirmInputs good() {
  ConfirmInputs in;
  in.uptimeMs = kConfirmAfterMs;
  in.panelsStarted = true;
  in.frames = kConfirmMinFrames;
  in.wifiAnswered = true;
  return in;
}
}  // namespace

TEST(potwierdzenie_wymaga_czasu_paneli_klatek_i_wifi) {
  CHECK(readyToConfirm(good()));
  ConfirmInputs in = good();
  in.uptimeMs = kConfirmAfterMs - 1;
  CHECK(!readyToConfirm(in));  // za wczesnie: restart przywroci poprzednia wersje
  in = good();
  in.panelsStarted = false;
  CHECK(!readyToConfirm(in));
  in = good();
  in.frames = kConfirmMinFrames - 1;
  CHECK(!readyToConfirm(in));  // petla ekranu nie dziala
  in = good();
  in.wifiAnswered = false;
  CHECK(!readyToConfirm(in));  // WiFi nie dzialalo ani razu od startu
  CHECK(!readyToConfirm(ConfirmInputs()));
}

TEST(potwierdzenie_odliczanie_sekund) {
  CHECK(secondsToConfirm(0) == 300);
  CHECK(secondsToConfirm(1) == 300);
  CHECK(secondsToConfirm(299001) == 1);
  CHECK(secondsToConfirm(kConfirmAfterMs) == 0);
  CHECK(secondsToConfirm(kConfirmAfterMs * 3) == 0);
}
