// Ekran KALENDARZ: czytanie kalendarz.json, czas i strefy, odliczenie, strony, etykiety, kody giełd i wzorce golden
// z makiety (tools/podglad/makieta_kalendarz.js, tools/golden/kalendarz.py), docs/15_kalendarz_makiety.md.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "calendar_data.h"
#include "civil_time.h"
#include "framebuffer.h"
#include "remote.h"
#include "render.h"
#include "screen_choice.h"
#include "screens/calendar_screen.h"
#include "testing.h"

using namespace tablica;

namespace {

std::string readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Zdarzenia z godziną UTC (NFP 8:30 w Nowym Jorku w tygodniach, gdy USA mają czas letni, a Europa jeszcze zimowy: 12:30Z).
const char* const kSmall =
    "{\"wersja\":1,\"wygenerowano_utc\":\"2026-12-05T10:00:00Z\",\"mock\":true,\"zdarzenia\":["
    "{\"id\":\"a\",\"kraj\":\"US\",\"etykieta\":\"NFP\",\"tydzien\":\"NFP\",\"miesiac\":\"NFP\",\"waznosc\":3,\"rodzaj\":\"dane\","
    "\"dzien\":\"2026-03-13\",\"utc\":\"2026-03-13T12:30:00Z\",\"godzina_status\":\"potwierdzona\",\"pop\":\"+100K\",\"wyn\":\"+60K\"},"
    "{\"id\":\"b\",\"kraj\":\"US\",\"etykieta\":\"NFP\",\"tydzien\":\"NFP\",\"miesiac\":\"NFP\",\"waznosc\":3,\"rodzaj\":\"dane\","
    "\"dzien\":\"2026-12-04\",\"utc\":\"2026-12-04T13:30:00Z\",\"godzina_status\":\"potwierdzona\"},"
    "{\"id\":\"c\",\"kraj\":\"JP\",\"etykieta\":\"BOJ\",\"tydzien\":\"BOJ\",\"miesiac\":\"BOJ\",\"waznosc\":3,\"rodzaj\":\"bank\","
    "\"dzien\":\"2026-12-18\",\"godzina_status\":\"brak\",\"godzina_tekst\":\"DZIEN\"},"
    "{\"id\":\"d\",\"kraj\":\"PL\",\"etykieta\":\"CPI FLASH\",\"tydzien\":\"CPI\",\"miesiac\":\"CPI\",\"waznosc\":3,\"rodzaj\":\"dane\","
    "\"dzien\":\"2026-12-30\",\"utc\":\"2026-12-30T08:30:00Z\",\"godzina_status\":\"potwierdzona\",\"gwiazdka\":1}],"
    "\"sesje\":[{\"dzien\":\"2026-12-24\",\"gielda\":\"NYSE\",\"stan\":\"skrocona\",\"zamkniecie_utc\":\"2026-12-24T18:00:00Z\"},"
    "{\"dzien\":\"2026-12-24\",\"gielda\":\"GPW\",\"stan\":\"zamknieta\"},{\"dzien\":\"2026-12-25\",\"gielda\":\"NYSE\",\"stan\":\"zamknieta\"}],"
    "\"bez_daty\":[[\"PL\",\"PKB\"],[\"EZ\",\"BEZROBOCIE\"]]}";

int32_t dayOf(int y, int m, int d) { return static_cast<int32_t>(daysFromCivil(y, m, d)); }

bool hasColor(const FrameBuffer& f, int x0, int y0, int x1, int y1, Rgb c) {
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      if (f.get(x, y) == c) return true;
    }
  }
  return false;
}

bool sameFrames(const FrameBuffer& a, const FrameBuffer& b) {
  for (int i = 0; i < kWidth * kHeight; ++i) {
    if (!(a.data()[i] == b.data()[i])) return false;
  }
  return true;
}

}  // namespace

