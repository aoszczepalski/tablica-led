#include "../firmware/logika/pomiar_ciszy.h"
#include "testing.h"

using tablica::fw::SilenceMeter;

TEST(pomiar_ciszy_przy_otwartych_gniazdach_jest_niemozliwy_i_czeka_na_zamkniecie) {
  SilenceMeter m;
  m.arm(50000, 1000);
  m.tick(100000, 45000, 4, 0, 130000);  // za wcześnie
  CHECK(m.count == 0 && m.blockedSockets == 0);
  m.tick(131000, 45380, 4, 0, 130000);  // 130 s ciszy, 4 gniazda otwarte: żadnej liczby, tylko "niemożliwy"
  CHECK(m.count == 0 && m.blockedSockets == 4);
  m.tick(500000, 45380, 3, 0, 130000);  // gniazd ubywa: nadal niemożliwy, nowy stan
  CHECK(m.count == 0 && m.blockedSockets == 3);
  m.tick(600000, 47000, 0, 590000, 130000);  // zamknięte, ale TIME_WAIT jeszcze trwa
  CHECK(m.count == 0 && m.blockedSockets == 0);
  m.tick(721000, 50100, 0, 590000, 130000);  // wszystkie zamknięte i po TIME_WAIT: dopiero teraz liczba
  CHECK(m.count == 1 && m.net == 100 && m.blockedSockets == 0);
  m.tick(900000, 40000, 0, 590000, 130000);  // drugi raz nie liczy
  CHECK(m.count == 1 && m.net == 100);
}

TEST(pomiar_ciszy_nowe_zapytanie_przerywa) {
  SilenceMeter m;
  m.arm(50000, 1000);
  m.tick(400000, 40000, 2, 0, 130000);
  CHECK(m.blockedSockets == 2);
  m.cancel();
  CHECK(m.blockedSockets == 0);
  m.tick(400000, 40000, 0, 0, 130000);
  CHECK(m.count == 0);
  m.arm(50000, 4294900000u);  // licznik milisekund zawija się w trakcie ciszy
  m.tick(70000, 49000, 0, 4294900000u, 130000);
  CHECK(m.count == 1 && m.net == -1000);
}