// C5: własny napis i odliczania (docs/20_c5_napis_odliczanie.md): normalizacja, układ na ekranie, liczenie dni,
// polecenia i zapis, napis na pasku, dostępność w planie. Pamięć: tests/test_wytrzymalosc.cpp.
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "fonts/fonts_gen.h"
#include "framebuffer.h"
#include "napis_zapis.h"
#include "remote.h"
#include "render.h"
#include "screens/text_screen.h"
#include "testing.h"
#include "text.h"
#include "user_plan.h"

using namespace tablica;

namespace {

// Powyżej tego wiersza pasek nie sięga (iskry przy rekordzie na pasku lecą do ok. 10 wierszy w górę).
constexpr int kAboveStrip = 44;

std::string readFile(const char* path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string unescape(std::string_view in) {
  std::string out;
  for (size_t i = 0; i < in.size(); ++i) {
    if (in[i] == '\\' && i + 1 < in.size() && (in[i + 1] == 't' || in[i + 1] == 'n' || in[i + 1] == 'r')) {
      out += in[i + 1] == 't' ? '\t' : in[i + 1] == 'n' ? '\n' : '\r';
      ++i;
    } else {
      out += in[i];
    }
  }
  return out;
}

std::string normalized(std::string_view in, int limit = kCustomTextMax) {
  char out[64] = {};
  const NormalizeResult r = normalizeText(in, out, limit);
  return std::string(out, static_cast<size_t>(r.length));
}

bool sameRows(const FrameBuffer& a, const FrameBuffer& b, int from, int to) {
  for (int y = from; y < to; ++y)
    for (int x = 0; x < kWidth; ++x)
      if (!(a.get(x, y) == b.get(x, y))) return false;
  return true;
}

int lit(const FrameBuffer& f) {
  int n = 0;
  for (int i = 0; i < kWidth * kHeight; ++i) n += !(f.data()[i] == color::kBlack) ? 1 : 0;
  return n;
}

Countdown countdown(const char* name, int64_t ymd, bool strip = true, int tint = 0) {
  Countdown c;
  std::strncpy(c.name, name, sizeof c.name - 1);
  CHECK(dayFromYmd(ymd, c.day));
  c.strip = strip;
  c.color = static_cast<uint8_t>(tint);
  return c;
}

fw::ContentChange command(const char* query, int64_t now, CustomContent& content) {
  const char* error = "";
  const fw::ContentChange change = fw::applyContentCommand(query, now, content, error);
  CHECK((change == fw::ContentChange::kError) == (error[0] != '\0'));
  return change;
}

}  // namespace

TEST(napis_normalizacja_wspolne_wektory_ze_strona) {
  const std::string file = readFile("tests/vectors/napis_translit.tsv");
  int count = 0;
  size_t at = 0;
  while (at < file.size()) {
    size_t end = file.find('\n', at);
    if (end == std::string::npos) end = file.size();
    std::string_view line = std::string_view(file).substr(at, end - at);
    at = end + 1;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty()) continue;
    const size_t tab = line.find('\t');
    if (!CHECK(tab != std::string_view::npos)) continue;
    const std::string in = unescape(line.substr(0, tab));
    const std::string expected(line.substr(tab + 1));
    const std::string out = normalized(in);
    CHECK(out == expected);
    CHECK(normalized(out) == out);  // idempotentna
    CHECK(isNormalizedText(out, kCustomTextMax));
    ++count;
  }
  CHECK(count >= 30);
}

TEST(napis_normalizacja_bledne_utf8_i_limity) {
  CHECK(normalized("A\xC4") == "A");          // ucięty znak
  CHECK(normalized("\xFF\xFE" "B") == "B");   // bajty spoza UTF-8
  CHECK(normalized("\xE2\x80" "C") == "C");   // urwana sekwencja
  CHECK(normalized("abc", 0).empty());
  char out[8] = {};
  CHECK(normalizeText("abcdef", out, 3).truncated && std::string(out) == "ABC");
  CHECK(!normalizeText("abc   ", out, 3).truncated);
  CHECK(!isNormalizedText("abc", 40) && !isNormalizedText("A  B", 40) && !isNormalizedText(" A", 40));
  CHECK(!isNormalizedText("A\"B", 40) && !isNormalizedText("ABCD", 3));
  // Każdy dozwolony znak ma kształt w obu czcionkach (inaczej tablica pokazałaby dziurę).
  const std::string_view allowed = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!$%&'()+,-./:";
  for (size_t i = 0; i < allowed.size(); ++i) {
    static FrameBuffer big, small;
    big.clear();
    small.clear();
    drawText(big, 2, 2, allowed.substr(i, 1), kF5, color::kWhite);
    drawText(small, 2, 2, allowed.substr(i, 1), kF3, color::kWhite);
    CHECK(lit(big) > 0);
    CHECK(lit(small) > 0);
  }
}

