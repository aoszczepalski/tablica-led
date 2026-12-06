// Pasek na ekranie Notowania po pobraniu nowych danych (ma plynac dalej, nie zaczynac od nowa) oraz pogoda "teraz",
// ktorej nowy plik nie zawiera (tablica zatrzymuje poprzednia na ograniczony czas zamiast pokazac "brak pogody").
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "framebuffer.h"
#include "screens/day_screen.h"
#include "testing.h"

using namespace tablica;

namespace {

BoardData mockBoard() {
  std::ifstream in("mock/dane.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  BoardData data;
  CHECK(parseBoardData(text, data) == ParseStatus::kOk);
  return data;
}

// Odleglosc na okregu o obwodzie `length` miedzy dwoma polozeniami (0 .. length / 2).
int circularGap(int a, int b, int length) {
  int d = (a - b) % length;
  if (d < 0) d += length;
  return d < length - d ? d : length - d;
}

}  // namespace

TEST(pasek_po_nowych_danych_plynie_dalej_od_biezacego_miejsca) {
  static FrameBuffer frame;
  BoardData before = mockBoard();
  const int64_t base = fromWarsaw(2026, 12, 4, 12, 0);
  before.generatedMs = base - 5 * kMinuteMs;
  // Pierwsza klatka: dlugosc paska i miejsce, w ktorym stoimy tuz przed jego koncem (np. na ostatniej pozycji).
  drawDayScreen(frame, base, 1000, before);
  const int lengthBefore = tickerLengthNow();
  CHECK(lengthBefore > 300);
  // Nowe dane maja nieco krotszy pasek (np. znikla jedna pozycja albo zmienila sie szerokosc liczb). Przed poprawka
  // polozenie liczono od nowa jako "czas ekranu modulo nowa dlugosc", wiec po k okrazeniach pasek przesuwal sie o
  // k razy roznica dlugosci: skok w dowolne miejsce, zwykle "znowu WIG od nowa".
  BoardData after = before;
  after.generatedMs = base;
  after.ticker.pop_back();
  // Czas ekranu: 20 pelnych okrazen paska i jeszcze 25 diod do konca okrazenia.
  const int64_t laps = 20;
  int64_t screenMs = (laps * lengthBefore + lengthBefore - 25) * 1000 / kTickerSpeed;
  int64_t now = base + 1000;
  drawDayScreen(frame, now, screenMs, before);
  const int previous = tickerOffsetNow();
  CHECK(tickerLengthNow() == lengthBefore);
  CHECK(previous >= lengthBefore - 27 && previous <= lengthBefore - 23);
  screenMs += 33;
  now += 33;
  drawDayScreen(frame, now, screenMs, after);
  const int lengthAfter = tickerLengthNow();
  CHECK(lengthAfter < lengthBefore);
  const int naive = static_cast<int>(screenMs * kTickerSpeed / 1000 % lengthAfter);
  CHECK(circularGap(naive, previous, lengthAfter) > 20);  // test ma sens tylko, gdy stary wzor by skoczyl
  // Teraz polozenie ma isc dalej od poprzedniego, o przyrost czasu (diody), a nie skakac.
  const int afterSwitch = tickerOffsetNow();
  CHECK(circularGap(afterSwitch, previous % lengthAfter, lengthAfter) <= 3);
  // Kolejne klatki: ruch o ok. 28 diod/s, bez skokow, takze po zawinieciu.
  int last = afterSwitch;
  for (int k = 0; k < 600; ++k) {
    screenMs += 33;
    now += 33;
    drawDayScreen(frame, now, screenMs, after);
    const int offset = tickerOffsetNow();
    const int step = (offset - last + lengthAfter) % lengthAfter;
    CHECK(step <= 2);
    last = offset;
  }
}

TEST(pasek_przy_stalej_dlugosci_zgodny_ze_wzorem_od_czasu_ekranu) {
  // Bez zmiany danych polozenie to dokladnie czas ekranu razy tempo modulo dlugosc (wzorce golden na tym polegaja),
  // takze gdy czas ekranu przeskakuje o wiecej niz kilka diod miedzy klatkami.
  static FrameBuffer frame;
  BoardData data = mockBoard();
  const int64_t now = fromWarsaw(2026, 12, 4, 12, 0);
  data.generatedMs = now - 5 * kMinuteMs;
  drawDayScreen(frame, now, 0, data);
  const int length = tickerLengthNow();
  const int64_t screens[] = {0, 33, 4500, 9000, 13500, 2000, 777777};
  for (const int64_t screenMs : screens) {
    drawDayScreen(frame, now, screenMs, data);
    CHECK(tickerLengthNow() == length);
    CHECK(tickerOffsetNow() == static_cast<int>(screenMs * kTickerSpeed / 1000 % length));
  }
}

TEST(pasek_po_przerwie_ponad_2_s_wraca_do_wzoru) {
  static FrameBuffer frame;
  BoardData data = mockBoard();
  const int64_t now = fromWarsaw(2026, 12, 4, 12, 0);
  data.generatedMs = now - 5 * kMinuteMs;
  drawDayScreen(frame, now, 5000, data);
  const int length = tickerLengthNow();
  BoardData shorter = data;
  while (shorter.ticker.size() > 6) shorter.ticker.pop_back();
  drawDayScreen(frame, now + 60000, 61000, shorter);  // przerwa minuty: nowy pokaz, wzor
  const int newLength = tickerLengthNow();
  CHECK(newLength < length);
  CHECK(tickerOffsetNow() == static_cast<int>(61000 * kTickerSpeed / 1000 % newLength));
}

TEST(pogoda_obserwowana_chwila_to_chwila_pliku) {
  const BoardData data = mockBoard();
  CHECK(!std::isnan(data.weather.temp));
  CHECK(data.generatedMs != kNoTime);
  CHECK(data.weather.observedMs == data.generatedMs);
}

TEST(pogoda_nowy_plik_bez_temperatury_zatrzymuje_poprzednia_do_6_godzin) {
  const BoardData old = mockBoard();
  CHECK(!old.weather.night.empty());
  Weather fresh;  // nowy plik: Open-Meteo milczalo, "pogoda": {"teraz": {}, "noc": []}
  CHECK(std::isnan(fresh.temp) && fresh.night.empty());
  // Godzina po poprzednim pliku: zostaje temperatura, ikona, chmury i noc.
  CHECK(carryOverWeather(old.weather, old.generatedMs + 60 * kMinuteMs, fresh));
  CHECK(fresh.temp == old.weather.temp && fresh.icon == old.weather.icon);
  CHECK(fresh.low == old.weather.low || (std::isnan(fresh.low) && std::isnan(old.weather.low)));
  CHECK(fresh.night.size() == old.weather.night.size());
  CHECK(fresh.observedMs == old.weather.observedMs);  // wiek liczony od pierwotnego pliku, nie od przeniesienia
  // Dokladnie 6 godzin: jeszcze tak. Kilka kolejnych brakow z rzedu nie przedluza zycia temperatury.
  Weather edge;
  CHECK(carryOverWeather(old.weather, old.generatedMs + kWeatherCarryMaxMs, edge) && edge.temp == old.weather.temp);
  Weather chain1, chain2;
  CHECK(carryOverWeather(old.weather, old.generatedMs + 4 * 60 * kMinuteMs, chain1));
  CHECK(carryOverWeather(chain1, old.generatedMs + 7 * 60 * kMinuteMs, chain2));  // 7 h od pierwotnego pliku: temperatura przepada
  CHECK(std::isnan(chain2.temp));
  // Po 6 godzinach i minucie: bez temperatury (ale noc zostaje, jej punkty maja wlasne czasy).
  Weather late;
  CHECK(carryOverWeather(old.weather, old.generatedMs + kWeatherCarryMaxMs + kMinuteMs, late));
  CHECK(std::isnan(late.temp) && late.icon.empty() && late.night.size() == old.weather.night.size());
}

TEST(pogoda_nowy_plik_z_temperatura_nie_jest_nadpisywany_poprzednim) {
  const BoardData old = mockBoard();
  Weather fresh = old.weather;
  fresh.temp = old.weather.temp + 5;
  fresh.icon = "snow";
  fresh.night.resize(2);
  fresh.observedMs = old.generatedMs + 30 * kMinuteMs;
  CHECK(!carryOverWeather(old.weather, old.generatedMs + 30 * kMinuteMs, fresh));
  CHECK(fresh.temp == old.weather.temp + 5 && fresh.icon == "snow" && fresh.night.size() == 2);
  // Brak poprzedniej temperatury albo jej chwili: nic nie przenosi sie z temperatury.
  Weather empty, none;
  CHECK(!carryOverWeather(Weather(), old.generatedMs, none));
  Weather unknownTime = old.weather;
  unknownTime.observedMs = kNoTime;
  unknownTime.night.clear();
  CHECK(!carryOverWeather(unknownTime, old.generatedMs, empty) && std::isnan(empty.temp));
  // Nowy plik "z przeszlosci" wzgledem poprzedniego (zepsuty zegar): nie zatrzymujemy temperatury.
  Weather past;
  CHECK(!carryOverWeather(unknownTime, old.generatedMs - kMinuteMs, past));
  Weather backwards;
  CHECK(carryOverWeather(old.weather, old.generatedMs - kMinuteMs, backwards) && std::isnan(backwards.temp));
}