TEST(kalendarz_czyta_zdarzenia_sesje_i_pozycje_bez_daty) {
  CalendarData cal;
  CHECK(parseCalendar(kSmall, cal) == ParseStatus::kOk);
  CHECK(cal.mock && cal.generatedMs == utcMsFromCivil(2026, 12, 5, 10, 0));
  CHECK(cal.events.size() == 7);  // 4 zdarzenia i 3 sesje
  CHECK(cal.undated.size() == 2 && cal.undated[0] == "PL PKB" && cal.undated[1] == "EZ BEZROBOCIE");
  const CalEvent& nfp = cal.events[1];
  CHECK(std::string(nfp.label) == "NFP" && nfp.importance == 3 && nfp.day == dayOf(2026, 12, 4) && !nfp.bank);
  CHECK(nfp.hourStatus == 2 && std::string(nfp.pop).empty());
  const CalEvent& boj = cal.events[2];
  CHECK(boj.bank && boj.minute == -1 && boj.utcMs == kNoTime && std::string(boj.timeText) == "DZIEN");
  CHECK(cal.events[3].star);
  // Zły plik: poprzednie dane zostają.
  CalendarData keep = cal;
  CHECK(parseCalendar("{\"wersja\":2,\"zdarzenia\":[]}", keep) == ParseStatus::kNotData && keep.events.size() == 7);
  CHECK(parseCalendar("{\"wersja\":1,\"zdarzenia\":[", keep) == ParseStatus::kBadJson && keep.events.size() == 7);
  CHECK(parseCalendar("{\"wersja\":1,\"zdarzenia\":[{\"kraj\":\"US\",\"etykieta\":\"X\"}]}", keep) == ParseStatus::kOk &&
        keep.events.empty());  // pozycja bez dnia jest pomijana
}

TEST(kalendarz_etykiety_i_kody_gield) {
  CalendarData cal;
  CHECK(parseCalendar(kSmall, cal) == ParseStatus::kOk);
  const CalEvent& nyseShort = cal.events[4];
  CHECK(nyseShort.session && !nyseShort.closed && std::string(nyseShort.label) == "NYSE 1/2" && std::string(nyseShort.week) == "NYSE");
  CHECK(std::string(nyseShort.month) == "1/2" && nyseShort.minute == 19 * 60 && std::string(nyseShort.country) == "US");
  const CalEvent& gpw = cal.events[5];
  CHECK(gpw.closed && std::string(gpw.label) == "GPW ZAM" && std::string(gpw.month) == "GPW" && std::string(gpw.country) == "PL");
  CHECK(gpw.minute == -1);
  const CalEvent& nyseClosed = cal.events[6];
  CHECK(nyseClosed.closed && std::string(nyseClosed.label) == "NYSE ZAM" && std::string(nyseClosed.month) == "NYS");
  // Kolejność w dniu: sesja z godziną przed sesją bez godziny, ważność malejąco przy braku godziny.
  const std::vector<const CalEvent*> day = calendarDay(cal, dayOf(2026, 12, 24));
  CHECK(day.size() == 2 && day[0]->session && !day[0]->closed && day[1]->closed);
}

TEST(kalendarz_strefy_i_czas_letni_roznica_5_h) {
  CalendarData cal;
  CHECK(parseCalendar(kSmall, cal) == ParseStatus::kOk);
  // 13.03.2026: USA po przejściu na czas letni (8.03), Europa jeszcze zimowa (29.03): 8:30 w Nowym Jorku to 13:30 w Warszawie.
  CHECK(cal.events[0].minute == 13 * 60 + 30 && cal.events[0].day == dayOf(2026, 3, 13));
  // 4.12.2026: obie strefy zimowe, 8:30 w Nowym Jorku to 14:30 w Warszawie (6 h).
  CHECK(cal.events[1].minute == 14 * 60 + 30);
  // Warszawa latem: 08:30Z to 10:30 (30.12 jest zimą: 09:30), a 12:30Z w kwietniu to 14:30.
  CHECK(cal.events[3].minute == 9 * 60 + 30);
  CalendarData summer;
  CHECK(parseCalendar("{\"wersja\":1,\"zdarzenia\":[{\"kraj\":\"US\",\"etykieta\":\"NFP\",\"dzien\":\"2026-04-03\","
                      "\"utc\":\"2026-04-03T12:30:00Z\"}]}", summer) == ParseStatus::kOk);
  CHECK(summer.events[0].minute == 14 * 60 + 30);  // USA i Europa letnie: 6 h
}

