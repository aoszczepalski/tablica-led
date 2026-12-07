// Wybór ekranów w pilocie (core/screen_choice, core/remote, strona pilota): przyciski grup i widoków, wybór stały
// do zmiany, trwałość po restarcie, nieaktywne przyciski, powrót do NOTOWAN.
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "civil_time.h"
#include "heat_data.h"
#include "napis_zapis.h"
#include "pilot.h"
#include "remote.h"
#include "screen_choice.h"
#include "testing.h"

using namespace tablica;

namespace {

Settings heatOn() {
  Settings s;
  s.f8Enabled = false;
  s.heatEnabled = true;
  s.sunBrightness = false;  // jasność z planu godzinowego, bez Słońca
  return sanitized(s);
}

ChoiceAvailability boards(int count) {
  ChoiceAvailability a;
  a.heatBoards = count;
  return a;
}

Command pin(int entry) { return Command{CommandKind::kPinScreen, entry, 0}; }
int entry(const char* id) { return choiceIndexFromId(id); }

std::string readFile(const char* path) {
  std::ifstream in(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

}  // namespace

TEST(wybor_tabela_grupy_widoki_i_kolejnosc_plansz_heat) {
  CHECK(kChoiceEntries == 18 && kChoiceGroups == 6);
  // Grupy po kolei: NOTOWANIA 1, HEAT MAPY 4, OMOWIENIA 2, KALENDARZ 3, ŚWIAT 4, INNE 4 widoki, widoki numerowane od zera bez luk.
  const int expected[kChoiceGroups] = {1, 4, 2, 3, 4, 4};
  for (int g = 0; g < kChoiceGroups; ++g) {
    for (int v = 0; v < expected[g]; ++v) CHECK(choiceIndex(g, v) >= 0);
    CHECK(choiceIndex(g, expected[g]) == -1);
  }
  // Identyfikatory są niepowtarzalne i prowadzą z powrotem do tego samego wiersza.
  for (int i = 0; i < kChoiceEntries; ++i) {
    CHECK(choiceIndexFromId(choiceEntry(i).id) == i);
    CHECK(choiceIndex(static_cast<int>(choiceEntry(i).group), choiceEntry(i).view) == i);
  }
  // Stare wiersze mają te same numery i identyfikatory co przed zmianą układu (zapisy `1:id` i numery z pilota działają dalej),
  // nowe są na końcu tabeli.
  const char* oldIds[10] = {"notowania", "heat.sp500", "heat.wig", "heat.stoxx600", "heat.krypto",
                            "omowienia.wig20", "omowienia.mag7", "kalendarz.dzien", "kalendarz.tydzien", "kalendarz.miesiac"};
  const char* newIds[8] = {"swiat.mapa", "swiat.niebo", "swiat.uklad", "swiat.swieta", "inne.f8", "inne.mandelbrot", "inne.rysowanie",
                           "inne.napis"};
  for (int i = 0; i < 10; ++i) CHECK(std::string(choiceEntry(i).id) == oldIds[i]);
  for (int i = 0; i < 8; ++i) CHECK(std::string(choiceEntry(10 + i).id) == newIds[i]);
  CHECK(choiceEntry(entry("swiat.mapa")).screen == Screen::kMap && choiceEntry(entry("swiat.niebo")).screen == Screen::kSky);
  CHECK(choiceEntry(entry("swiat.uklad")).screen == Screen::kSolar && choiceEntry(entry("swiat.swieta")).screen == Screen::kXmas);
  CHECK(choiceEntry(entry("inne.f8")).screen == Screen::kWarsaw && choiceEntry(entry("inne.mandelbrot")).screen == Screen::kMandelbrot);
  // Rysowanie jest w rdzeniu (C11, ekran kDrawing), wzornika diod na liście nie ma (to przycisk w Diagnostyce).
  CHECK(choiceEntry(entry("inne.rysowanie")).programmed && choiceEntry(entry("inne.rysowanie")).screen == Screen::kDrawing);
  CHECK(entry("inne.wzornik") == -1);
  for (int i = 0; i < kChoiceEntries; ++i) CHECK(choiceEntry(i).screen != Screen::kTest);
  // Heat mapy: numer planszy w tabeli to numer planszy w pliku (S&P 500, WIG, STOXX 600, KRYPTO).
  HeatBoards heat;
  CHECK(parseHeatBoards(readFile("mock/heatmapy.json"), heat) == ParseStatus::kOk);
  CHECK(heat.boards.size() == 4);
  const char* ids[4] = {"heat.sp500", "heat.wig", "heat.stoxx600", "heat.krypto"};
  const char* names[4] = {"S&P500", "WIG", "STOXX600", "KRYPTO"};
  for (int b = 0; b < 4; ++b) {
    CHECK(choiceEntry(entry(ids[b])).board == b && choiceEntry(entry(ids[b])).screen == Screen::kHeat);
    CHECK(heat.boards[static_cast<size_t>(b)].name == names[b]);
  }
  // OMOWIENIA to ekrany WIG20 i MAG 7 (wymagają spolki.json), KALENDARZ ma ekran z widokiem jako numerem w grupie.
  CHECK(choiceEntry(entry("omowienia.wig20")).programmed && choiceEntry(entry("omowienia.wig20")).screen == Screen::kWig20);
  CHECK(choiceEntry(entry("omowienia.mag7")).programmed && choiceEntry(entry("omowienia.mag7")).screen == Screen::kMag7);
  for (int v = 0; v < 3; ++v) {
    const char* id = v == 0 ? "kalendarz.dzien" : v == 1 ? "kalendarz.tydzien" : "kalendarz.miesiac";
    CHECK(entry(id) >= 0 && choiceEntry(entry(id)).programmed && choiceEntry(entry(id)).screen == Screen::kCalendar);
    CHECK(choiceEntry(entry(id)).view == v);
  }
}

TEST(wybor_strona_pilota_ma_ta_sama_tabele_co_rdzen) {
  const std::string js = readFile("firmware/pilot/pilot.js");
  const size_t at = js.find("const WYBOR = [");
  CHECK(at != std::string::npos);
  const size_t end = js.find("];", at);
  size_t pos = at;
  int count = 0;
  // Wiersz: ['identyfikator', numer grupy, 'napis', 'podpis'].
  while (true) {
    const size_t open = js.find("['", pos);
    if (open == std::string::npos || open > end) break;
    const size_t close = js.find('\'', open + 2);
    const std::string id = js.substr(open + 2, close - open - 2);
    CHECK(count < kChoiceEntries && id == choiceEntry(count).id);
    const int group = std::stoi(js.substr(js.find(',', close) + 1));
    CHECK(group == static_cast<int>(choiceEntry(count).group));
    pos = js.find(']', open) + 1;
    ++count;
  }
  CHECK(count == kChoiceEntries);
  // Wiersze tylko na czas (F8) są na stronie w liście TYLKO_NA_CZAS, i tylko one.
  const size_t timedAt = js.find("const TYLKO_NA_CZAS = [");
  CHECK(timedAt != std::string::npos);
  const std::string timedList = js.substr(timedAt, js.find("];", timedAt) - timedAt);
  for (int i = 0; i < kChoiceEntries; ++i) {
    const bool onPage = timedList.find(std::string("'") + choiceEntry(i).id + "'") != std::string::npos;
    CHECK(onPage == choiceEntry(i).timedOnly);
  }
  // Sekcje strony: grupy 0 do 3 to Rynki (0), kWorld Świat i niebo (1), kOther Inne (2).
  CHECK(js.find("const SEKCJA_GRUPY = [0, 0, 0, 0, 1, 2];") != std::string::npos);
}

TEST(wybor_przyciski_nieaktywne_z_powodem_i_nie_przelaczaja) {
  const Settings off = sanitized(Settings());  // heatEnabled domyślnie false
  const Settings on = heatOn();
  const int64_t now = fromWarsaw(2026, 12, 5, 12, 0);
  // Heat wyłączony w ustawieniach: powód "wyłączone", nawet gdy dane są.
  CHECK(choiceStatus(entry("heat.wig"), off, boards(4)) == ChoiceStatus::kDisabled);
  // Włączony, ale bez pliku albo bez planszy: brak danych. Przed pierwszym odczytem: czekam.
  CHECK(choiceStatus(entry("heat.wig"), on, boards(0)) == ChoiceStatus::kNoData);
  CHECK(choiceStatus(entry("heat.krypto"), on, boards(3)) == ChoiceStatus::kNoData);
  CHECK(choiceStatus(entry("heat.krypto"), on, boards(4)) == ChoiceStatus::kAvailable);
  CHECK(choiceStatus(entry("heat.wig"), on, boards(kBoardsUnknown)) == ChoiceStatus::kWaiting);
  // WIG20 i MAG 7: zaprogramowane, ale bez wczytanego spolki.json brak danych (tablica jeszcze go nie pobiera).
  CHECK(choiceStatus(entry("omowienia.wig20"), on, boards(4)) == ChoiceStatus::kNoData);
  CHECK(choiceStatus(entry("kalendarz.dzien"), on, boards(4)) == ChoiceStatus::kNoData);
  {
    ChoiceAvailability withSpolki = boards(4);
    withSpolki.spolkiWig20 = 20;
    withSpolki.spolkiMag7 = kBoardsUnknown;
    CHECK(choiceStatus(entry("omowienia.wig20"), off, withSpolki) == ChoiceStatus::kAvailable);  // bez zależności od heat
    CHECK(choiceStatus(entry("omowienia.mag7"), off, withSpolki) == ChoiceStatus::kWaiting);
  }
  CHECK(choiceStatus(entry("notowania"), off, boards(0)) == ChoiceStatus::kAvailable);
  // Nowe ekrany: mapa, niebo, układ, F5 i Mandelbrot zawsze dostępne, F8 zależy od ustawienia, Rysowanie w budowie.
  const char* always[] = {"swiat.mapa", "swiat.niebo", "swiat.uklad", "swiat.swieta", "inne.mandelbrot"};
  for (const char* id : always) CHECK(choiceStatus(entry(id), off, boards(0)) == ChoiceStatus::kAvailable);
  CHECK(choiceStatus(entry("inne.f8"), off, boards(0)) == ChoiceStatus::kDisabled);
  Settings f8on = off;
  f8on.f8Enabled = true;
  CHECK(choiceStatus(entry("inne.f8"), f8on, boards(0)) == ChoiceStatus::kAvailable);
  CHECK(choiceStatus(entry("inne.rysowanie"), f8on, boards(4)) == ChoiceStatus::kNoData);  // bez pamięci na płótno (drawingReady)
  // Polecenie nieaktywnego przycisku jest odrzucone i niczego nie zmienia.
  const char* blocked[] = {"heat.sp500", "omowienia.mag7", "kalendarz.dzien", "kalendarz.tydzien", "kalendarz.miesiac",
                           "inne.rysowanie", "inne.f8"};
  Remote r;
  CHECK(applyCommand(r, Command{CommandKind::kShowScreen, static_cast<int>(Screen::kMap), 15}, now, off));
  const Remote before = r;
  for (const char* id : blocked) {
    CHECK(!applyCommand(r, pin(entry(id)), now, off, boards(4)));  // heat wyłączony, reszta bez danych albo niezaprogramowana
  }
  CHECK(!applyCommand(r, pin(entry("heat.wig")), now, on, boards(0)));  // brak danych
  CHECK(!applyCommand(r, pin(entry("heat.wig")), now, on));              // domyślnie: nic nie wiadomo o danych
  CHECK(!applyCommand(r, pin(entry("omowienia.wig20")), now, on, boards(4)));
  CHECK(!applyCommand(r, pin(-1), now, on, boards(4)) && !applyCommand(r, pin(kChoiceEntries), now, on, boards(4)));
  CHECK(r.choice == before.choice && r.screenSet == before.screenSet && r.screen == before.screen);
  CHECK(r.choiceLost == 0);
  // Ekran z nadpisania zostaje, plan i wybór niezmienione.
  const Shown shown = resolve(r, now, off, AutoLight(), boards(4));
  CHECK(shown.manual && shown.screen == Screen::kMap && !shown.pinned);
}

TEST(wybor_heat_zostaje_bez_wygasania_i_wskazuje_plansze) {
  const Settings s = heatOn();
  const int64_t t0 = fromWarsaw(2026, 12, 5, 12, 0);
  Remote r;
  CHECK(applyCommand(r, pin(entry("heat.wig")), t0, s, boards(4)));
  // Po dobie, tygodniu i miesiącu, w dzień i w nocy: dalej heat, plansza WIG, bez końca, bez "ręcznie".
  const int64_t laterTimes[] = {t0 + 30 * kMinuteMs, t0 + 6 * 3600000LL, t0 + 7 * kDayMs, t0 + 40 * kDayMs};
  for (const int64_t later : laterTimes) {
    expireRemote(r, later);
    const Shown shown = resolve(r, later, s, AutoLight(), boards(4));
    CHECK(shown.pinned && !shown.manual && !shown.show);
    CHECK(shown.screen == Screen::kHeat && shown.heatBoard == 1);
    CHECK(shown.endMs == kUntilCancelled && shown.startMs == t0);
    CHECK(withRemote(s, r).heatBoard == 1);
  }
  // Jasność wg pory doby, bez wygaszania na brzegach odcinków planu (jak ekran nadpisany).
  CHECK(resolve(r, fromWarsaw(2026, 12, 5, 23, 0), s, AutoLight(), boards(4)).brightness == s.brightnessNight);
  CHECK(resolve(r, fromWarsaw(2026, 12, 6, 12, 0), s, AutoLight(), boards(4)).brightness == s.brightnessDay);
  // Zmiana widoku w obrębie grupy: inna plansza, nadal bez rotacji.
  CHECK(applyCommand(r, pin(entry("heat.krypto")), t0 + 1000, s, boards(4)));
  CHECK(resolve(r, t0 + 2000, s, AutoLight(), boards(4)).heatBoard == 3);
  // Bez wyboru tablica pokazuje plan.
  const Remote none;
  const Shown plan = resolve(none, t0, s, AutoLight(), boards(4));
  CHECK(!plan.pinned && plan.screen == segmentAt(t0, s.schedule).screen);
}

TEST(wybor_czasowe_nadpisanie_i_pokaz_sa_nad_wyborem_i_wracaja_do_niego) {
  const Settings s = heatOn();
  const int64_t t0 = fromWarsaw(2026, 12, 5, 12, 0);
  Remote r;
  CHECK(applyCommand(r, pin(entry("heat.stoxx600")), t0, s, boards(4)));
  CHECK(applyCommand(r, Command{CommandKind::kShowScreen, static_cast<int>(Screen::kSolar), 15}, t0 + 1000, s, boards(4)));
  Shown shown = resolve(r, t0 + 2000, s, AutoLight(), boards(4));
  CHECK(shown.manual && shown.screen == Screen::kSolar && !shown.pinned);
  CHECK(r.choice == entry("heat.stoxx600"));  // wybór niezależny od nadpisania
  const int64_t later = t0 + 1000 + 15 * kMinuteMs;
  expireRemote(r, later);
  shown = resolve(r, later, s, AutoLight(), boards(4));
  CHECK(!shown.manual && shown.pinned && shown.screen == Screen::kHeat && shown.heatBoard == 2);
  // Plansza z czasowego polecenia "heat" nie przesłania wyboru po jego wygaśnięciu.
  CHECK(applyCommand(r, Command{CommandKind::kHeatBoard, 0, 5}, later, s, boards(4)));
  CHECK(resolve(r, later + 1000, s, AutoLight(), boards(4)).heatBoard == 0);
  expireRemote(r, later + 6 * kMinuteMs);
  CHECK(resolve(r, later + 6 * kMinuteMs, s, AutoLight(), boards(4)).heatBoard == 2);
  CHECK(withRemote(s, r).heatBoard == 2);
  // Nowy wybór zastępuje trwające nadpisanie.
  CHECK(applyCommand(r, Command{CommandKind::kShowScreen, static_cast<int>(Screen::kMap), 0}, later, s));
  CHECK(applyCommand(r, pin(entry("heat.wig")), later + 10, s, boards(4)));
  shown = resolve(r, later + 20, s, AutoLight(), boards(4));
  CHECK(!shown.manual && shown.pinned && shown.heatBoard == 1);
  // "Następny" wychodzi z wybranego ekranu na czas (godzina), potem wraca do wyboru.
  CHECK(applyCommand(r, Command{CommandKind::kNext, 0, 0}, later + 30, s, boards(4)));
  shown = resolve(r, later + 40, s, AutoLight(), boards(4));
  CHECK(shown.manual && shown.screen != Screen::kHeat);
  expireRemote(r, later + 30 + 61 * kMinuteMs);
  CHECK(resolve(r, later + 30 + 61 * kMinuteMs, s, AutoLight(), boards(4)).pinned);
}

TEST(wybor_wrot_do_notowan_i_do_planu_czysci_wybor) {
  const Settings s = heatOn();
  const int64_t t0 = fromWarsaw(2026, 12, 5, 12, 0);
  Remote r;
  CHECK(applyCommand(r, pin(entry("heat.sp500")), t0, s, boards(4)));
  CHECK(r.choice >= 0);
  // NOTOWANIA zawsze działa (także bez danych i z wyłączonym heat), czyści wybór i czasowe nadpisanie.
  CHECK(applyCommand(r, Command{CommandKind::kShowScreen, static_cast<int>(Screen::kMap), 0}, t0, s));
  CHECK(applyCommand(r, pin(entry("notowania")), t0 + 10, sanitized(Settings()), boards(0)));
  CHECK(r.choice == -1 && !r.screenSet);
  CHECK(!resolve(r, t0 + 20, s, AutoLight(), boards(4)).pinned);
  // "Wróć do planu" kończy też wybór.
  CHECK(applyCommand(r, pin(entry("heat.krypto")), t0 + 30, s, boards(4)));
  CHECK(applyCommand(r, Command{CommandKind::kResume, 0, 0}, t0 + 40, s));
  CHECK(r.choice == -1 && pinnedChoiceText(r.choice).empty());
  // Nowy wybór kasuje zapamiętany powód cofnięcia.
  CHECK(applyCommand(r, pin(entry("heat.krypto")), t0 + 50, s, boards(4)));
  CHECK(validateChoice(r, s, boards(0)) && r.choiceLost != 0);
  CHECK(applyCommand(r, pin(entry("notowania")), t0 + 60, s, boards(0)));
  CHECK(r.choiceLost == 0 && r.choiceLostEntry == -1);
}

TEST(wybor_utrata_danych_cofa_do_notowan_z_powodem) {
  const Settings s = heatOn();
  const int64_t t0 = fromWarsaw(2026, 12, 5, 12, 0);
  Remote r;
  CHECK(applyCommand(r, pin(entry("heat.krypto")), t0, s, boards(4)));
  CHECK(!validateChoice(r, s, boards(4)) && r.choice == entry("heat.krypto"));  // dane są: bez zmian
  // Zanim ktokolwiek sprawdzi, resolve nie pokaże pustego ekranu: wraca plan.
  Shown shown = resolve(r, t0 + 10, s, AutoLight(), boards(0));
  CHECK(!shown.pinned && shown.screen == segmentAt(t0 + 10, s.schedule).screen);
  // Plik znika: wybór cofnięty, powód "brak danych" i który widok.
  CHECK(validateChoice(r, s, boards(0)));
  CHECK(r.choice == -1 && r.choiceLost == static_cast<int>(ChoiceStatus::kNoData) && r.choiceLostEntry == entry("heat.krypto"));
  CHECK(!validateChoice(r, s, boards(0)));  // drugi raz nic do cofania
  // Jedna plansza znika z pliku: cofnięty tylko ten, który ją pokazywał.
  CHECK(applyCommand(r, pin(entry("heat.wig")), t0 + 20, s, boards(4)));
  CHECK(!validateChoice(r, s, boards(2)) && r.choice == entry("heat.wig"));
  CHECK(applyCommand(r, pin(entry("heat.stoxx600")), t0 + 30, s, boards(4)));
  CHECK(validateChoice(r, s, boards(2)) && r.choiceLost == static_cast<int>(ChoiceStatus::kNoData));
  // Wyłączenie heat w ustawieniach: powód "wyłączone w ustawieniach".
  CHECK(applyCommand(r, pin(entry("heat.sp500")), t0 + 40, s, boards(4)));
  Settings off = s;
  off.heatEnabled = false;
  CHECK(validateChoice(r, off, boards(4)) && r.choiceLost == static_cast<int>(ChoiceStatus::kDisabled));
  // Przed pierwszym odczytem danych (start) wybór czeka, niczego nie cofa i nie pokazuje pustego ekranu.
  CHECK(applyCommand(r, pin(entry("heat.sp500")), t0 + 50, s, boards(4)));
  CHECK(!validateChoice(r, s, boards(kBoardsUnknown)) && r.choice == entry("heat.sp500"));
  CHECK(!resolve(r, t0 + 60, s, AutoLight(), boards(kBoardsUnknown)).pinned);
  CHECK(resolve(r, t0 + 60, s, AutoLight(), boards(4)).pinned);
}

TEST(wybor_trwalosc_po_restarcie_zapis_i_stare_ustawienia) {
  const Settings s = heatOn();
  const int64_t t0 = fromWarsaw(2026, 12, 5, 12, 0);
  // Zapis: napis z wersją, który tablica trzyma w pamięci nieulotnej.
  Remote r;
  CHECK(applyCommand(r, pin(entry("heat.wig")), t0, s, boards(4)));
  const std::string saved = pinnedChoiceText(r.choice);
  CHECK(saved == "1:heat.wig");
  // Restart: ustawienia z zapisanego napisu, stan sterowania odtworzony, ekran ten sam, bez czasu wygaśnięcia.
  Settings loaded = heatOn();
  const int index = pinnedChoiceFromText(saved);
  CHECK(index == entry("heat.wig"));
  loaded.pinnedGroup = static_cast<int>(choiceEntry(index).group);
  loaded.pinnedView = choiceEntry(index).view;
  loaded = sanitized(loaded);
  CHECK(loaded.pinnedGroup == 1 && loaded.pinnedView == 1);
  Remote after;  // nowy rozruch: stan pusty
  restoreChoice(after, loaded);
  CHECK(after.choice == entry("heat.wig"));
  const int64_t weekLater = t0 + 7 * kDayMs;
  Shown shown = resolve(after, weekLater, loaded, AutoLight(), boards(4));
  CHECK(shown.pinned && shown.screen == Screen::kHeat && shown.heatBoard == 1);
  // Po restarcie bez danych heat: wybór czeka i plan jest pokazywany, a po wczytaniu danych wybór wchodzi.
  CHECK(!resolve(after, weekLater, loaded, AutoLight(), boards(kBoardsUnknown)).pinned);
  // Stare ustawienia (brak zapisu), pusty napis, śmieci, nieznany identyfikator, inna wersja: brak wyboru.
  CHECK(pinnedChoiceFromText("") == -1);
  CHECK(pinnedChoiceFromText("1:") == -1);
  CHECK(pinnedChoiceFromText("heat.wig") == -1);       // bez wersji
  CHECK(pinnedChoiceFromText("2:heat.wig") == -1);     // wersja z przyszłości
  CHECK(pinnedChoiceFromText("1:heat.nieistnieje") == -1);
  CHECK(pinnedChoiceFromText("1:notowania") == -1);    // NOTOWANIA to brak wyboru, nie zapisujemy go
  CHECK(pinnedChoiceText(-1).empty() && pinnedChoiceText(entry("notowania")).empty() && pinnedChoiceText(99).empty());
  Remote fresh;
  restoreChoice(fresh, sanitized(Settings()));
  CHECK(fresh.choice == -1);
  // Ustawienia z błędną parą (np. po zmianie tabeli) sanitized zamienia na brak wyboru.
  Settings bad = heatOn();
  bad.pinnedGroup = 2;
  bad.pinnedView = 7;
  CHECK(sanitized(bad).pinnedGroup == -1 && sanitized(bad).pinnedView == -1);
  bad.pinnedGroup = 0;  // NOTOWANIA nie jest wyborem
  bad.pinnedView = 0;
  CHECK(sanitized(bad).pinnedGroup == -1);
  // Każdy wiersz tabeli przechodzi zapis i odczyt na ten sam wiersz.
  for (int i = 1; i < kChoiceEntries; ++i) {
    if (choiceEntry(i).timedOnly) CHECK(pinnedChoiceText(i).empty() && pinnedChoiceFromText(std::string("1:") + choiceEntry(i).id) == -1);
    else CHECK(pinnedChoiceFromText(pinnedChoiceText(i)) == i);
  }
  // Nowe wiersze przechodzą zapis i odczyt przez ustawienia (grupa i widok), F8 nie.
  for (const char* id : {"swiat.mapa", "swiat.swieta", "inne.mandelbrot"}) {
    Settings withNew = heatOn();
    withNew.pinnedGroup = static_cast<int>(choiceEntry(entry(id)).group);
    withNew.pinnedView = choiceEntry(entry(id)).view;
    withNew = sanitized(withNew);
    CHECK(withNew.pinnedGroup >= 0);
    Remote restored;
    restoreChoice(restored, withNew);
    CHECK(restored.choice == entry(id));
  }
  {
    Settings f8Pinned = heatOn();
    f8Pinned.pinnedGroup = static_cast<int>(ChoiceGroup::kOther);
    f8Pinned.pinnedView = 0;
    CHECK(sanitized(f8Pinned).pinnedGroup == -1);  // F8 na stałe nie przeżywa restartu, nawet z ręcznie wpisanym zapisem
    Remote restored;
    restoreChoice(restored, f8Pinned);
    CHECK(restored.choice == -1);
  }
  // Zapisany wybór ekranu bez wczytanych danych (spolki.json) nie daje przełączenia na pusty ekran.
  Remote stale;
  Settings old = heatOn();
  old.pinnedGroup = 2;  // OMOWIENIA: bez wczytanego spolki.json
  old.pinnedView = 1;
  restoreChoice(stale, sanitized(old));
  CHECK(stale.choice == entry("omowienia.mag7"));
  CHECK(!resolve(stale, t0, s, AutoLight(), boards(4)).pinned);
  CHECK(validateChoice(stale, s, boards(4)) && stale.choiceLost == static_cast<int>(ChoiceStatus::kNoData));
}

TEST(wybor_polecenie_z_adresu_i_stan_dla_strony_pilota) {
  Command parsed;
  CHECK(parseCommand("wybor", 2, 0, parsed) && parsed.kind == CommandKind::kPinScreen && parsed.value == 2);
  CHECK(fw::commandFromArgs("wybor", "3", "", parsed) && parsed.kind == CommandKind::kPinScreen && parsed.value == 3);
  CHECK(!fw::commandFromArgs("wybor", "abc", "", parsed));
  // Stan: wybrany wiersz, powód cofnięcia i status każdego przycisku w kolejności tabeli.
  fw::PilotStatus status;
  status.choice = entry("heat.wig");
  status.choiceLost = static_cast<int>(ChoiceStatus::kNoData);
  status.choiceLostEntry = entry("heat.krypto");
  for (int i = 0; i < kChoiceEntries; ++i) status.choiceState[i] = static_cast<int>(choiceStatus(i, heatOn(), boards(2)));
  const std::string json = fw::statusJson(status);
  CHECK(json.find("\"wybor\":2,") != std::string::npos);
  CHECK(json.find("\"wyborBrak\":3,\"wyborBrakWiersz\":4,") != std::string::npos);
  // notowania dostępne, S&P i WIG dostępne, STOXX i KRYPTO, WIG20, MAG 7 i trzy widoki kalendarza bez danych.
  // Dalej: mapa, niebo, układ, F5 i Mandelbrot dostępne, F8 wyłączony w ustawieniach (2), Rysowanie bez pamięci na płótno w tym teście (3), napis bez treści (3).
  CHECK(json.find("\"wyborDost\":[0,0,0,3,3,3,3,3,3,3,0,0,0,0,2,0,3,3]") != std::string::npos);
  // Wybór na czas: wiersz i koniec w stanie.
  status.timedChoice = entry("swiat.mapa");
  status.timedChoiceUntilMs = 1234567890123;
  const std::string timedJson = fw::statusJson(status);
  CHECK(timedJson.find("\"wyborCzas\":10,\"wyborCzasDo\":1234567890123,") != std::string::npos);
  CHECK(fw::commandFromArgs("wybor", "10", "60", parsed) && parsed.kind == CommandKind::kPinScreen && parsed.minutes == 60);
}

namespace {

Settings withF8() {
  Settings s = heatOn();
  s.f8Enabled = true;
  return sanitized(s);
}

Command pinFor(int entry, int minutes) { return Command{CommandKind::kPinScreen, entry, minutes}; }

}  // namespace

TEST(wybor_na_czas_wygasa_i_wraca_do_wyboru_na_stale_albo_planu) {
  const Settings s = withF8();
  const int64_t t0 = fromWarsaw(2026, 12, 5, 12, 0);
  // Z wyborem na stałe (mapa): Mandelbrot na 15 min, potem znowu mapa.
  Remote r;
  CHECK(applyCommand(r, pin(entry("swiat.mapa")), t0, s));
  CHECK(applyCommand(r, pinFor(entry("inne.mandelbrot"), 15), t0 + 1000, s));
  Shown shown = resolve(r, t0 + 2000, s);
  CHECK(shown.pinned && shown.timed && shown.screen == Screen::kMandelbrot);
  CHECK(shown.startMs == t0 + 1000 && shown.endMs == t0 + 1000 + 15 * kMinuteMs);
  CHECK(r.choice == entry("swiat.mapa"));  // wybór na stałe nietknięty
  expireRemote(r, t0 + 1000 + 15 * kMinuteMs - 1);
  CHECK(resolve(r, t0 + 1000 + 15 * kMinuteMs - 1, s).screen == Screen::kMandelbrot);
  expireRemote(r, t0 + 1000 + 15 * kMinuteMs);
  shown = resolve(r, t0 + 1000 + 15 * kMinuteMs, s);
  CHECK(r.timedChoice == -1 && shown.pinned && !shown.timed && shown.screen == Screen::kMap && shown.endMs == kUntilCancelled);
  // Bez wyboru na stałe po upływie czasu wraca plan doby.
  Remote plan;
  CHECK(applyCommand(plan, pinFor(entry("swiat.uklad"), 60), t0, s));
  shown = resolve(plan, t0 + 10, s);
  CHECK(shown.pinned && shown.timed && shown.screen == Screen::kSolar);
  expireRemote(plan, t0 + 60 * kMinuteMs);
  shown = resolve(plan, t0 + 60 * kMinuteMs, s);
  CHECK(!shown.pinned && !shown.timed && shown.screen == segmentAt(t0 + 60 * kMinuteMs, s.schedule).screen);
  // Nawet bez expireRemote resolve nie pokazuje wyboru po jego końcu (3 h).
  CHECK(applyCommand(plan, pinFor(entry("swiat.niebo"), 180), t0, s));
  CHECK(resolve(plan, t0 + 179 * kMinuteMs, s).screen == Screen::kSky);
  CHECK(!resolve(plan, t0 + 180 * kMinuteMs, s).pinned);
  // Nadpisanie z czasem (np. "Test paneli 1 min": ekran Wzornik) jest nad wyborem, po nim wraca wybór na czas.
  CHECK(applyCommand(plan, pinFor(entry("swiat.mapa"), 60), t0, s));
  CHECK(applyCommand(plan, Command{CommandKind::kShowScreen, static_cast<int>(Screen::kTest), 1}, t0 + 1000, s));
  shown = resolve(plan, t0 + 2000, s);
  CHECK(shown.manual && shown.screen == Screen::kTest && !shown.pinned);
  expireRemote(plan, t0 + 1000 + kMinuteMs);
  shown = resolve(plan, t0 + 1000 + kMinuteMs, s);
  CHECK(!shown.manual && shown.pinned && shown.timed && shown.screen == Screen::kMap);
  // Nowy wybór na stałe kończy wybór na czas, "plan" kończy oba.
  CHECK(applyCommand(r, pinFor(entry("swiat.niebo"), 60), t0, s));
  CHECK(applyCommand(r, pin(entry("swiat.uklad")), t0 + 10, s));
  CHECK(r.timedChoice == -1 && r.choice == entry("swiat.uklad"));
  CHECK(applyCommand(r, pinFor(entry("swiat.niebo"), 60), t0 + 20, s));
  CHECK(applyCommand(r, Command{CommandKind::kResume, 0, 0}, t0 + 30, s));
  CHECK(r.timedChoice == -1 && r.choice == -1 && !resolve(r, t0 + 40, s).pinned);
  // NOTOWANIA na czas przy wyborze na stałe: pokazuje ekran Notowania i wraca.
  CHECK(applyCommand(r, pin(entry("swiat.mapa")), t0 + 50, s));
  CHECK(applyCommand(r, pinFor(entry("notowania"), 15), t0 + 60, s));
  shown = resolve(r, t0 + 70, s);
  CHECK(shown.pinned && shown.timed && shown.screen == Screen::kDay && r.choice == entry("swiat.mapa"));
  // Za długi czas i nieaktywny wiersz: odrzucone, stan bez zmian.
  const Remote before = r;
  CHECK(!applyCommand(r, pinFor(entry("swiat.mapa"), kMaxManualMin + 1), t0 + 80, s));
  CHECK(!applyCommand(r, pinFor(entry("heat.wig"), 15), t0 + 80, s, boards(0)));
  CHECK(!applyCommand(r, pinFor(entry("inne.rysowanie"), 15), t0 + 80, s));
  CHECK(r.timedChoice == before.timedChoice && r.timedUntilMs == before.timedUntilMs && r.choice == before.choice);
}

TEST(wybor_f8_tylko_na_czas_a_restart_usuwa_czas) {
  const Settings s = withF8();
  const int64_t t0 = fromWarsaw(2026, 12, 5, 12, 0);
  const int f8 = entry("inne.f8");
  Remote r;
  // Na stałe: odrzucone (także polecenie z adresu bez minut), stan bez zmian.
  CHECK(!applyCommand(r, pin(f8), t0, s));
  CHECK(!applyCommand(r, pinFor(f8, 0), t0, s));
  CHECK(r.choice == -1 && r.timedChoice == -1);
  // Na czas 15 min, 1 h i 3 h: przyjęte, ekran F8.
  const int times[3] = {15, 60, 180};
  for (const int minutes : times) {
    Remote t;
    CHECK(applyCommand(t, pinFor(f8, minutes), t0, s));
    const Shown shown = resolve(t, t0 + 1000, s);
    CHECK(shown.pinned && shown.timed && shown.screen == Screen::kWarsaw && shown.endMs == t0 + minutes * kMinuteMs);
    CHECK(t.choice == -1);
  }
  // Próby F8 wyłączone w ustawieniach: odrzucone nawet na czas.
  Settings off = s;
  off.f8Enabled = false;
  Remote disabled;
  CHECK(!applyCommand(disabled, pinFor(f8, 15), t0, off));
  // F8 nigdy nie trafia do zapisu, a odczyt zapisu z identyfikatorem F8 daje brak wyboru.
  CHECK(pinnedChoiceText(f8).empty() && pinnedChoiceFromText("1:inne.f8") == -1);
  // Wyłączenie F8 w trakcie wyboru na czas: wybór cofnięty bez śladu (wybór na stałe nietknięty).
  Remote live;
  CHECK(applyCommand(live, pin(entry("swiat.mapa")), t0, s));
  CHECK(applyCommand(live, pinFor(f8, 60), t0 + 10, s));
  CHECK(!validateChoice(live, s, boards(4)) && live.timedChoice == f8);
  CHECK(!validateChoice(live, off, boards(4)));  // nic do zapisu w pamięci nieulotnej
  CHECK(live.timedChoice == -1 && live.choice == entry("swiat.mapa") && live.choiceLost == 0);
  CHECK(!resolve(live, t0 + 20, off).timed && resolve(live, t0 + 20, off).screen == Screen::kMap);
  // Restart: tryb czasowy znika, wybór na stałe wraca z zapisu (Remote to tylko pamięć, ustawienia trzymają wybór na stałe).
  Remote before;
  CHECK(applyCommand(before, pin(entry("swiat.niebo")), t0, s));
  CHECK(applyCommand(before, pinFor(entry("inne.mandelbrot"), 180), t0 + 10, s));
  const std::string saved = pinnedChoiceText(before.choice);
  Settings loaded = s;
  const int index = pinnedChoiceFromText(saved);
  loaded.pinnedGroup = static_cast<int>(choiceEntry(index).group);
  loaded.pinnedView = choiceEntry(index).view;
  Remote after;
  restoreChoice(after, sanitized(loaded));
  CHECK(after.choice == entry("swiat.niebo") && after.timedChoice == -1 && after.timedUntilMs == 0);
  const Shown shown = resolve(after, t0 + 20, s);
  CHECK(shown.pinned && !shown.timed && shown.screen == Screen::kSky);
}

TEST(wybor_swiateczny_f5_do_wyboru_caly_rok_a_plan_tylko_od_1_12_do_6_01) {
  const Settings s = withF8();
  const int64_t july = fromWarsaw(2027, 7, 10, 12, 0);
  Remote r;
  CHECK(applyCommand(r, pin(entry("swiat.swieta")), july, s));
  CHECK(resolve(r, july + 1000, s).screen == Screen::kXmas);  // wybrany ręcznie w lipcu: pokazany
  // Plan doby (bez wyboru): w dziennym okienku Xmas tylko w sezonie, poza nim mapa. Logika planu bez zmian.
  const int days[6][3] = {{2026, 11, 30}, {2026, 12, 1}, {2026, 12, 24}, {2027, 1, 6}, {2027, 1, 7}, {2027, 7, 10}};
  const bool xmas[6] = {false, true, true, true, false, false};
  for (int i = 0; i < 6; ++i) {
    bool seenXmas = false, seenMap = false;
    static Segment seg[400];  // doba ma kilkadziesiąt odcinków (nocne cykle)
    const int count = daySegments(days[i][0], days[i][1], days[i][2], s.schedule, seg, 400);
    CHECK(count < 400);
    for (int k = 0; k < count; ++k) {
      seenXmas = seenXmas || seg[k].screen == Screen::kXmas;
      seenMap = seenMap || seg[k].screen == Screen::kMap;
    }
    CHECK(seenXmas == xmas[i]);
    if (!xmas[i]) CHECK(seenMap);  // poza sezonem dzienne okienko to mapa (w sezonie mapa też wraca w dalszych częściach doby)
  }
}

TEST(wybor_rozmiar_najwiekszego_stanu_miesci_sie_w_buforze_z_zapasem_1_kb) {
  // Wszystkie listy i napisy na najdłuższych wartościach, jakie tablica może wpisać, wszystkie liczby na dużych wartościach.
  fw::PilotStatus st;
  st.version = "abcdef1";
  st.slot = "app0";
  st.resetReason = "przerwanie nadzoru petli";
  st.panelMode = std::string(120, 'p');
  st.fetchTrace = std::string(260, 'f');
  st.fetchFailure = std::string(160, 'e');
  st.tlsAllocStats = std::string(100, 't');
  st.ip = "192.168.100.200";
  for (int i = 0; i < kChoiceEntries; ++i) st.choiceState[i] = 4;
  st.timedChoice = kChoiceEntries - 1;
  st.timedChoiceUntilMs = 9999999999999LL;
  st.choiceLost = 4;
  st.choiceLostEntry = kChoiceEntries - 1;
  st.nowMs = st.dataGeneratedMs = st.lastFetchMs = st.manualUntilMs = st.blankUntilMs = st.pinUntilMs = 9999999999999LL;
  st.tickerUntilMs = st.showUntilMs = st.cinemaUntilMs = st.sliderUntilMs = st.unlockUntilMs = 9999999999999LL;
  st.viewTimeMs = st.timeUntilMs = st.fetchErrorMs = st.planesMs = st.planesErrorMs = 9999999999999LL;
  st.brightness = st.requestedBrightness = 100.0;
  st.ampsAt100 = st.idleAmps = st.avgAmps = st.nowAmps = 9.999;
  st.avgSeconds = st.uptimeS = 99999999999LL;
  st.freeHeap = st.minFreeInternal = st.largestInternal = 4000000000u;
  st.wifiDisconnects = st.serverRestarts = st.serverProbeFails = st.serverRequests = st.mdnsRestarts = 4000000000u;
  st.wifiRssi = -100;
  st.wifiDownS = st.wifiLongestDownS = st.wifiLastDisconnectAgoS = 99999999999LL;
  st.frameMs = 99999;
  st.stallCount = 4000000000u;
  st.planOwn = true;  // plan doby: dwa małe pola w stanie (reszta w osobnym GET /api/plan)
  st.planVersion = 4000000000u;
  st.drawSession = true;  // rysowanie: cztery male pola
  st.drawSaved = 16;
  st.drawPinned = 16;
  st.drawUndo = 50;
  for (int i = 0; i < 12; ++i) {
    fw::ScreenTiming t;
    t.screen = i;
    t.frames = t.avgUs = t.maxUs = t.showAvgUs = 4000000000u;
    st.screenTimings.push_back(t);
  }
  for (int i = 0; i < 8; ++i) {
    fw::QuarantineEntry q;
    q.name = "STOPA TR 10 LAT";
    q.value = -99999.99;
    q.hasValue = true;
    q.sinceMs = 9999999999999LL;
    st.quarantine.push_back(q);
  }
  for (int i = 0; i < 8; ++i) st.seriesNotes.push_back(SeriesNote{"STOXX600 NAJDLUZSZA", "ZAMROZONA", "2026-12-01"});
  // Liczby wierszy z kodu tablicy: dziennik awarii 10 x 240 znaków (kCrashLogEntryMax), etapy pamięci 16, historia pamięci 18,
  // stosy 7, zacięcia 5 x 219 (bufor 220), pobrania 5 x 199 (bufor 200), pamięć pilota 6 wierszy i wiersz bufora odpowiedzi.
  // Długości wierszy pamięci i stosów to największe, jakie dają ich formaty (pięć liczb o największej szerokości, nazwa etapu). Listy z danych (zamrożone serie spółek, pozycje kalendarza bez daty, decyzje bez WYN) są zwykle
  // puste; w teście mają po kilka pozycji, a ich skrajny przypadek jest liczony niżej osobno (bez sprawdzenia, tylko do raportu).
  const auto fill = [](fw::LineList& list, int count, size_t length, char c) {
    for (int i = 0; i < count; ++i) list.push_back(std::string(length, c));
  };
  fill(st.crashLog, 10, 240, 'c');
  fill(st.memStages, 16, 85, 'p');
  fill(st.memHistory, 18, 80, 'm');
  fill(st.taskStacks, 7, 60, 'k');
  fill(st.pilotMemory, 7, 170, 'i');
  fill(st.stalls, 5, 219, 's');
  fill(st.fetchHistory, 5, 199, 'f');
  fill(st.spolkiDiag, 8, 55, 'd');
  fill(st.calendarUndated, 10, 30, 'u');
  fill(st.calendarLate, 5, 80, 'w');
  const std::string json = fw::statusJson(st);
  std::printf("  najwiekszy mozliwy stan: %zu B z %zu B bufora (zapas %zu B)\n", json.size(),
              static_cast<size_t>(fw::kStatusJsonCapacity), static_cast<size_t>(fw::kStatusJsonCapacity) - json.size());
  CHECK(json.size() + 1024 <= fw::kStatusJsonCapacity);
  CHECK(json.size() + 2048 <= fw::kStatusJsonCapacity);  // C11: zapas co najmniej 2 KB wobec 20 KB
  {
    // C5: najdłuższy napis i trzy najdłuższe odliczania. Stan wyżej ma zegar w dalekiej przyszłości (odliczania są wtedy
    // po terminie i znikają), więc pola liczymy osobno z dzisiejszą datą i dodajemy do największego stanu.
    CustomContent content;
    for (int i = 0; i < kCustomTextMax; ++i) content.text.text[i] = 'W';
    content.text.color = 3;
    const int64_t today = fromWarsaw(2026, 12, 7, 12, 0);
    for (int k = 0; k < kCountdownSlots; ++k) {
      for (int i = 0; i < kCountdownNameMax; ++i) content.countdowns[k].name[i] = 'W';
      content.countdowns[k].day = warsawDay(today) + kCountdownMaxDays;
      content.countdowns[k].color = 3;
    }
    std::string fields;
    fw::appendContentStatus(fields, content, 9999999999999LL, today);
    std::printf("  pola napisu i odliczan w /api/stan: najwyzej %zu B; najwiekszy stan z nimi %zu B (zapas %zu B)\n", fields.size(),
                json.size() + fields.size(), static_cast<size_t>(fw::kStatusJsonCapacity) - json.size() - fields.size());
    CHECK(fields.size() < 360);
    CHECK(json.size() + fields.size() + 2048 <= fw::kStatusJsonCapacity);
    // C6: wszystkie 20 pozycji z oboma progami wywołanymi naraz (więcej, niż da prawdziwy rynek).
    fw::AlarmStatus alarms;
    alarms.configured = alarms.paused = kAlarmItems;
    alarms.count = kAlarmItems * 2;
    for (int i = 0; i < kAlarmItems * 2; ++i) alarms.item[i] = {static_cast<uint8_t>(i / 2), i % 2 == 0, true, 1439};
    std::string more;
    fw::appendAlarmStatus(more, alarms);
    const size_t empty = std::string(",\"alarmN\":0,\"alarmW\":0,\"alarmy\":[]").size();  // pusta lista jest już w json
    const size_t total = json.size() + fields.size() + more.size() - empty;
    std::printf("  pola alarmow w /api/stan: najwyzej %zu B; najwiekszy stan z napisem i alarmami %zu B (zapas %zu B)\n",
                more.size(), total, static_cast<size_t>(fw::kStatusJsonCapacity) - total);
    CHECK(total + 2048 <= fw::kStatusJsonCapacity);
  }
  {
    const size_t fragment = std::string(",\"rysS\":1,\"rysN\":16,\"rysP\":16,\"rysK\":50").size();  // nowe pola rysowania w najgorszym razie
    std::printf("  pola rysowania w /api/stan: %zu B (4 pola)\n", fragment);
    CHECK(fragment < 80 && json.find("\"rysS\":1,\"rysN\":16,\"rysP\":16,\"rysK\":50") != std::string::npos);
  }
  // Skrajność poza testem zapasu: wszystkie listy z danych pełne (27 + 20 + 10 pozycji). Bufor 20 KB musi
  // to zmieścić bez realokacji (z zapasem 1 KB).
  fill(st.spolkiDiag, 19, 55, 'd');
  fill(st.calendarUndated, 10, 30, 'u');
  fill(st.calendarLate, 5, 80, 'w');
  const size_t extreme = fw::statusJson(st).size();
  std::printf("  skrajnosc (listy z danych pelne): %zu B z %zu B bufora\n", extreme, static_cast<size_t>(fw::kStatusJsonCapacity));
  CHECK(extreme + 1024 <= fw::kStatusJsonCapacity);  // bez realokacji nawet przy pelnych listach z danych
  // Tabela stanu przycisków to zwięzła tablica liczb, nie obiekty: 2 bajty na wiersz.
  const size_t at = json.find("\"wyborDost\":[");
  CHECK(at != std::string::npos);
  const size_t close = json.find(']', at);
  CHECK(close - at <= 13 + 2 * static_cast<size_t>(kChoiceEntries));
}
