// Rysowanie z telefonu (C11): płótno i kolejka cofania (core/drawing), kodek .rys (core/drawing_codec), sesja, zapis i
// limity (firmware/logika/rysunki), ekran w tabeli wyboru i ogranicznik prądu. Test pamięci (500 poleceń) jest w
// test_wytrzymalosc.cpp, bo tam jest licznik alokacji.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "drawing.h"
#include "drawing_codec.h"
#include "power_estimate.h"
#include "remote.h"
#include "render.h"
#include "rys_pomoc.h"
#include "rysunki.h"
#include "scheduler.h"
#include "screen_choice.h"
#include "settings.h"
#include "testing.h"
#include "user_plan.h"

using namespace tablica;
using namespace rystest;

namespace {

MemFiles& files() {
  static MemFiles f;
  f.reset();
  return f;
}

bool sameCanvas(const Rgb* a, const Rgb* b) { return std::memcmp(a, b, kDrawCanvasBytes) == 0; }
bool blank(const Rgb* a) {
  for (int i = 0; i < kWidth * kHeight; ++i) {
    if (a[i].r != 0 || a[i].g != 0 || a[i].b != 0) return false;
  }
  return true;
}
int lit(const Rgb* a) {
  int n = 0;
  for (int i = 0; i < kWidth * kHeight; ++i) n += (a[i].r != 0 || a[i].g != 0 || a[i].b != 0) ? 1 : 0;
  return n;
}

struct Seq {
  uint16_t next = 1;
};

DrawResult line(Drawing& d, Seq& s, uint8_t flags, Rgb c, std::initializer_list<uint8_t> xy) {
  uint8_t pkt[256];
  uint8_t pts[240];
  size_t n = 0;
  for (uint8_t v : xy) pts[n++] = v;
  const size_t size = linePacket(pkt, s.next, flags, c.r, c.g, c.b, pts, static_cast<int>(n / 2));
  const DrawResult r = d.apply(pkt, size);
  if (r == DrawResult::kOk) ++s.next;
  return r;
}

DrawResult simple(Drawing& d, Seq& s, uint8_t op) {
  uint8_t pkt[3];
  simplePacket(pkt, op, s.next);
  const DrawResult r = d.apply(pkt, 3);
  if (r == DrawResult::kOk) ++s.next;
  return r;
}

}  // namespace

TEST(rysowanie_pedzel_grubosc_i_gumka) {
  Drawing d;
  CHECK(d.begin());
  Seq s;
  CHECK(line(d, s, 1, Rgb{255, 0, 0}, {10, 10}) == DrawResult::kOk);
  CHECK(lit(d.pixels()) == 1 && d.pixels()[10 * kWidth + 10] == (Rgb{255, 0, 0}));
  CHECK(line(d, s, 1 | (2 << 2), Rgb{0, 255, 0}, {40, 40}) == DrawResult::kOk);  // grubość 3: kwadrat 3x3 wokół punktu
  CHECK(lit(d.pixels()) == 1 + 9 && d.pixels()[39 * kWidth + 39] == (Rgb{0, 255, 0}) && d.pixels()[41 * kWidth + 41] == (Rgb{0, 255, 0}));
  CHECK(line(d, s, 1 | (1 << 2), Rgb{0, 0, 255}, {80, 20}) == DrawResult::kOk);  // grubość 2: kwadrat 2x2 od punktu
  CHECK(d.pixels()[20 * kWidth + 80] == (Rgb{0, 0, 255}) && d.pixels()[21 * kWidth + 81] == (Rgb{0, 0, 255}));
  CHECK(line(d, s, 1 | 2, Rgb{9, 9, 9}, {10, 10}) == DrawResult::kOk);  // gumka ignoruje kolor z paczki
  CHECK(d.pixels()[10 * kWidth + 10] == (Rgb{0, 0, 0}));
  CHECK(line(d, s, 1, Rgb{1, 2, 3}, {0, 0, 127, 63}) == DrawResult::kOk);  // linia po przekątnej do rogów
  CHECK(d.pixels()[63 * kWidth + 127] == (Rgb{1, 2, 3}));
  d.end();
}