TEST(kalendarz_odliczenie_do_zdarzenia_waznosci_3) {
  CalendarData cal;
  CHECK(parseCalendar(kSmall, cal) == ParseStatus::kOk);
  int64_t left = 0;
  // 4.12 o 14:11 Warszawa (13:11Z): zostało 19 minut do NFP.
  const CalEvent* e = calendarNextImportant(cal, fromWarsaw(2026, 12, 4, 14, 11) + 30000, &left);
  CHECK(e != nullptr && e->day == dayOf(2026, 12, 4) && left == 19);
  // W minucie publikacji odliczenia nie ma (następne zdarzenie ważności 3 z godziną bez gwiazdki: brak).
  CHECK(calendarNextImportant(cal, fromWarsaw(2026, 12, 4, 14, 30), &left) == nullptr);
  // Bez godziny (BOJ) i z gwiazdką (CPI FLASH) nie liczą się.
  CHECK(calendarNextImportant(cal, fromWarsaw(2026, 12, 5, 9, 0), &left) == nullptr);
}

TEST(kalendarz_golden_zgodny_z_makieta_co_do_diody) {
  const std::string dir = "tests/golden/kalendarz/";
  CalendarData cal;
  CHECK(parseCalendar(readFile(dir + "zdarzenia.json"), cal) == ParseStatus::kOk);
  CHECK(cal.events.size() == 21 + 5);  // 21 zdarzeń z makiety (bez sześciu pozycji YAML, których makieta nie pokazuje) i 5 dni giełd
  std::ifstream list(dir + "przypadki.tsv", std::ios::binary);
  CHECK(list.good());
  static FrameBuffer frame;
  std::string line;
  int compared = 0, identical = 0;
  while (std::getline(list, line)) {
    std::istringstream s(line);
    std::string name;
    int view = 0, y = 0, mo = 0, d = 0, h = 0, mi = 0, sec = 0;
    long long screenMs = 0;
    s >> name >> view >> y >> mo >> d >> h >> mi >> sec >> screenMs;
    BoardData data;
    data.calendar = &cal;
    Settings settings;
    settings.calendarView = view;
    const int64_t now = fromWarsaw(y, mo, d, h, mi) + sec * 1000;
    renderScreen(frame, Screen::kCalendar, now, screenMs, data, settings);
    const std::string expected = readFile(testing::vectorsDir() + "/kalendarz/" + name + ".rgb");
    if (!testing::check(expected.size() == static_cast<std::size_t>(kWidth * kHeight * 3), name.c_str(), __FILE__, __LINE__)) continue;
    if (FILE* out = std::fopen((testing::outputDir() + "/ekran_" + name + ".ppm").c_str(), "wb")) {
      std::fprintf(out, "P6\n128 64\n255\n");
      std::fwrite(frame.data(), 1, 128 * 64 * 3, out);
      std::fclose(out);
    }
    ++compared;
    const auto* got = reinterpret_cast<const unsigned char*>(frame.data());
    int different = 0, minX = kWidth, maxX = -1, minY = kHeight, maxY = -1;
    for (int i = 0; i < kWidth * kHeight; ++i) {
      bool diff = false;
      for (int c = 0; c < 3; ++c) diff = diff || got[i * 3 + c] != static_cast<unsigned char>(expected[static_cast<std::size_t>(i * 3 + c)]);
      if (!diff) continue;
      ++different;
      const int x = i % kWidth, yy = i / kWidth;
      minX = x < minX ? x : minX, maxX = x > maxX ? x : maxX, minY = yy < minY ? yy : minY, maxY = yy > maxY ? yy : maxY;
    }
    if (different == 0) {
      ++identical;
      continue;
    }
    std::printf("  %s: rozne diody: %d, obszar x %d-%d, y %d-%d\n", name.c_str(), different, minX, maxX, minY, maxY);
    testing::check(false, name.c_str(), __FILE__, __LINE__);
  }
  std::printf("      kalendarz: %d ekranow porownanych, identycznych co do diody: %d\n", compared, identical);
  CHECK(compared == 14 && identical == 14);
}

