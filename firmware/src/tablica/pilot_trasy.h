#pragma once
// Obsługa zapytań pilota (jedna funkcja na trasę z tabeli kRoutes w pilot_serwer.cpp).
#include "pilot_stan.h"

namespace tablica {
namespace pilot_detail {

void handleStatus();
void handleDiagnostics();
void handleAlarmsGet();
void handleUpdateGet();
void handleSelfTest();
void handleCommand();
void handlePlanGet();
void handlePlanSave();
void handlePlanPreview();
void handlePlanDefault();
void handleDrawPacket();
void handleDrawSession();
void handleCanvas();
void handleDrawList();
void handleDrawSave();
void handleDrawOpen();
void handleDrawDelete();
void handleDrawPin();
void handleFrame();
void handleRefresh();
void handleShowPin();
void handlePair();
void handleLogoutAll();
void handleDrawJs();
void handlePlanJs();
void handleTextJs();
void handleAlarmsJs();
void handleUpdateJs();
void handleSelfTestJs();
void handlePage();
void handleCss();
void handleJs();
void handleManifest();
void handleIcon();
void sendJson(int code, const char* body);

}  // namespace pilot_detail
}  // namespace tablica