TEST(napis_uklad_miesci_sie_na_ekranie) {
  const char* texts[] = {"A", "KOCHAM CIE", "WRACAM ZA 5 MINUT", "SUPERKALIFRADZILISTODEKSPIALIDOCIOUS",
                         "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "MMM MMM MMM MMM MMM MMM MMM MMM MMM MMMM",
                         "1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0"};
  for (const char* text : texts) {
    const std::string_view view(text);
    const TextLayout layout = layoutText(view);
    CHECK(layout.lines >= 1 && layout.lines <= (layout.scale == 2 ? 3 : 5));
    size_t shown = 0, letters = 0;
    for (const char c : view) letters += c != ' ' ? 1 : 0;
    for (int i = 0; i < layout.lines; ++i) {
      const std::string_view part = view.substr(static_cast<size_t>(layout.start[i]), static_cast<size_t>(layout.length[i]));
      CHECK(textWidth(part, kF5, layout.scale) <= 126);
      for (const char c : part) shown += c != ' ' ? 1 : 0;
    }
    CHECK(shown == letters);  // żaden znak nie ginie
  }
  CHECK(layoutText("KOCHAM CIE").scale == 2);
  CHECK(layoutText("WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW").scale == 1);
}

TEST(napis_odliczanie_dni_przez_miesiace_rok_i_zmiany_czasu) {
  const Countdown c = countdown("X", 20270101);
  int days = 0;
  CHECK(countdownActive(c, fromWarsaw(2026, 11, 30, 12, 0), days) && days == 32);
  CHECK(countdownActive(c, fromWarsaw(2026, 12, 31, 23, 59), days) && days == 1);
  CHECK(countdownActive(c, fromWarsaw(2027, 1, 1, 0, 0), days) && days == 0);
  CHECK(countdownActive(c, fromWarsaw(2027, 1, 1, 23, 59), days) && days == 0);
  CHECK(!countdownActive(c, fromWarsaw(2027, 1, 2, 0, 0), days));  // dzień po dacie znika
  // Zmiana czasu 29.03.2026 i 25.10.2026 nie gubi ani nie dubluje dnia.
  const Countdown spring = countdown("X", 20260401);
  CHECK(countdownActive(spring, fromWarsaw(2026, 3, 28, 23, 59), days) && days == 4);
  CHECK(countdownActive(spring, fromWarsaw(2026, 3, 29, 0, 0), days) && days == 3);
  CHECK(countdownActive(spring, fromWarsaw(2026, 3, 29, 23, 59), days) && days == 3);
  CHECK(countdownActive(spring, fromWarsaw(2026, 3, 30, 0, 0), days) && days == 2);
  const Countdown autumn = countdown("X", 20261101);
  CHECK(countdownActive(autumn, fromWarsaw(2026, 10, 24, 23, 59), days) && days == 8);
  CHECK(countdownActive(autumn, fromWarsaw(2026, 10, 25, 23, 59), days) && days == 7);
  CHECK(countdownActive(autumn, fromWarsaw(2026, 10, 26, 0, 0), days) && days == 6);
  CHECK(countdownActive(countdown("X", 20300101), fromWarsaw(2026, 12, 7, 12, 0), days) && days > 999);
  CHECK(!countdownActive(Countdown(), fromWarsaw(2026, 12, 7, 12, 0), days));
  int32_t day = 0;
  CHECK(!dayFromYmd(20270229, day) && !dayFromYmd(20270431, day) && !dayFromYmd(19991231, day) && !dayFromYmd(20271301, day));
  CHECK(dayFromYmd(20280229, day) && ymdFromDay(day) == 20280229);
}