TEST(kalendarz_strony_licznik_i_miganie) {
  CalendarData cal;
  CHECK(parseCalendar(readFile("tests/golden/kalendarz/zdarzenia.json"), cal) == ParseStatus::kOk);
  BoardData data;
  data.calendar = &cal;
  Settings settings;
  FrameBuffer p0, p1, p2, a, b;
  const int64_t now = fromWarsaw(2026, 12, 17, 12, 41) + 15000;
  renderScreen(p0, Screen::kCalendar, now, 0, data, settings);
  renderScreen(p1, Screen::kCalendar, now, kCalendarPageMs, data, settings);
  renderScreen(p2, Screen::kCalendar, now, 2 * kCalendarPageMs, data, settings);
  // 17.12: 3 zdarzenia dziś i 4 jutro = 7, czyli 2 strony po 4: po drugiej znów pierwsza.
  CHECK(!sameFrames(p0, p1) && sameFrames(p0, p2));
  // Miganie w minucie publikacji: sekunda parzysta ma tło wiersza, nieparzysta nie.
  const int64_t pub = fromWarsaw(2026, 12, 10, 14, 30);
  renderScreen(a, Screen::kCalendar, pub + 10000, 0, data, settings);
  renderScreen(b, Screen::kCalendar, pub + 11000, 0, data, settings);
  CHECK(a.get(60, 17) == rgb(0x12324f) && !(b.get(60, 17) == rgb(0x12324f)));
  // Poza minutą publikacji wiersz nie miga.
  renderScreen(a, Screen::kCalendar, pub + 10000 + 60000, 0, data, settings);
  CHECK(!(a.get(60, 17) == rgb(0x12324f)));
}

TEST(kalendarz_przeszlosc_wygaszona_i_weekend_pokazuje_nastepny_tydzien) {
  CalendarData cal;
  CHECK(parseCalendar(readFile("tests/golden/kalendarz/zdarzenia.json"), cal) == ParseStatus::kOk);
  BoardData data;
  data.calendar = &cal;
  Settings settings;
  settings.calendarView = 1;
  FrameBuffer frame;
  // Środa 9.12: poniedziałkowa kolumna (7.12) ma datę ciemnym bezem, środowa (dzisiejsza) ma niebieską kreskę pod nagłówkiem.
  renderScreen(frame, Screen::kCalendar, fromWarsaw(2026, 12, 9, 12, 0), 0, data, settings);
  CHECK(hasColor(frame, 0, 14, 25, 18, rgb(0x6e6250)) && !hasColor(frame, 0, 14, 25, 18, color::kBeige));
  CHECK(hasColor(frame, 52, 14, 76, 18, color::kBeige));
  CHECK(frame.get(53, 20) == color::kBlue && !(frame.get(1, 20) == color::kBlue));
  // Sobota 12.12: pokazany tydzień 14-18.12, żadna kolumna nie jest dzisiejsza ani miniona.
  renderScreen(frame, Screen::kCalendar, fromWarsaw(2026, 12, 12, 12, 0), 0, data, settings);
  for (int x : {1, 27, 53, 78, 104}) CHECK(!(frame.get(x, 20) == color::kBlue));
  FrameBuffer monday;
  renderScreen(monday, Screen::kCalendar, fromWarsaw(2026, 12, 14, 12, 0), 0, data, settings);
  // Poniedziałek 14.12 ma te same zdarzenia w kolumnach (poniżej nagłówka dnia, bez kreski dzisiaj): porównanie obszaru y 22-57.
  bool same = true;
  for (int y = 22; y < 58; ++y) {
    for (int x = 0; x < 128; ++x) same = same && frame.get(x, y) == monday.get(x, y);
  }
  CHECK(same);
}

