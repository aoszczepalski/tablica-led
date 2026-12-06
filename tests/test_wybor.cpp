// Wybór ekranów w pilocie (core/screen_choice, core/remote, strona pilota): przyciski grup i widoków, wybór stały
// do zmiany, trwałość po restarcie, nieaktywne przyciski, powrót do NOTOWAN.
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "civil_time.h"
#include "heat_data.h"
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
  CHECK(kChoiceEntries == 10 && kChoiceGroups == 4);
  // Grupy po kolei: NOTOWANIA 1, HEAT MAPY 4, OMOWIENIA 2, KALENDARZ 3 widoki, widoki numerowane od zera bez luk.
  const int expected[kChoiceGroups] = {1, 4, 2, 3};
  for (int g = 0; g < kChoiceGroups; ++g) {
    for (int v = 0; v < expected[g]; ++v) CHECK(choiceIndex(g, v) >= 0);
    CHECK(choiceIndex(g, expected[g]) == -1);
  }
  // Identyfikatory są niepowtarzalne i prowadzą z powrotem do tego samego wiersza.
  for (int i = 0; i < kChoiceEntries; ++i) {
    CHECK(choiceIndexFromId(choiceEntry(i).id) == i);
    CHECK(choiceIndex(static_cast<int>(choiceEntry(i).group), choiceEntry(i).view) == i);
  }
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
  // Wiersz: ['identyfikator', numer grupy, 'napis'].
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
  // Polecenie nieaktywnego przycisku jest odrzucone i niczego nie zmienia.
  const char* blocked[] = {"heat.sp500", "omowienia.mag7", "kalendarz.dzien", "kalendarz.tydzien", "kalendarz.miesiac"};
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
  for (int i = 1; i < kChoiceEntries; ++i) CHECK(pinnedChoiceFromText(pinnedChoiceText(i)) == i);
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
  CHECK(json.find("\"wyborDost\":[0,0,0,3,3,3,3,3,3,3]") != std::string::npos);
}