TEST(napis_polecenia_poprawne_i_odrzucone) {
  const int64_t now = fromWarsaw(2026, 12, 7, 12, 0);
  CustomContent content;
  CHECK(command("c=jasniej", now, content) == fw::ContentChange::kNotMine);
  CHECK(command("x=1", now, content) == fw::ContentChange::kNotMine);
  CHECK(command("c=napis&kol=2&t=A%2BB%20%26%20C", now, content) == fw::ContentChange::kText);
  CHECK(std::string(content.text.text) == "A+B & C" && content.text.color == 2);
  CHECK(command("c=napis&t=A+B", now, content) == fw::ContentChange::kText);  // plus zostaje plusem
  CHECK(std::string(content.text.text) == "A+B");
  const CustomContent kept = content;
  const char* bad[] = {"c=napis", "c=napis&t=", "c=napis&t=abc", "c=napis&t=A%22B", "c=napis&t=A%00", "c=napis&t=A%2",
                       "c=napis&t=A%ZZ", "c=napis&t=A&kol=4", "c=napis&t=A&kol=-1", "c=napis&t=A&kol=x",
                       "c=napis&t=A&kol=999999999999999999999999999",
                       "c=napis&t=12345678901234567890123456789012345678901",
                       "c=odlicz&t=X&d=20261224", "c=odlicz&n=3&t=X&d=20261224", "c=odlicz&n=0&d=20261224",
                       "c=odlicz&n=0&t=X", "c=odlicz&n=0&t=X&d=20261206", "c=odlicz&n=0&t=X&d=20270230",
                       "c=odlicz&n=0&t=X&d=21000101", "c=odlicz&n=0&t=X&d=20261224&pasek=2",
                       "c=odlicz&n=0&t=ABCDEFGHIJKLMNOPQ&d=20261224", "c=odliczkasuj&n=-1"};
  for (const char* query : bad) {
    CHECK(command(query, now, content) == fw::ContentChange::kError);
    CHECK(std::memcmp(&content, &kept, sizeof content) == 0);
  }
  CHECK(command("c=odlicz&n=2&t=SWIETA&d=20261224&kol=3&pasek=0", now, content) == fw::ContentChange::kCountdowns);
  CHECK(std::string(content.countdowns[2].name) == "SWIETA" && content.countdowns[2].color == 3 && !content.countdowns[2].strip);
  CHECK(command("c=odlicz&n=0&t=DZIS%20TU&d=20261207", now, content) == fw::ContentChange::kCountdowns);
  CHECK(content.countdowns[0].strip);
  std::string json;
  fw::appendContentStatus(json, content, now + 1000, now);
  CHECK(json ==
        ",\"napis\":\"A+B\",\"napisKol\":0,\"napisPasek\":" + std::to_string(now + 1000) +
            ",\"odl\":[{\"n\":0,\"t\":\"DZIS TU\",\"d\":20261207,\"k\":0,\"p\":1,\"dni\":0},"
            "{\"n\":2,\"t\":\"SWIETA\",\"d\":20261224,\"k\":3,\"p\":0,\"dni\":17}]");
  CHECK(customPages(content, now) == 3);
  CHECK(customPages(content, fromWarsaw(2026, 12, 8, 0, 1)) == 2);
  CHECK(command("c=odliczkasuj&n=2", now, content) == fw::ContentChange::kCountdowns);
  CHECK(content.countdowns[2].name[0] == '\0');
  CHECK(command("c=napiskasuj", now, content) == fw::ContentChange::kText);
  CHECK(content.text.text[0] == '\0' && customPages(content, now) == 1);
}

