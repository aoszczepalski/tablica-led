// Logika firmware bez sprzętu: układ paneli, pobieranie, ustawienia z portalu, ekrany pomocnicze.
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "civil_time.h"
#include "data_model.h"
#include "ekrany_pomocnicze.h"
#include "fonts/fonts_gen.h"
#include "konfiguracja.h"
#include "pobieranie.h"
#include "power_estimate.h"
#include "testing.h"
#include "text.h"
#include "uklad_paneli.h"

using namespace tablica;
using namespace tablica::fw;

namespace {

void savePpm(const std::string& name, const Canvas& frame) {
  std::ofstream out(testing::outputDir() + "/fw_" + name + ".ppm", std::ios::binary);
  out << "P6\n" << frame.width() << ' ' << frame.height() << "\n255\n";
  out.write(reinterpret_cast<const char*>(frame.data()), frame.width() * frame.height() * 3);
}

bool contains(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

}  // namespace

TEST(uklady_paneli_pokrywaja_kazda_diode_raz) {
  for (int n = 0; n < kLayoutPresets; ++n) {
    const PanelLayout layout = layoutPreset(n);
    CHECK(isValid(layout) && presetOf(layout) == n);
    std::vector<int> used(kChainWidth * kPanelHeight, 0);
    for (int y = 0; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        const ChainPos p = chainPosition(layout, x, y);
        if (!CHECK(p.x >= 0 && p.x < kChainWidth && p.y >= 0 && p.y < kPanelHeight)) return;
        used[static_cast<std::size_t>(p.y * kChainWidth + p.x)] += 1;
      }
    }
    for (const int count : used) {
      if (!CHECK(count == 1)) return;
    }
  }
  // Domyślny układ (docs/02_sprzet.md): wężyk od lewego górnego, dolny rząd obrócony o 180 stopni.
  const PanelLayout def;
  CHECK(presetOf(def) == 0);
  CHECK(chainPosition(def, 0, 0).x == 0 && chainPosition(def, 64, 0).x == 64);
  // Prawy dolny róg tablicy to trzeci panel łańcucha, obrócony.
  CHECK(chainPosition(def, 127, 63).x == 128 && chainPosition(def, 127, 63).y == 0);
  CHECK(chainPosition(def, 0, 63).x == 192 + 63 && chainPosition(def, 0, 63).y == 0);
  PanelLayout broken;
  broken.segment[1] = 0;
  CHECK(!isValid(broken) && presetOf(broken) == -1);
}

TEST(kolejnosc_kolorow) {
  const Rgb c = rgb(0x102030);
  CHECK(reorder(c, 0) == c);
  CHECK(reorder(c, 5) == rgb(0x302010));
  std::vector<uint32_t> seen;
  for (int order = 0; order < kColorOrders; ++order) {
    const Rgb r = reorder(c, order);
    const uint32_t key = static_cast<uint32_t>(r.r << 16 | r.g << 8 | r.b);
    for (const uint32_t other : seen) CHECK(other != key);
    seen.push_back(key);
  }
}

TEST(odpowiedzi_github_i_kolejne_pobrania) {
  CHECK(classifyResponse(200, 10) == FetchOutcome::kNewData);
  CHECK(classifyResponse(304, -1) == FetchOutcome::kNotModified);
  CHECK(classifyResponse(401, -1) == FetchOutcome::kAccessDenied);
  CHECK(classifyResponse(404, 4999) == FetchOutcome::kAccessDenied);
  CHECK(classifyResponse(403, 4999) == FetchOutcome::kAccessDenied);
  CHECK(classifyResponse(403, -1) == FetchOutcome::kAccessDenied);
  CHECK(classifyResponse(403, 0) == FetchOutcome::kRetry);
  for (const int status : {-1, 0, 429, 500, 502, 301}) CHECK(classifyResponse(status, 100) == FetchOutcome::kRetry);

  CHECK(minutesToNextFetch(FetchOutcome::kNewData, 0, 30) == 30);
  CHECK(minutesToNextFetch(FetchOutcome::kAccessDenied, 3, 30) == 30);
  CHECK(minutesToNextFetch(FetchOutcome::kRetry, 1, 30) == 2);
  CHECK(minutesToNextFetch(FetchOutcome::kRetry, 2, 30) == 5);
  CHECK(minutesToNextFetch(FetchOutcome::kRetry, 3, 30) == 10);
  CHECK(minutesToNextFetch(FetchOutcome::kRetry, 4, 30) == 30);
  CHECK(minutesToNextFetch(FetchOutcome::kRetry, 3, 10) == 10);
}

