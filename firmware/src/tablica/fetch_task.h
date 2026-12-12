#pragma once
// Zadanie pobierania danych i ostatni dobry plik w pamięci nieulotnej.
#include "app_state.h"

namespace tablica {
namespace app {

std::string readStored(const char* path = kDataFile);
void store(const std::string& text, const char* path = kDataFile, const char* tmp = "/dane.tmp");
void fetchTask(void*);
void wakeFetchTask();
void refreshNow();

}  // namespace app
}  // namespace tablica