TEST(napis_zapis_w_pamieci_nieulotnej_i_uszkodzenia) {
  CustomContent content;
  std::strcpy(content.text.text, "1234567890123456789012345678901234567890");
  content.text.color = 3;
  content.countdowns[0] = countdown("ABCDEFGHIJKLMNOP", 20261224, true, 1);
  content.countdowns[1] = countdown("B", 20270101, false, 2);
  content.countdowns[2] = countdown("ABCDEFGHIJKLMNOP", 20300101, true, 3);
  uint8_t text[fw::kTextBlobMax] = {};
  uint8_t list[fw::kCountdownBlobMax] = {};
  const size_t textSize = fw::encodeTextBlob(content.text, text, sizeof text);
  const size_t listSize = fw::encodeCountdownBlob(content, list, sizeof list);
  CHECK(textSize == 45);
  CHECK(listSize > 4 && listSize <= fw::kCountdownBlobMax);
  CustomContent back;
  CHECK(fw::decodeTextBlob(text, textSize, back.text));
  CHECK(fw::decodeCountdownBlob(list, listSize, back));
  CHECK(std::memcmp(back.text.text, content.text.text, sizeof back.text.text) == 0 && back.text.color == 3);
  for (int i = 0; i < kCountdownSlots; ++i) {
    CHECK(std::strcmp(back.countdowns[i].name, content.countdowns[i].name) == 0);
    CHECK(back.countdowns[i].day == content.countdowns[i].day && back.countdowns[i].strip == content.countdowns[i].strip &&
          back.countdowns[i].color == content.countdowns[i].color);
  }
  // Każdy przekłamany bajt i każde skrócenie są odrzucone, a cel zostaje bez zmian.
  for (size_t i = 0; i < textSize; ++i) {
    text[i] ^= 0x41;
    CustomText target;
    CHECK(!fw::decodeTextBlob(text, textSize, target) && target.text[0] == '\0');
    text[i] ^= 0x41;
    CHECK(!fw::decodeTextBlob(text, i, target));
  }
  for (size_t i = 0; i < listSize; ++i) {
    list[i] ^= 0x41;
    CustomContent target;
    CHECK(!fw::decodeCountdownBlob(list, listSize, target) && target.countdowns[0].name[0] == '\0');
    list[i] ^= 0x41;
    CHECK(!fw::decodeCountdownBlob(list, i, target));
  }
  CHECK(fw::encodeTextBlob(CustomText(), text, sizeof text) == 0);
  CHECK(fw::encodeCountdownBlob(CustomContent(), list, sizeof list) == 0);
  // Ustawienia z błędną treścią (np. po zmianie wersji) wracają do pustej.
  Settings s;
  std::strcpy(s.custom.text.text, "male litery");
  s.custom.countdowns[1].color = 9;
  std::strcpy(s.custom.countdowns[1].name, "X");
  const Settings clean = sanitized(s);
  CHECK(clean.custom.text.text[0] == '\0' && clean.custom.countdowns[1].name[0] == '\0');
}

TEST(napis_na_pasku_na_czas) {
  const int64_t now = fromWarsaw(2026, 12, 7, 12, 0);
  Settings settings;
  Remote remote;
  Command c;
  CHECK(parseCommand("napispasek", 0, 60, c) && c.kind == CommandKind::kTextStrip);
  CHECK(!applyCommand(remote, c, now, settings));  // bez napisu
  std::strcpy(settings.custom.text.text, "OBIAD");
  CHECK(applyCommand(remote, c, now, settings));
  CHECK(remote.textStripUntilMs == now + 60 * kMinuteMs);
  CHECK(withRemote(settings, remote).textOnStrip);
  for (const int minutes : {-15, 1, 30, 100000}) {
    c.minutes = minutes;
    CHECK(!applyCommand(remote, c, now, settings));
  }
  expireRemote(remote, now + 59 * kMinuteMs);
  CHECK(withRemote(settings, remote).textOnStrip);
  expireRemote(remote, now + 60 * kMinuteMs);
  CHECK(!withRemote(settings, remote).textOnStrip);
  c.minutes = 1440;
  CHECK(applyCommand(remote, c, now, settings));
  c.minutes = 0;
  CHECK(applyCommand(remote, c, now, settings) && !withRemote(settings, remote).textOnStrip);
  c.minutes = 15;
  CHECK(applyCommand(remote, c, now, settings));
  Command resume;
  CHECK(applyCommand(remote, resume, now, settings) && !withRemote(settings, remote).textOnStrip);  // "Wróć do planu"
}

TEST(napis_w_wyborze_ekranow_i_w_planie_wlasnym) {
  const int64_t now = fromWarsaw(2026, 12, 7, 12, 0);
  Settings settings;
  ChoiceAvailability none, some;
  some.customPages = 1;
  CHECK(choiceStatus(17, settings, none) == ChoiceStatus::kNoData);
  CHECK(choiceStatus(17, settings, some) == ChoiceStatus::kAvailable);
  CHECK(std::string(choiceEntry(17).id) == "inne.napis" && choiceEntry(17).screen == Screen::kText);
  // "Następny" i pokaz nie wchodzą na ekran napisu.
  Screen screens[kScreenCount];
  const int count = cycleScreens(now, settings, screens);
  for (int i = 0; i < count; ++i) CHECK(screens[i] != Screen::kText);
  // Plan własny może go używać; bez treści zamiast pustego ekranu są NOTOWANIA.
  UserPlan plan;
  plan.enabled = true;
  plan.count[0] = plan.count[1] = 1;
  plan.entries[0][0] = plan.entries[1][0] = {0, 17, 0};
  CHECK(planValid(plan));
  settings.schedule.plan = plan;
  CHECK(planMomentAt(settings, now, some).screen == Screen::kText);
  CHECK(planMomentAt(settings, now, none).screen == Screen::kDay);
}