TEST(rysowanie_paczki_bledne_i_numery) {
  Drawing d;
  uint8_t pkt[256] = {};
  CHECK(d.apply(pkt, 3) == DrawResult::kNoSession);
  CHECK(d.begin());
  const uint8_t pt[2] = {5, 5};
  size_t size = linePacket(pkt, 1, 1, 1, 1, 1, pt, 1);
  CHECK(d.apply(pkt, size - 1) == DrawResult::kBadPacket);   // za krótka
  CHECK(d.apply(pkt, 2) == DrawResult::kBadPacket);
  const uint8_t far[2] = {128, 5};
  size = linePacket(pkt, 1, 1, 1, 1, 1, far, 1);
  CHECK(d.apply(pkt, size) == DrawResult::kBadPacket);       // x poza zakresem
  const uint8_t high[2] = {5, 64};
  size = linePacket(pkt, 1, 1, 1, 1, 1, high, 1);
  CHECK(d.apply(pkt, size) == DrawResult::kBadPacket);
  size = linePacket(pkt, 1, 1 | (3 << 2), 1, 1, 1, pt, 1);
  CHECK(d.apply(pkt, size) == DrawResult::kBadPacket);       // grubość 4
  pkt[0] = 0x09;
  CHECK(d.apply(pkt, 3) == DrawResult::kBadPacket);          // nieznane polecenie
  size = linePacket(pkt, 1, 1, 1, 1, 1, pt, 1);
  pkt[7] = 0;
  CHECK(d.apply(pkt, 8) == DrawResult::kBadPacket);          // zero punktów
  CHECK(blank(d.pixels()) && d.lastSeq() == 0);              // błędne paczki niczego nie zmieniają ani nie zużywają numeru
  size = linePacket(pkt, 1, 1, 255, 0, 0, pt, 1);
  CHECK(d.apply(pkt, size) == DrawResult::kOk);
  CHECK(d.apply(pkt, size) == DrawResult::kDuplicate);       // ponowienie po błędzie sieci
  CHECK(lit(d.pixels()) == 1 && d.undoCount() == 1);
  size = linePacket(pkt, 5, 1, 255, 0, 0, pt, 1);
  CHECK(d.apply(pkt, size) == DrawResult::kBadSeq);          // luka
  // Za dużo punktów (121) odrzucone, 120 przyjęte.
  uint8_t many[2 * 121];
  for (int i = 0; i < 121; ++i) {
    many[2 * i] = static_cast<uint8_t>(i);
    many[2 * i + 1] = 3;
  }
  size = linePacket(pkt, 2, 1, 7, 7, 7, many, 121);
  CHECK(size > kDrawPacketMax - 14 && d.apply(pkt, size < kDrawPacketMax ? size : kDrawPacketMax) == DrawResult::kBadPacket);
  size = linePacket(pkt, 2, 1, 7, 7, 7, many, 120);
  CHECK(size == 248 && d.apply(pkt, size) == DrawResult::kOk);
  d.end();
}

TEST(rysowanie_cofanie_i_ponawianie_do_czarnego_i_z_powrotem) {
  Drawing d;
  CHECK(d.begin());
  Seq s;
  uint32_t state = 12345;
  const auto rnd = [&]() { state = state * 1664525u + 1013904223u; return state >> 16; };
  static Rgb afterStep[21][kWidth * kHeight];
  std::memcpy(afterStep[0], d.pixels(), kDrawCanvasBytes);
  for (int k = 1; k <= 20; ++k) {
    // Pociągnięcie z kilku paczek: środkowe bez znacznika końca, ostatnia z nim.
    const uint8_t x0 = static_cast<uint8_t>(rnd() % 128), y0 = static_cast<uint8_t>(rnd() % 64);
    const Rgb c{static_cast<uint8_t>(1 + rnd() % 255), static_cast<uint8_t>(rnd() % 256), static_cast<uint8_t>(rnd() % 256)};
    const uint8_t thick = static_cast<uint8_t>(rnd() % 3);
    CHECK(line(d, s, static_cast<uint8_t>(thick << 2), c, {x0, y0, static_cast<uint8_t>(rnd() % 128), static_cast<uint8_t>(rnd() % 64)}) == DrawResult::kOk);
    CHECK(line(d, s, static_cast<uint8_t>((thick << 2) | 1), c, {static_cast<uint8_t>(rnd() % 128), static_cast<uint8_t>(rnd() % 64)}) == DrawResult::kOk);
    std::memcpy(afterStep[k], d.pixels(), kDrawCanvasBytes);
  }
  CHECK(d.undoCount() == 20 && d.redoCount() == 0);
  for (int k = 19; k >= 0; --k) {
    CHECK(simple(d, s, 2) == DrawResult::kOk);
    CHECK(sameCanvas(d.pixels(), afterStep[k]));
  }
  CHECK(blank(d.pixels()) && d.undoCount() == 0 && d.redoCount() == 20);
  CHECK(simple(d, s, 2) == DrawResult::kOk && blank(d.pixels()));  // cofnięcie przy pustej kolejce nic nie robi
  for (int k = 1; k <= 20; ++k) {
    CHECK(simple(d, s, 3) == DrawResult::kOk);
    CHECK(sameCanvas(d.pixels(), afterStep[k]));
  }
  // Nowe pociągnięcie po cofnięciu kasuje ponawianie.
  CHECK(simple(d, s, 2) == DrawResult::kOk && simple(d, s, 2) == DrawResult::kOk);
  CHECK(d.redoCount() == 2);
  CHECK(line(d, s, 1, Rgb{9, 9, 9}, {1, 1}) == DrawResult::kOk);
  CHECK(d.redoCount() == 0 && d.undoCount() == 19);
  // Wyczyść jest krokiem i da się cofnąć.
  CHECK(simple(d, s, 4) == DrawResult::kOk && blank(d.pixels()) && d.undoCount() == 20);
  CHECK(simple(d, s, 2) == DrawResult::kOk && !blank(d.pixels()));
  d.end();
}