TEST(kalendarz_widok_z_wyboru_ekranu_i_dostepnosc) {
  CHECK(choiceStatus(choiceIndexFromId("kalendarz.tydzien"), Settings(), ChoiceAvailability()) == ChoiceStatus::kNoData);
  ChoiceAvailability avail;
  avail.calendarEvents = 5;
  for (const char* id : {"kalendarz.dzien", "kalendarz.tydzien", "kalendarz.miesiac"}) {
    const int index = choiceIndexFromId(id);
    CHECK(index >= 0 && choiceEntry(index).screen == Screen::kCalendar && choiceEntry(index).programmed);
    CHECK(choiceStatus(index, Settings(), avail) == ChoiceStatus::kAvailable);
  }
  avail.calendarEvents = kBoardsUnknown;
  CHECK(choiceStatus(choiceIndexFromId("kalendarz.dzien"), Settings(), avail) == ChoiceStatus::kWaiting);
  // Wybór w pilocie ustawia widok.
  Remote remote;
  avail.calendarEvents = 3;
  const int64_t now = fromWarsaw(2026, 12, 9, 12, 0);
  CHECK(applyCommand(remote, Command{CommandKind::kPinScreen, choiceIndexFromId("kalendarz.miesiac"), 0}, now, Settings(), avail));
  const Shown shown = resolve(remote, now, Settings(), AutoLight(), avail);
  CHECK(shown.screen == Screen::kCalendar && shown.pinned);
  CHECK(withRemote(Settings(), remote).calendarView == 2);
}

TEST(kalendarz_mock_ma_32_wpisy_i_8_pozycji_bez_daty) {
  const std::string text = readFile("mock/kalendarz.json");
  if (text.empty()) return;  // plik podglądu jest opcjonalny
  CalendarData cal;
  CHECK(parseCalendar(text, cal) == ParseStatus::kOk);
  CHECK(cal.mock && cal.events.size() == 32 && cal.undated.size() == 8);
  BoardData data;
  data.calendar = &cal;
  Settings settings;
  static FrameBuffer frame;
  for (int view = 0; view < 3; ++view) {
    settings.calendarView = view;
    renderScreen(frame, Screen::kCalendar, fromWarsaw(2026, 12, 9, 13, 22) + 40000, 0, data, settings);
  }
  BoardData empty;
  renderScreen(frame, Screen::kCalendar, fromWarsaw(2026, 12, 9, 13, 22), 0, empty, settings);  // bez danych: komunikat, nie awaria
}

namespace {

// Decyzje banków: FOMC 9.12 14:00 ET (19:00Z), EBC 17.12 z WYN, BoJ i RPP bez godziny, bank o ważności 1, NBP KONF z polem bez_zrodla.
const char* const kBanks =
    "{\"wersja\":1,\"zdarzenia\":["
    "{\"id\":\"f\",\"kraj\":\"US\",\"etykieta\":\"FOMC\",\"waznosc\":3,\"rodzaj\":\"bank\",\"dzien\":\"2026-12-09\","
    "\"utc\":\"2026-12-09T19:00:00Z\",\"godzina_status\":\"zwyczajowa\",\"pop\":\"3.75\"},"
    "{\"id\":\"e\",\"kraj\":\"EZ\",\"etykieta\":\"EBC\",\"waznosc\":3,\"rodzaj\":\"bank\",\"dzien\":\"2026-12-17\","
    "\"utc\":\"2026-12-17T13:15:00Z\",\"godzina_status\":\"zwyczajowa\",\"pop\":\"2.00\",\"wyn\":\"2.00\"},"
    "{\"id\":\"j\",\"kraj\":\"JP\",\"etykieta\":\"BOJ\",\"waznosc\":3,\"rodzaj\":\"bank\",\"dzien\":\"2026-12-18\",\"godzina_status\":\"brak\"},"
    "{\"id\":\"r\",\"kraj\":\"PL\",\"etykieta\":\"RPP\",\"waznosc\":3,\"rodzaj\":\"bank\",\"dzien\":\"2026-12-02\",\"godzina_status\":\"brak\"},"
    "{\"id\":\"w\",\"kraj\":\"GB\",\"etykieta\":\"BANK1\",\"waznosc\":1,\"rodzaj\":\"bank\",\"dzien\":\"2026-12-09\","
    "\"utc\":\"2026-12-09T19:00:00Z\",\"godzina_status\":\"zwyczajowa\"},"
    "{\"id\":\"n\",\"kraj\":\"PL\",\"etykieta\":\"NBP KONF\",\"waznosc\":3,\"rodzaj\":\"bank\",\"dzien\":\"2026-12-09\","
    "\"utc\":\"2026-12-09T14:00:00Z\",\"godzina_status\":\"zwyczajowa\",\"bez_zrodla\":1}],\"sesje\":[],\"bez_daty\":[]}";

}  // namespace

