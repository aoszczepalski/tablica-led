#pragma once
// Ekran świąteczny F5 "niebo jak geochron" (docs/F5_niebo_geochron.md, makieta
// design/finalna/F5_niebo_geochron.html, kod zrodla_js/geo_scene.js). Niebo i światło krajobrazu
// zależą od wysokości Słońca nad miejscem obserwacji, nie od godziny zegara.
#include <cstddef>
#include <cstdint>
#include <string>

#include "../data_model.h"
#include "../framebuffer.h"
#include "../settings.h"
#include "../sky_view.h"

namespace tablica {

// Niebo, ciała niebieskie i światło są liczone co tyle; co klatkę tylko animacje.
constexpr int64_t kXmasSkyStepMs = 10000;

// Panorama od północnego wschodu przez południe do północnego zachodu.
double xmasSkyX(double azimuthDeg);
double xmasSkyY(double altitudeDeg);

enum class XmasKind : uint8_t { kClear, kBroken, kOvercast, kSnow, kRain, kFog };

struct XmasWeather {
  XmasKind kind = XmasKind::kClear;
  double cover = 0;  // 0 pogodnie, 1 niebo całkiem zakryte
};

// Wygląd nieba dla rodzaju pogody z typowym zachmurzeniem (stany z makiety).
XmasWeather xmasWeatherOf(XmasKind kind);
// To samo z danych: opad, mgła i trzy warstwy chmur (jak na ekranie nieba); bez warstw według ikony.
XmasWeather xmasWeather(const Weather& weather);

enum class XmasSleigh : uint8_t { kHidden, kEvery, kAlways };  // kAlways: przelot za przelotem (makieta)

struct XmasInput {
  int64_t nowMs = 0;    // zegar, data i napis
  int64_t animMs = 0;   // zegar animacji
  int64_t cloudMs = 0;  // położenie chmur
  SkyView sky;
  XmasWeather weather;
  double temp = kNoValue;  // brak: prawy górny róg pusty
  bool denied = false;     // dane bez dostępu: temperatura na żółto
  XmasSleigh sleigh = XmasSleigh::kEvery;
};

// Co narysowano, dla testów i symulatora.
struct XmasInfo {
  std::string caption;
  int sleighDirection = 0;  // 1 w prawo, -1 w lewo, 0 brak sań
  double sleighLight[3] = {0, 0, 0};
  int firstObject = -1;  // numer w SkyView najwcześniej widocznego z widocznych obiektów
  uint64_t visible = 0;  // bit i: obiekt numer i z SkyView jest narysowany
};

// Czas jednego przelotu sań (ms), razem z ogonem iskier; okres przelotów to 24 s (w święta 14 s).
int64_t xmasSleighFlightMs(bool event);

struct XmasLayers;  // bufory robocze (ok. 300 KB, na tablicy w PSRAM)
// Składa niebo na bieżący krok (10 s) z wyprzedzeniem, po `rows` wierszy na wywołanie, w wolnych chwilach klatek innych
// ekranów, żeby wejście na F5 nie liczyło całego nieba naraz (11.12.2026: pierwsza klatka 985 ms). true: zrobiła kawałek pracy.
bool prewarmXmas(XmasLayers& layers, int64_t nowMs, const BoardData& data, const Settings& settings, int rows);
int xmasFullPasses(const XmasLayers& layers);  // do testów
XmasLayers* createXmasLayers(void* memory);  // memory == nullptr: z pamięci programu; może zwrócić nullptr
std::size_t xmasLayersSize();
void invalidate(XmasLayers& layers);

// incremental: po zmianie 10-sekundowego kroku niebo powstaje po kawałku w kolejnych klatkach
// (tablica), poza tym od razu w całości. Obraz po przeliczeniu jest w obu trybach identyczny.
void drawXmasScene(Canvas& frame, const XmasInput& input, XmasLayers& layers, bool incremental,
                   XmasInfo* info = nullptr);

// nowMs: chwila UTC; screenMs: od ilu milisekund ekran jest widoczny (zegar animacji sań, śniegu i lampek).
void drawXmasScreen(Canvas& frame, int64_t nowMs, int64_t screenMs, const BoardData& data, const Settings& settings,
                    XmasLayers& layers, bool incremental, XmasInfo* info = nullptr);

}  // namespace tablica