TEST(rysowanie_bez_zmiany_nie_tworzy_kroku_a_50_krokow_to_limit) {
  Drawing d;
  CHECK(d.begin());
  Seq s;
  CHECK(line(d, s, 1, Rgb{5, 5, 5}, {3, 3}) == DrawResult::kOk && d.undoCount() == 1);
  CHECK(line(d, s, 1, Rgb{5, 5, 5}, {3, 3}) == DrawResult::kOk && d.undoCount() == 1);  // ten sam kolor: bez nowego kroku
  CHECK(simple(d, s, 4) == DrawResult::kOk && d.undoCount() == 2);
  CHECK(simple(d, s, 4) == DrawResult::kOk && d.undoCount() == 2);  // wyczyszczenie czarnego: bez kroku
  for (int i = 0; i < 80; ++i) CHECK(line(d, s, 1, Rgb{static_cast<uint8_t>(10 + i), 1, 1}, {static_cast<uint8_t>(i), 20}) == DrawResult::kOk);
  CHECK(d.undoCount() == kDrawUndoSteps);
  for (int i = 0; i < 60; ++i) CHECK(simple(d, s, 2) == DrawResult::kOk);
  CHECK(d.undoCount() == 0 && d.redoCount() == kDrawUndoSteps);
  CHECK(lit(d.pixels()) == 30);  // 80 pociągnięć, najstarsze 30 zostało na płótnie bez możliwości cofnięcia
  d.end();
}

TEST(rysowanie_budzet_kolejki_wypycha_najstarsze_kroki_przy_pelnych_wypelnieniach) {
  Drawing d;
  CHECK(d.begin());
  Seq s;
  // Każde "wyczyść" po pełnym wypełnieniu zmienia 8192 diody (40 KB): budżet 256 KB mieści ich najwyżej 6.
  for (int i = 0; i < 12; ++i) {
    uint8_t pts[4] = {0, 0, 127, 63};
    uint8_t pkt[16];
    // Pełne wypełnienie: 64 poziome linie grubością 3.
    for (int y = 1; y < 64; y += 3) {
      pts[0] = 0;
      pts[1] = static_cast<uint8_t>(y);
      pts[2] = 127;
      pts[3] = static_cast<uint8_t>(y);
      const size_t size = linePacket(pkt, s.next, static_cast<uint8_t>((2 << 2) | (y >= 61 ? 1 : 0)), static_cast<uint8_t>(20 + i), 1, 1, pts, 2);
      CHECK(d.apply(pkt, size) == DrawResult::kOk);
      ++s.next;
    }
    CHECK(simple(d, s, 4) == DrawResult::kOk);
    CHECK(d.undoBytes() <= kDrawUndoBudget);
  }
  CHECK(d.undoCount() <= 7 && d.undoCount() >= 5);
  const int before = d.undoCount();
  for (int i = 0; i < before; ++i) CHECK(simple(d, s, 2) == DrawResult::kOk);
  CHECK(d.undoCount() == 0);
  d.end();
}