TEST(kalendarz_diagnostyka_decyzji_bankow_ostrzega_po_30_minutach_bez_wyn) {
  CalendarData cal;
  CHECK(parseCalendar(kBanks, cal) == ParseStatus::kOk);
  const int64_t fomc = utcMsFromCivil(2026, 12, 9, 19, 0);
  // Przed terminem i dokładnie 30 minut po: brak ostrzeżenia.
  CHECK(calendarDiagnostics(cal, fomc - 5 * kMinuteMs).empty());
  CHECK(calendarDiagnostics(cal, fomc + 30 * kMinuteMs).empty());
  // 31 minut po terminie: jedna linia z bankiem, godziną decyzji w Warszawie (20:00) i minutami po terminie.
  const std::vector<std::string> late = calendarDiagnostics(cal, fomc + 31 * kMinuteMs);
  CHECK(late.size() == 1);
  CHECK(late[0] == "US FOMC: decyzja 20:00 (09.12), brak WYN 31 min po terminie");
  // Ostrzeżenie rośnie z czasem, dopóki WYN się nie pojawi.
  CHECK(calendarDiagnostics(cal, fomc + 3 * kDayMs + 5 * kMinuteMs)[0].find("brak WYN 4325 min") != std::string::npos);
  // Po 14 dniach znika (dokładnie 14 dni: już brak; bez 1 minuty: jeszcze jest).
  CHECK(calendarDiagnostics(cal, fomc + 14 * kDayMs - kMinuteMs).size() == 1);
  CHECK(calendarDiagnostics(cal, fomc + 14 * kDayMs).empty());
  // Czas nieznany: brak ostrzeżeń.
  CHECK(calendarDiagnostics(cal, -1).empty());
}

TEST(kalendarz_diagnostyka_pomija_decyzje_z_wyn_bez_godziny_i_bez_zrodla_wyn) {
  CalendarData cal;
  CHECK(parseCalendar(kBanks, cal) == ParseStatus::kOk);
  // 17.12 po terminie EBC (13:15Z): EBC ma WYN, BoJ i RPP nie mają godziny, bank o ważności 1 i NBP KONF (bez_zrodla) pomijane;
  // FOMC z 9.12 (minęło 8 dni) nadal bez WYN.
  const std::vector<std::string> late = calendarDiagnostics(cal, utcMsFromCivil(2026, 12, 17, 14, 0));
  CHECK(late.size() == 1);
  CHECK(late[0].find("US FOMC") == 0);
  // Po pojawieniu się WYN ostrzeżenie znika.
  for (CalEvent& e : cal.events) {
    if (std::string(e.label) == "FOMC") std::snprintf(e.actual, sizeof e.actual, "%s", "3.75");
  }
  CHECK(calendarDiagnostics(cal, utcMsFromCivil(2026, 12, 17, 14, 0)).empty());
}