TEST(pierwsze_uruchomienie_na_niskiej_jasnosci) {
  const DeviceConfig config;
  CHECK(config.settings.brightnessDay == 20 && config.settings.brightnessNight == 8);
  CHECK(config.settings.powerLimitAmps == 3.5);
  CHECK(!config.hasWifi() && config.token.empty());
}

TEST(formularz_portalu) {
  DeviceConfig config;
  CHECK(urlDecode("a+b%21%C5%82%zz%4") == "a b!\xC5\x82%zz%4");
  CHECK(applyForm(config, "zmien_siec=1&nowa_siec=Dom+%26+ogr%C3%B3d&nowe_haslo=tajne-haslo-1&zmien_token=1&nowy_token=+abc_DEF123+&jasnosc_dzien=55&limit=3%2C0"
                          "&szerokosc=52%2C40&dzien_od=06%3A30&noc_od=23%3A00&uklad=3&kolory=5&sterownik=2")
            .empty());
  CHECK(config.wifiName == "Dom & ogr\xC3\xB3""d" && config.wifiPassword == "tajne-haslo-1");
  CHECK(config.token == "abc_DEF123");
  CHECK(config.settings.brightnessDay == 55 && config.settings.powerLimitAmps == 3.0);
  CHECK(config.settings.latitude == 52.40 && config.settings.schedule.dayStartMin == 390);
  CHECK(presetOf(config.layout) == 3 && config.colorOrder == 5 && config.driver == 2);

  // Puste pola sekretów niczego nie kasują, liczby spoza zakresu są przycinane.
  CHECK(applyForm(config, "nowa_siec=&nowe_haslo=&nowy_token=&limit=9&jasnosc_dzien=500&odswiezanie=1").empty());
  CHECK(config.wifiPassword == "tajne-haslo-1" && config.token == "abc_DEF123");
  CHECK(config.settings.powerLimitAmps == 4.5 && config.settings.brightnessDay == 100 && config.fetchMinutes == 10);

  // Błąd w jednym polu nie zmienia niczego.
  const std::string before = config.wifiName;
  CHECK(!applyForm(config, "zmien_siec=1&nowa_siec=Inna&nowe_haslo=krotkie&jasnosc_dzien=1").empty());
  CHECK(config.wifiName == before && config.settings.brightnessDay == 100);
  CHECK(!applyForm(config, "zmien_token=1&nowy_token=ma%20spacje+w+srodku").empty());
  CHECK(!applyForm(config, "uklad=wlasny&odcinek0=1&odcinek1=1&odcinek2=3&odcinek3=4").empty());
  CHECK(!applyForm(config, "dzien_od=23%3A00&noc_od=07%3A00").empty());

  CHECK(applyForm(config, "uklad=wlasny&odcinek0=4&odcinek1=3&odcinek2=2&odcinek3=1&obrot2=1").empty());
  CHECK(config.layout.segment[0] == 3 && config.layout.rotated[2] && !config.layout.rotated[0]);
  // Nowa sieć bez hasła i bez "Sieć bez hasła": błąd, nic się nie zmienia (stare hasło do niej nie pasuje).
  CHECK(!applyForm(config, "zmien_siec=1&nowa_siec=Obca").empty() && config.wifiName != "Obca");
  CHECK(applyForm(config, "zmien_siec=1&nowa_siec=Inna&siec_otwarta=1&usun_token=1").empty());
  CHECK(config.wifiName == "Inna" && config.wifiPassword.empty() && config.token.empty());
  // Kalibracja watomierzem zmienia model prądu.
  CHECK(applyForm(config, "waty_czarny=6%2C0&waty_szary=17").empty());
  CHECK(config.settings.power.idleAmps > 1.0 && config.settings.power.fullWhiteAmps != 16.0);
}

TEST(formularz_przelacznik_mandelbrota) {
  DeviceConfig config;
  CHECK(!config.settings.schedule.onlyMandelbrot && config.settings.mandelbrotPalette == 0);
  CHECK(applyForm(config, "paleta=2&mandelbrot=1").empty());
  CHECK(config.settings.schedule.onlyMandelbrot && config.settings.mandelbrotPalette == 2);
  // Zapis innych pól bez palety niczego tu nie zmienia, a odznaczony haczyk wyłącza ekran.
  CHECK(applyForm(config, "limit=3").empty() && config.settings.schedule.onlyMandelbrot);
  CHECK(applyForm(config, "paleta=1").empty());
  CHECK(!config.settings.schedule.onlyMandelbrot && config.settings.mandelbrotPalette == 1);
  CHECK(applyForm(config, "paleta=7&mandelbrot=1").empty() && !config.settings.schedule.onlyMandelbrot);
  const std::string page = settingsPage(config, "x", "");
  CHECK(contains(page, "name=\"mandelbrot\"") && contains(page, "name=\"paleta\""));
}