TEST(rysowanie_kodek_rys_w_obie_strony_paleta_i_surowy) {
  static Rgb canvas[kWidth * kHeight], back[kWidth * kHeight];
  static MemFiles mem;
  class Sink : public ByteSink {
   public:
    bool put(const uint8_t* d, size_t n) override {
      if (len + n > sizeof buf) return false;
      std::memcpy(buf + len, d, n);
      len += n;
      return true;
    }
    uint8_t buf[kRysMaxFileBytes + 16];
    size_t len = 0;
  };
  class Src : public ByteSource {
   public:
    Src(const uint8_t* d, size_t n) : d_(d), n_(n) {}
    bool readAt(uint32_t off, uint8_t* dst, size_t count) override {
      if (off + count > n_) return false;
      std::memcpy(dst, d_ + off, count);
      return true;
    }
   private:
    const uint8_t* d_;
    size_t n_;
  };
  static Sink sink;
  static uint8_t scratch[kRysScratchBytes];
  // 1) Domek: kilka kolorów i długie przebiegi (pusty wiersz to 128 diod, całe czarne tło to przebieg ponad 255).
  std::memset(canvas, 0, sizeof canvas);
  for (int y = 20; y < 50; ++y)
    for (int x = 30; x < 90; ++x) canvas[y * kWidth + x] = Rgb{255, 40, 40};
  for (int x = 0; x < 128; ++x) canvas[60 * kWidth + x] = Rgb{30, 200, 60};
  sink.len = 0;
  CHECK(rysEncode(canvas, "Domek", 1700000000u, scratch, sizeof scratch, sink));
  CHECK(sink.len > kRysHeaderBytes && sink.len < 700);
  CHECK(std::memcmp(sink.buf, "RYS1", 4) == 0 && sink.buf[5] == 1);
  std::memset(back, 7, sizeof back);
  Src src(sink.buf, sink.len);
  RysMeta meta;
  CHECK(rysReadHeader(src, static_cast<uint32_t>(sink.len), meta) == RysStatus::kOk);
  CHECK(meta.mode == 1 && meta.colors == 3 && meta.savedAt == 1700000000u && std::strcmp(meta.name, "Domek") == 0);
  CHECK(rysDecode(src, static_cast<uint32_t>(sink.len), back) == RysStatus::kOk);
  CHECK(sameCanvas(canvas, back));
  // 2) Uszkodzony bit w danych: CRC odrzuca, obraz docelowy zostaje bez zmian.
  static uint8_t damaged[kRysMaxFileBytes + 16];
  std::memcpy(damaged, sink.buf, sink.len);
  damaged[kRysHeaderBytes + 10] ^= 1;
  std::memset(back, 9, sizeof back);
  Src bad(damaged, sink.len);
  CHECK(rysDecode(bad, static_cast<uint32_t>(sink.len), back) == RysStatus::kBadCrc);
  CHECK(back[0].r == 9 && back[8191].r == 9);
  // 3) Uciety plik, zły znacznik, zła wersja, rozmiar niezgodny z nagłówkiem.
  Src cut(sink.buf, sink.len - 3);
  CHECK(rysDecode(cut, static_cast<uint32_t>(sink.len - 3), back) != RysStatus::kOk);
  CHECK(rysDecode(src, 20, back) == RysStatus::kTooShort);
  std::memcpy(damaged, sink.buf, sink.len);
  damaged[0] = 'X';
  Src magic(damaged, sink.len);
  CHECK(rysDecode(magic, static_cast<uint32_t>(sink.len), back) == RysStatus::kBadMagic);
  std::memcpy(damaged, sink.buf, sink.len);
  damaged[4] = 2;
  Src ver(damaged, sink.len);
  CHECK(rysDecode(ver, static_cast<uint32_t>(sink.len), back) == RysStatus::kBadVersion);
  // Dane z poprawnym CRC, ale zepsutym kształtem (indeks palety poza zakresem): odrzucone.
  std::memcpy(damaged, sink.buf, sink.len);
  damaged[kRysHeaderBytes + 3 * 3] = 200;  // pierwszy przebieg wskazuje kolor 200 z 3
  const uint32_t crc = crc32Update(0, damaged + kRysHeaderBytes, sink.len - kRysHeaderBytes);
  std::memcpy(damaged + 16, &crc, 4);  // little endian na tej platformie
  Src shape(damaged, sink.len);
  CHECK(rysDecode(shape, static_cast<uint32_t>(sink.len), back) == RysStatus::kBadData);
  // 4) Gradient: ponad 256 kolorów, tryb surowy, rozmiar 24 624 B.
  for (int y = 0; y < kHeight; ++y)
    for (int x = 0; x < kWidth; ++x) canvas[y * kWidth + x] = Rgb{static_cast<uint8_t>(x * 2), static_cast<uint8_t>(y * 4), static_cast<uint8_t>(x + y)};
  sink.len = 0;
  CHECK(rysEncode(canvas, "Gradient", 0, scratch, sizeof scratch, sink));
  CHECK(sink.len == kRysMaxFileBytes && sink.buf[5] == 0);
  Src raw(sink.buf, sink.len);
  CHECK(rysDecode(raw, static_cast<uint32_t>(sink.len), back) == RysStatus::kOk && sameCanvas(canvas, back));
  // 5) Najgorszy przypadek palety: szachownica 256 kolorów na przemian, same przebiegi po 1 (17 KB).
  for (int i = 0; i < kWidth * kHeight; ++i) canvas[i] = Rgb{static_cast<uint8_t>(i % 256), 0, 3};
  sink.len = 0;
  CHECK(rysEncode(canvas, "Szachy", 0, scratch, sizeof scratch, sink));
  CHECK(sink.len <= kRysMaxFileBytes);
  Src worst(sink.buf, sink.len);
  CHECK(rysDecode(worst, static_cast<uint32_t>(sink.len), back) == RysStatus::kOk && sameCanvas(canvas, back));
  // 6) Czarne płótno: jeden kolor, 33 przebiegi po 255 i reszta.
  std::memset(canvas, 0, sizeof canvas);
  sink.len = 0;
  CHECK(rysEncode(canvas, "Pusty", 0, scratch, sizeof scratch, sink));
  CHECK(sink.len == kRysHeaderBytes + 3 + 2 * 33);
  Src empty(sink.buf, sink.len);
  CHECK(rysDecode(empty, static_cast<uint32_t>(sink.len), back) == RysStatus::kOk && blank(back));
  CHECK(!rysEncode(canvas, "", 0, scratch, sizeof scratch, sink));  // pusta nazwa
  (void)mem;
}