TEST(napis_notowania_bez_tresci_bez_zmian_a_pasek_tylko_u_dolu) {
  BoardData data;
  CHECK(parseBoardData(readFile("mock/dane.json"), data) == ParseStatus::kOk);
  const int64_t now = data.generatedMs + kMinuteMs;
  static FrameBuffer base, other;
  const Settings plain;
  Settings content = plain;
  std::strcpy(content.custom.text.text, "OBIAD NA STOLE, ZAPRASZAM WSZYSTKICH");
  content.custom.countdowns[0] = countdown("URLOP", 20300101, false);
  // Sam zapisany napis i odliczanie bez paska nie zmieniają ani jednej diody.
  for (const int64_t screenMs : {0, 4000, 17000, 61000}) {
    renderScreen(base, Screen::kDay, now, screenMs, data, plain);
    renderScreen(other, Screen::kDay, now, screenMs, data, content);
    CHECK(sameRows(base, other, 0, kHeight));
  }
  // Napis na pasku: góra bez zmian, pasek inny; krótki stoi, długi się przewija.
  content.textOnStrip = true;
  renderScreen(base, Screen::kDay, now, 3000, data, plain);
  renderScreen(other, Screen::kDay, now, 3000, data, content);
  CHECK(sameRows(base, other, 0, kAboveStrip));
  CHECK(!sameRows(base, other, 53, kHeight));
  static FrameBuffer later;
  renderScreen(later, Screen::kDay, now, 3500, data, content);
  CHECK(!sameRows(later, other, 53, kHeight));
  std::strcpy(content.custom.text.text, "OBIAD");
  renderScreen(other, Screen::kDay, now, 3000, data, content);
  renderScreen(later, Screen::kDay, now, 3500, data, content);
  CHECK(sameRows(later, other, 53, kHeight));
  // Odliczanie w pasku: pozycja paska, reszta ekranu bez zmian.
  content.textOnStrip = false;
  content.custom.countdowns[0].strip = true;
  bool differs = false;
  for (int64_t screenMs = 0; screenMs < 120000; screenMs += 2000) {
    renderScreen(base, Screen::kDay, now, screenMs, data, plain);
    renderScreen(other, Screen::kDay, now, screenMs, data, content);
    CHECK(sameRows(base, other, 0, kAboveStrip));
    differs = differs || !sameRows(base, other, 53, kHeight);
  }
  CHECK(differs);
}

TEST(napis_pelny_ekran_strony_i_powrot) {
  const int64_t now = fromWarsaw(2026, 12, 7, 12, 0);
  const BoardData none;
  Settings settings;
  static FrameBuffer empty, first, second, third, again;
  renderScreen(empty, Screen::kText, now, 0, none, settings);
  CHECK(lit(empty) > 40);  // zegar i "BRAK NAPISU"
  std::strcpy(settings.custom.text.text, "KOCHAM CIE");
  settings.custom.countdowns[0] = countdown("SWIETA", 20261224);
  settings.custom.countdowns[1] = countdown("DZIS", 20261207, true, 2);
  renderScreen(first, Screen::kText, now, 0, none, settings);
  renderScreen(second, Screen::kText, now, kTextPageMs, none, settings);
  renderScreen(third, Screen::kText, now, 2 * kTextPageMs, none, settings);
  renderScreen(again, Screen::kText, now, 3 * kTextPageMs, none, settings);
  CHECK(!sameRows(first, second, 0, kHeight) && !sameRows(second, third, 0, kHeight));
  CHECK(sameRows(first, again, 0, kHeight));
  // Wybór na czas dopisuje "WRACA ZA" w górnym prawym rogu.
  settings.viewEndMs = now + 15 * kMinuteMs;
  renderScreen(again, Screen::kText, now, 0, none, settings);
  CHECK(sameRows(first, again, 8, kHeight) && !sameRows(first, again, 0, 8));
  // Duża liczba dni i najdłuższa nazwa nie wychodzą poza bufor.
  settings.custom.text = CustomText();
  settings.custom.countdowns[0] = countdown("WWWWWWWWWWWWWWWW", 20540101);
  renderScreen(again, Screen::kText, now, 0, none, settings);
  CHECK(lit(again) > 100);
}
