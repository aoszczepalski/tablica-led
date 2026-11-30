#pragma once
// Portal ustawień na telefonie: tablica wystawia własną sieć WiFi z hasłem pokazanym na ekranie.
#include "konfiguracja.h"
#include "wspolne/panele.h"
#include "wspolne/przycisk.h"

// Działa do zapisania ustawień, aktualizacji, krótkiego BOOT albo 10 minut bezczynności.
// Zawsze kończy się ponownym uruchomieniem.
[[noreturn]] void runPortal(tablica::fw::DeviceConfig& config, Panels& panels, Button& button);