TEST(rysowanie_crc32_i_nazwy) {
  const uint8_t text[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  CHECK(crc32Update(0, text, 9) == 0xCBF43926u);  // znana wartość kontrolna CRC-32
  CHECK(crc32Update(crc32Update(0, text, 4), text + 4, 5) == 0xCBF43926u);
  CHECK(rysNameValid("Domek") && rysNameValid("Zażółć gęślą"));
  CHECK(rysNameValid("1234567890123456"));        // 16 znaków
  CHECK(!rysNameValid("12345678901234567"));      // 17
  CHECK(!rysNameValid("ąąąąąąąąąąąąąąąą"));       // 16 znaków, ale 32 B: ponad 24 B
  CHECK(!rysNameValid("a\"b") && !rysNameValid("a\\b") && !rysNameValid("") && !rysNameValid("a\nb"));
  char out[32];
  rysNameClean("ąąąąąąąąąąąąąąąą", 32, out, sizeof out);
  CHECK(rysNameValid(out) && std::strlen(out) == 24);
  rysNameClean("a\"b\\c", 5, out, sizeof out);
  CHECK(std::strcmp(out, "a b c") == 0);
}

TEST(rysowanie_ogranicznik_pradu_dziala_dla_rysunku_i_nigdy_nie_przekracza_sufitu) {
  // Pełna biel rysunku przez ścieżkę ekranu: jasność po ograniczniku nie daje prądu ponad twardy sufit przy żadnej jasności.
  static Rgb white[kWidth * kHeight];
  for (auto& p : white) p = Rgb{255, 255, 255};
  BoardData board;
  board.drawingPixels = white;
  FrameBuffer frame;
  Settings settings;
  renderScreen(frame, Screen::kDrawing, 0, 0, board, settings);
  CHECK(frame.get(5, 5) == (Rgb{255, 255, 255}));
  for (double requested : {100.0, 70.0, 40.0}) {
    const double b = limitedBrightness(frame, 8, requested, settings.powerLimitAmps, settings.power);
    CHECK(b < requested);  // biel pełnoekranowa zawsze jest przyciemniana
    CHECK(estimateAmps(frame, 8, b, settings.power) <= kHardCurrentLimitAmps + 1e-9);
    CHECK(estimateAmps(frame, 8, b, settings.power) <= settings.powerLimitAmps + 1e-9);
  }
  // Rysunek bez płótna jest czarny.
  board.drawingPixels = nullptr;
  renderScreen(frame, Screen::kDrawing, 0, 0, board, settings);
  CHECK(blank(frame.data()));
  // Skalibrowany model (mocniejsze panele) i 6 bitów też są w sufitie.
  const PowerModel strong{1.6, 24.0};
  board.drawingPixels = white;
  renderScreen(frame, Screen::kDrawing, 0, 0, board, settings);
  const double b = limitedBrightness(frame, 6, 100, 99.0, strong);
  CHECK(estimateAmps(frame, 6, b, strong) <= kHardCurrentLimitAmps + 1e-9);
}

TEST(rysowanie_wiersz_wyboru_poza_planem_i_poza_pokazem) {
  const int row = choiceIndexFromId("inne.rysowanie");
  CHECK(row == 16);  // numer wiersza bez zmian
  CHECK(choiceEntry(row).programmed && choiceEntry(row).screen == Screen::kDrawing && !choiceEntry(row).timedOnly);
  Settings s;
  ChoiceAvailability none;
  CHECK(choiceStatus(row, s, none) == ChoiceStatus::kNoData);  // bez pamięci na płótno
  ChoiceAvailability ready;
  ready.drawingReady = true;
  CHECK(choiceStatus(row, s, ready) == ChoiceStatus::kAvailable);
  // Rysunek nie wchodzi do planu doby, do "następny" i do pokazu, ani jako "ekran" z numeru.
  CHECK(!planCodeAllowed(row));
  Screen list[kScreenCount];
  const int count = cycleScreens(0, s, list);
  for (int i = 0; i < count; ++i) CHECK(list[i] != Screen::kDrawing);
  Remote r;
  CHECK(!applyCommand(r, Command{CommandKind::kShowScreen, static_cast<int>(Screen::kDrawing), 15}, 1000, s, ready));
  // Na czas: wolno bez zapisanego rysunku; na stałe tylko z zapisanym.
  CHECK(applyCommand(r, Command{CommandKind::kPinScreen, row, 15}, 1000, s, ready));
  CHECK(!applyCommand(r, Command{CommandKind::kPinScreen, row, 0}, 1000, s, ready));
  ChoiceAvailability pinned = ready;
  pinned.drawingPinned = 1;
  CHECK(applyCommand(r, Command{CommandKind::kPinScreen, row, 0}, 1000, s, pinned));
  Shown shown = resolve(r, 2000, s, AutoLight(), pinned);
  CHECK(shown.screen == Screen::kDrawing && shown.pinned && !shown.timed);
  // Utrata zapisanego rysunku cofa wybór na stałe do NOTOWAŃ.
  CHECK(validateChoice(r, s, ready));
  CHECK(r.choice == -1 && r.choiceLost == static_cast<int>(ChoiceStatus::kNoData));
  // Wybór na czas pokazuje bieżące płótno (timed), potem wraca plan.
  CHECK(applyCommand(r, Command{CommandKind::kPinScreen, row, 15}, 1000, s, ready));
  shown = resolve(r, 2000, s, AutoLight(), ready);
  CHECK(shown.screen == Screen::kDrawing && shown.timed);
  shown = resolve(r, 1000 + 16 * kMinuteMs, s, AutoLight(), ready);
  CHECK(shown.screen != Screen::kDrawing);
  // Plan własny z rysunkiem jest odrzucany.
  UserPlan plan;
  plan.enabled = true;
  plan.count[0] = plan.count[1] = 1;
  plan.entries[0][0] = {0, static_cast<unsigned char>(row), 0};
  plan.entries[1][0] = {0, 0, 0};
  CHECK(!planValid(plan));
}

TEST(rysowanie_sesja_jeden_telefon_naraz_limit_paczek_i_autozapis_szkicu) {
  MemFiles& mem = files();
  fw::DrawingService svc(mem);
  svc.refreshList();
  const uint32_t a = 0x11111111u, b = 0x22222222u;
  CHECK(svc.start(0, 0) == fw::DrawStatus::kNoSession);
  CHECK(svc.start(a, 1000) == fw::DrawStatus::kOk);
  CHECK(svc.start(b, 1000) == fw::DrawStatus::kBusy);      // drugi telefon: "rysuje inny telefon"
  CHECK(svc.touch(b, 1000) == fw::DrawStatus::kBusy);
  CHECK(svc.start(a, 2000) == fw::DrawStatus::kOk);        // ten sam telefon odnawia
  uint8_t pkt[32];
  const uint8_t pt[2] = {10, 10};
  size_t size = linePacket(pkt, 1, 1, 200, 100, 50, pt, 1);
  CHECK(svc.packet(b, pkt, size, 2000) == fw::DrawStatus::kBusy);
  CHECK(svc.packet(a, pkt, size, 2000) == fw::DrawStatus::kOk);
  CHECK(svc.packet(a, pkt, size, 2000) == fw::DrawStatus::kDuplicate);
  // Limit 20 paczek na sekundę: kolejne w tej samej sekundzie dostają 429, po sekundzie znów wolno.
  int ok = 1;
  fw::DrawStatus last = fw::DrawStatus::kOk;
  for (uint16_t seq = 2; seq < 40; ++seq) {
    size = simplePacket(pkt, 3, seq);
    last = svc.packet(a, pkt, size, 3000);
    if (last == fw::DrawStatus::kOk) ++ok; else break;
  }
  CHECK(last == fw::DrawStatus::kTooMany);
  CHECK(svc.packet(a, pkt, simplePacket(pkt, 3, static_cast<uint16_t>(ok + 1)), 4100) == fw::DrawStatus::kOk);
  // Nazwy, zapis, lista, otwarcie.
  int slot = -1;
  CHECK(svc.save(a, 0, "a\"b", 5, 5000, &slot) == fw::DrawStatus::kOk);  // cudzysłów zamieniony na spację, nie przechodzi do JSON
  CHECK(slot == 1 && std::strcmp(svc.info(1).name, "a b") == 0);
  CHECK(svc.save(a, 0, "Drugi", 6, 5000, &slot) == fw::DrawStatus::kOk && slot == 2);
  CHECK(svc.save(a, 99, "X", 6, 5000, &slot) == fw::DrawStatus::kBadSlot);
  CHECK(svc.save(a, 0, "", 6, 5000, &slot) == fw::DrawStatus::kBadName);
  CHECK(svc.save(b, 0, "Obcy", 6, 5000, &slot) == fw::DrawStatus::kBusy);
  CHECK(svc.savedCount() == 2 && !svc.dirty());
  std::string json;
  json.reserve(fw::kDrawListJsonCapacity);
  svc.listJson(json);
  CHECK(json.find("\"nazwa\":\"Drugi\"") != std::string::npos && json.find("\"pin\":-1") != std::string::npos);
  CHECK(json.size() < fw::kDrawListJsonCapacity);
  // Zmiana, potem otwarcie rysunku 1 (zmienione płótno jest zastępowane, historia czysta).
  size = linePacket(pkt, static_cast<uint16_t>(svc.lastSeq() + 1), 1, 1, 2, 3, pt, 1);
  CHECK(svc.packet(a, pkt, size, 6000) == fw::DrawStatus::kOk && svc.dirty());
  CHECK(svc.open(a, 1, 6100) == fw::DrawStatus::kOk && !svc.dirty() && svc.undoCount() == 0);
  CHECK(svc.open(a, 7, 6100) == fw::DrawStatus::kNotFound);
  // Autozapis Szkicu: po 10 minutach bez żadnego zapytania sesja się kończy, a niezapisane zmiany idą do slotu 0.
  size = linePacket(pkt, static_cast<uint16_t>(svc.lastSeq() + 1), 1, 9, 9, 9, pt, 1);
  CHECK(svc.packet(a, pkt, size, 7000) == fw::DrawStatus::kOk);
  svc.tick(7000 + fw::kDrawIdleMs - 1, 77, true);
  CHECK(svc.sessionActive() && !svc.info(0).present);
  svc.tick(7000 + fw::kDrawIdleMs, 77, true);
  CHECK(!svc.sessionActive() && svc.info(0).present && std::strcmp(svc.info(0).name, "Szkic") == 0 && svc.info(0).savedAt == 77);
  CHECK(svc.hasLiveCanvas());  // ktoś pokazuje płótno na czas: zostaje
  svc.tick(8000 + fw::kDrawIdleMs, 77, false);
  CHECK(!svc.hasLiveCanvas());  // nikt nie pokazuje: pamięć zwolniona
  CHECK(svc.start(b, 9000 + fw::kDrawIdleMs) == fw::DrawStatus::kOk);  // drugi telefon może już rysować
  // Brak pamięci plików: zapis odrzucony bez zmiany listy.
  mem.free = 1000;
  CHECK(svc.save(b, 0, "Nowy", 1, 9500, &slot) == fw::DrawStatus::kNoSpace);
  mem.free = 1000000;
  mem.failWrites = true;
  CHECK(svc.save(b, 0, "Nowy", 1, 9500, &slot) == fw::DrawStatus::kIo);
  mem.failWrites = false;
  CHECK(svc.savedCount() == 2);
  CHECK(svc.stop(b, 9600, 5) == fw::DrawStatus::kOk && !svc.sessionActive());
}

TEST(rysowanie_szesnascie_rysunkow_pelna_lista_usuwanie_i_stale) {
  MemFiles& mem = files();
  fw::DrawingService svc(mem);
  svc.refreshList();
  const uint32_t a = 0xABCDEF01u;
  CHECK(svc.start(a, 0) == fw::DrawStatus::kOk);
  uint8_t pkt[16];
  const uint8_t pt[2] = {20, 20};
  uint16_t seq = 1;
  int slot = 0;
  for (int i = 1; i <= 16; ++i) {
    const size_t size = linePacket(pkt, seq++, 1, static_cast<uint8_t>(i), 5, 5, pt, 1);
    CHECK(svc.packet(a, pkt, size, i * 1000) == fw::DrawStatus::kOk);
    char name[24];
    std::snprintf(name, sizeof name, "Rys %d", i);
    CHECK(svc.save(a, 0, name, 1, i * 1000, &slot) == fw::DrawStatus::kOk && slot == i);
  }
  CHECK(svc.savedCount() == 16);
  CHECK(svc.save(a, 0, "Siedemnasty", 1, 20000, &slot) == fw::DrawStatus::kFull);
  CHECK(svc.save(a, 5, "Nadpis", 1, 20000, &slot) == fw::DrawStatus::kOk && slot == 5 && svc.savedCount() == 16);
  std::string json;
  json.reserve(fw::kDrawListJsonCapacity);
  svc.listJson(json);
  CHECK(json.size() < fw::kDrawListJsonCapacity && json.find("\"n\":16") != std::string::npos);
  // Na stałe: wczytanie do osobnego bufora, zapis tego samego numeru odświeża go, usunięcie zdejmuje.
  CHECK(svc.pin(3) == fw::DrawStatus::kOk && svc.pinnedSlot() == 3 && svc.pinnedPixels() != nullptr);
  CHECK(svc.pinnedPixels()[20 * kWidth + 20] == (Rgb{3, 5, 5}));
  CHECK(svc.takePinChanged() && !svc.takePinChanged());
  CHECK(svc.pin(40) == fw::DrawStatus::kBadSlot);
  CHECK(svc.remove(0x99999999u, 3) == fw::DrawStatus::kBusy);  // nie wtrącamy się w cudzą sesję
  CHECK(svc.remove(a, 3) == fw::DrawStatus::kOk);
  CHECK(svc.pinnedSlot() == -1 && svc.pinnedPixels() == nullptr && svc.takePinChanged());
  CHECK(svc.savedCount() == 15 && svc.remove(a, 3) == fw::DrawStatus::kNotFound);
  // Uszkodzony plik: nie da się go przypiąć ani otworzyć, płótno zostaje.
  mem.raw(7)[kRysHeaderBytes + 1] ^= 0x55;
  CHECK(svc.pin(7) == fw::DrawStatus::kCorrupt && svc.pinnedSlot() == -1);
  CHECK(svc.open(a, 7, 30000) == fw::DrawStatus::kCorrupt);
  svc.refreshList();
  CHECK(svc.info(7).present);  // nagłówek poprawny, uszkodzone dane wykrywa dopiero CRC przy otwarciu
  mem.raw(8)[0] = 'Z';
  svc.refreshList();
  CHECK(!svc.info(8).present && svc.savedCount() == 14);
}
