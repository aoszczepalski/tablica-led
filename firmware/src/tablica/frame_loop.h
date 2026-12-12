#pragma once
// Jeden obieg pętli rysowania (loop()).
#include "app_state.h"

namespace tablica {
namespace app {

void runFrame();
// Potwierdzenie nowej wersji po aktualizacji (main.cpp); wołane po wysłaniu klatki na panele.
void confirmUpdate();

}  // namespace app
}  // namespace tablica
