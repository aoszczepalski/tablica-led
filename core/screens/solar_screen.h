#pragma once
// Układ Słoneczny (makieta F4, zrodla_js/uklad.js).
#include <cstdint>

#include "../data_model.h"
#include "../framebuffer.h"
#include "../render_cache.h"
#include "../settings.h"

namespace tablica {

// Po ilu dniach od pomiaru z JPL wracamy do samego modelu z makiety (wyznaczone z danych Horizons, docs/01_ekrany.md).
constexpr int kVoyagerFixMaxDays = 7;

// Czy pomiar z danych jest ważny w chwili nowMs (jest, ma sens i nie starszy niż kVoyagerFixMaxDays).
bool voyagerFixUsable(const VoyagerFix& fix, int64_t nowMs);

// Odległość Voyagera 1 od Ziemi w km (od środka Ziemi, z czasem światła, jak kolumna delta w JPL Horizons), bez stanu:
// model z makiety zakotwiczony do pomiaru, czyli pomiar + (model(t) - model(czas pomiaru)) z prędkością radialną
// z pomiaru, a gdy pomiaru brak albo jest starszy niż kVoyagerFixMaxDays, sam model.
double voyagerDistanceKm(const BoardData& data, int64_t nowMs);

// To samo, ale ze stanem licznika: przy zmianie pomiaru (nowy, wygasły, pierwszy) korekta rozkłada się płynnie,
// a wartość nigdy nie maleje (czas wstecz o więcej niż 5 s zaczyna licznik od nowa).
double voyagerCounterKm(const BoardData& data, int64_t nowMs, VoyagerCounter& counter);

// Planety na 21:00 UTC wieczoru, do którego należy nowMs; licznik Voyagera co sekundę.
void drawSolarScreen(Canvas& frame, int64_t nowMs, const BoardData& data, const Settings& settings,
                     RenderCache* cache = nullptr);

}  // namespace tablica