TEST(formularz_przelacznik_tylko_notowania) {
  DeviceConfig config;
  CHECK(applyForm(config, "paleta=0&tylko_notowania=1").empty() && config.settings.schedule.onlyQuotes);
  CHECK(applyForm(config, "limit=3").empty() && config.settings.schedule.onlyQuotes);  // bez pola palety bez zmian
  CHECK(applyForm(config, "paleta=0").empty() && !config.settings.schedule.onlyQuotes);
  CHECK(contains(settingsPage(config, "x", ""), "name=\"tylko_notowania\""));
}

TEST(strona_ustawien_pokazuje_ostatni_adres_tablicy) {
  DeviceConfig config;
  CHECK(!contains(settingsPage(config, "x", ""), "Adres tablicy w sieci domowej"));
  config.lastIp = "192.168.1.23";
  CHECK(contains(settingsPage(config, "x", ""), "http://192.168.1.23"));
  config.lastIp = "<b>";
  CHECK(!contains(settingsPage(config, "x", ""), "http://<b>"));
}

TEST(strona_ustawien_nie_pokazuje_sekretow) {
  DeviceConfig config;
  config.wifiName = "<sie\"c>";
  config.wifiPassword = "HASLO-SEKRET-99";
  config.token = "TOKEN-SEKRET-77";
  const std::string page = settingsPage(config, "abc1234", "Zapisano <ok>");
  CHECK(!contains(page, "SEKRET"));
  CHECK(contains(page, "&lt;sie&quot;c&gt;") && contains(page, "Zapisano &lt;ok&gt;") && !contains(page, "<sie"));
  CHECK(contains(page, "Token jest zapisany.") && contains(page, "abc1234"));
  CHECK(contains(page, "name=\"uklad\"") && contains(page, "action=\"/wgraj\""));
}

TEST(ekrany_pomocnicze_i_wzor_kalibracyjny) {
  static FrameBuffer frame;
  static Rgb chainPixels[kChainWidth * kPanelHeight];
  Canvas chain(chainPixels, kChainWidth, kPanelHeight);
  drawSegmentNumbers(chain);
  savePpm("numery", chain);
  CHECK(chain.get(0, 0) == color::kRed && chain.get(64, 0) == color::kGreen);
  drawSetupScreen(frame, "TABLICA-A1B2", "12345678", "192.168.4.1");
  savePpm("ustawienia", frame);
  drawLayoutCheck(frame, 0);
  savePpm("uklad", frame);
  CHECK(estimateAmps(frame, 8, 25) < 2);
  drawColorCheck(frame, 0);
  savePpm("kolory", frame);
  CHECK(estimateAmps(frame, 8, 25) < 2);
  drawDriverPage(frame, driverName(0));
  savePpm("sterownik", frame);
  drawMessage(frame, "TABLICA", "LACZE Z WIFI");
  savePpm("komunikat", frame);
  drawCalibrationBlack(frame);
  CHECK(estimateAmps(frame, 8, 100) < 0.81);
  // Wzór kalibracyjny na pełnej jasności zostaje wyraźnie poniżej limitu i bezpiecznika,
  // także przy najbardziej prądożernym dopuszczalnym modelu.
  drawCalibrationGray(frame);
  const double estimate = estimateAmps(frame, 8, 100);
  CHECK(estimate > 1.8 && estimate < 3.0);
  PowerModel worst;
  worst.idleAmps = 1.6;
  worst.fullWhiteAmps = 24;
  CHECK(estimateAmps(frame, 8, 100, worst) < 4.5);
}

TEST(warianty_sterownika_maja_rozne_czytelne_nazwy) {
  CHECK(kDriverVariants == 6);
  for (int a = 0; a < kDriverVariants; ++a) {
    const std::string name = driverName(a);
    CHECK(!name.empty() && textWidth(name, kF5) <= 120);  // mieści się na stronie 4 programu testowego
    for (int b = a + 1; b < kDriverVariants; ++b) CHECK(name != driverName(b));
    static FrameBuffer frame;
    frame.clear();
    drawDriverPage(frame, name);
  }
  // Numer spoza zakresu daje pierwszy wariant, tak jak przy starcie panele.
  CHECK(std::string(driverName(-1)) == driverName(0) && std::string(driverName(kDriverVariants)) == driverName(0));
}


TEST(tryb_pamieci_paneli_domyslny_6_bitow_podwojny_bufor) {
  using namespace tablica::fw;
  CHECK(DeviceConfig().panelMemory == 1);  // domyslnie 6 bitow (pomiar na sprzecie 3.12.2026: min 36 KB zamiast 1-2 KB)
  CHECK(panelMemory(0).bits == 8 && panelMemory(0).doubleBuffer);
  CHECK(panelMemory(1).bits == 6 && panelMemory(1).doubleBuffer);
  CHECK(panelMemory(2).bits == 8 && !panelMemory(2).doubleBuffer);
  CHECK(panelMemory(3).bits == 6 && !panelMemory(3).doubleBuffer);
  CHECK(panelMemory(4).bits == 7 && panelMemory(4).doubleBuffer && panelMemory(4).approxKb > panelMemory(1).approxKb &&
        panelMemory(4).approxKb < panelMemory(0).approxKb);  // tryb pośredni do porównań
  CHECK(panelMemory(99).approxKb == panelMemory(0).approxKb);  // zła wartość: 8 bitów, podwójny bufor
  DeviceConfig c;
  CHECK(applyForm(c, "pamiec_paneli=3").empty() && c.panelMemory == 3);
  CHECK(applyForm(c, "pamiec_paneli=9").empty() && c.panelMemory == 3);  // poza zakresem ignorowane
}

TEST(pobieranie_czesciej_wokol_otwarc_rynkow_z_paska) {
  std::ifstream in("mock/dane.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  BoardData data;
  CHECK(parseBoardData(text, data) == ParseStatus::kOk);
  const int64_t openPl = utcMsFromCivil(2026, 12, 1, 8, 0);  // GPW 9:00 czasu warszawskiego
  const int64_t minute = 60 * 1000;
  // Tuż przed otwarciem: budzenie na 3 minuty po nim.
  CHECK(minutesToNextFetchNearOpens(30, openPl - 10 * minute, data) == 13);
  CHECK(minutesToNextFetchNearOpens(30, openPl - 2 * minute, data) == 5);
  // W pierwszych 35 minutach co 5 minut, potem zwykły odstęp.
  CHECK(minutesToNextFetchNearOpens(30, openPl + 10 * minute, data) == 5);
  CHECK(minutesToNextFetchNearOpens(30, openPl + 34 * minute, data) == 5);
  CHECK(minutesToNextFetchNearOpens(30, utcMsFromCivil(2026, 12, 1, 12, 0), data) == 30);
  // Krótszy odstęp użytkownika zostaje krótszy; brak danych: bez zmian.
  CHECK(minutesToNextFetchNearOpens(3, openPl + 10 * minute, data) == 3);
  CHECK(minutesToNextFetchNearOpens(30, openPl + 10 * minute, BoardData()) == 30);
}

TEST(pobieranie_wokol_terminow_swiezosci_z_pliku) {
  BoardData data;
  const std::string text =
      "{\"wersja\":2,\"stopy\":[],\"pasek\":[{\"nazwa\":\"USDPLN\",\"wartosc\":4.1,\"data\":\"2026-12-04\","
      "\"szara_od_utc\":\"2026-12-07T11:15:00Z\"}],\"rentownosci_10y\":[{\"kod\":\"US\",\"wartosc\":5.0,"
      "\"data\":\"2026-12-04\",\"szara_od_utc\":\"2026-12-08T00:35:00Z\",\"zolta_od_utc\":\"2026-12-09T00:35:00Z\"}]}";
  CHECK(parseBoardData(text, data) == ParseStatus::kOk);
  const int64_t minute = 60 * 1000;
  const int64_t usd = utcMsFromCivil(2026, 12, 7, 11, 15);
  CHECK(minutesToNextFetchNearOpens(30, usd - 20 * minute, data) == 15);  // budzenie na 5 minut przed terminem
  CHECK(minutesToNextFetchNearOpens(30, usd - 5 * minute, data) == 5);    // okno: co 5 minut
  CHECK(minutesToNextFetchNearOpens(30, usd + 20 * minute, data) == 5);
  CHECK(minutesToNextFetchNearOpens(30, usd + 36 * minute, data) == 30);  // po oknie zwykły odstęp
  const int64_t us = utcMsFromCivil(2026, 12, 8, 0, 35);
  CHECK(minutesToNextFetchNearOpens(30, us + 2 * minute, data) == 5);     // termin publikacji 10Y USA
  CHECK(minutesToNextFetchNearOpens(30, utcMsFromCivil(2026, 12, 9, 0, 40), data) == 5);  // żółta od
}
