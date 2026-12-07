// Aktualizacja programu z pilota (C2, logika/aktualizacja): opis wydania, suma SHA-256, kod, limity i przebieg
// z atrapą sprzętu. Najważniejsze: przy każdym błędzie i przerwaniu partycja startowa zostaje bez zmian, zapis jest
// porzucony, a bufor zwolniony. Czego tu nie ma: prawdziwe esp_ota_*, HTTP, TLS i bootloader (tylko na sprzęcie).
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "akt_pomoc.h"
#include "aktualizacja.h"
#include "testing.h"

using namespace tablica::fw;
using akt_test::FakePort;

namespace {

constexpr int64_t kCurrent = 10;

std::string hexOf(const uint8_t* digest) {
  std::string out;
  for (size_t i = 0; i < kSha256Bytes; ++i) {
    char two[3] = {};
    std::snprintf(two, sizeof two, "%02x", digest[i]);
    out += two;
  }
  return out;
}

std::string shaOf(const std::string& text, size_t piece) {
  Sha256 sha;
  for (size_t at = 0; at < text.size(); at += piece) {
    const size_t n = text.size() - at < piece ? text.size() - at : piece;
    sha.update(reinterpret_cast<const uint8_t*>(text.data()) + at, n);
  }
  uint8_t digest[kSha256Bytes] = {};
  sha.finish(digest);
  return hexOf(digest);
}

// Sprawdzenie, kod i instalacja aż do końca. Zwraca true, gdy tablica chce restartu.
struct Board {
  FakePort port;
  UpdateController controller;

  bool drive() {
    UpdateRun run(controller, port, kCurrent, "abc1234");
    int steps = 0;
    while (run.step() && ++steps < 100000) {
    }
    return run.restartWanted();
  }
  void check() {
    CHECK(controller.requestCheck(port.now) == UpdateReply::kOk);
    drive();
  }
  UpdateReply startInstall() {
    const int64_t number = controller.release().number;
    const UpdateReply code = controller.requestCode(port.now, 4821, number, port.pending);
    if (code != UpdateReply::kOk) return code;
    return controller.requestInstall(port.now, number, controller.codeToShow(port.now), port.pending);
  }
  bool install() {
    CHECK(startInstall() == UpdateReply::kOk);
    return drive();
  }
};

// Stara wersja zostaje: nic nie przełączone, nic nie zwolnione dwa razy, bufor oddany, panele wracają.
bool untouched(const Board& b) {
  return !b.port.bootSwitched && b.port.liveBuffers == 0 && b.port.liveInternalBytes == 0 && !b.controller.blanking() &&
         !b.controller.busy() && b.controller.stage() == UpdateStage::kFailed;
}

}  // namespace

TEST(akt_sha256_wektory_i_dowolne_kawalki) {
  CHECK(shaOf("", 1) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  CHECK(shaOf("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  const std::string million(1000000, 'a');
  CHECK(shaOf(million, 4096) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
  CHECK(shaOf(million, 63) == shaOf(million, 65));
  uint8_t out[kSha256Bytes] = {};
  const std::string good(64, 'A');
  CHECK(sha256FromHex(good.data(), good.size(), out) && out[0] == 0xaa);
  CHECK(!sha256FromHex(good.data(), 63, out));
  const std::string bad = std::string(63, 'a') + "g";
  CHECK(!sha256FromHex(bad.data(), bad.size(), out));
}

// Ten sam kod, który publikuje wydanie (firmware/wydanie.py --probka), czytany przez ten sam parser co na tablicy.
TEST(akt_opis_wydania_z_publikacji_czyta_sie_i_suma_sie_zgadza) {
  std::ifstream json(testing::vectorsDir() + "/wydanie/wersja.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(json)), std::istreambuf_iterator<char>());
  std::ifstream bin(testing::vectorsDir() + "/wydanie/probka.ota.bin", std::ios::binary);
  const std::string program((std::istreambuf_iterator<char>(bin)), std::istreambuf_iterator<char>());
  ReleaseInfo info;
  CHECK(parseRelease(text, info));
  CHECK(info.number == 77 && info.size == program.size() && std::strcmp(info.version, "abc1234") == 0);
  CHECK(shaOf(program, 4096) == hexOf(info.sha256));
  CHECK(info.date[0] == '2' && info.note[0] != '\0');
}

TEST(akt_opis_wydania_niepelny_albo_zepsuty_jest_odrzucony) {
  const std::string sha(64, 'a');
  const std::string full = "{\"wersja\":\"def5678\",\"numer\":11,\"rozmiar\":1000,\"sha256\":\"" + sha + "\"}";
  ReleaseInfo info;
  CHECK(parseRelease(full, info) && info.note[0] == '\0');
  CHECK(!parseRelease("", info));
  CHECK(!parseRelease("{\"wersja\":\"def5678\",\"numer\":11}", info));  // dawny format: bez sumy i rozmiaru
  CHECK(!parseRelease("{\"wersja\":\"def5678\",\"rozmiar\":1000,\"sha256\":\"" + sha + "\"}", info));
  CHECK(!parseRelease("{\"wersja\":\"def5678\",\"numer\":11,\"rozmiar\":0,\"sha256\":\"" + sha + "\"}", info));
  CHECK(!parseRelease("{\"wersja\":\"def5678\",\"numer\":11,\"rozmiar\":9999999,\"sha256\":\"" + sha + "\"}", info));
  CHECK(!parseRelease("{\"wersja\":\"def5678\",\"numer\":11,\"rozmiar\":10.5,\"sha256\":\"" + sha + "\"}", info));
  CHECK(!parseRelease("{\"wersja\":\"a\\\"b\",\"numer\":11,\"rozmiar\":1000,\"sha256\":\"" + sha + "\"}", info));
  CHECK(!parseRelease(full.substr(0, full.size() - 3), info));
  CHECK(!parseRelease(full + "x", info));
  CHECK(!parseRelease(full + std::string(kOtaReleaseTextMax, ' '), info));
  CHECK(!parseRelease("<html>404</html>", info));
  // Za długi opis jest ucinany na granicy znaku, cudzysłowy i ukośniki wypadają (opis idzie do JSON-a).
  std::string note;
  for (int i = 0; i < 60; ++i) note += "\xc4\x85";  // "ą"
  const std::string longNote = "{\"opis\":\"\\\"" + note + "\"," + full.substr(1);
  CHECK(parseRelease(longNote, info));
  CHECK(std::strlen(info.note) == kOtaNoteMax && std::strchr(info.note, '"') == nullptr);
}

TEST(akt_sprawdzenie_nowsza_aktualna_starsza_i_bledy) {
  {
    Board b;
    b.port.publish("def5678", 11);
    b.check();
    CHECK(b.controller.stage() == UpdateStage::kAvailable && b.controller.releaseKnown());
    CHECK(b.port.liveBuffers == 0 && b.port.peakInternalBytes == 0 && b.port.begins == 0);
    std::string json;
    b.controller.jsonInto(json, b.port.now);
    CHECK(json.find("\"s\":2,") != std::string::npos && json.find("\"w\":\"def5678\"") != std::string::npos);
    CHECK(json.find("\"nowsza\":1") != std::string::npos && json.size() < 400);
  }
  {
    Board b;
    b.port.publish("abc1234", 99);  // ten sam skrót: bez zmian, choćby numer był inny
    b.check();
    CHECK(b.controller.stage() == UpdateStage::kUpToDate);
    CHECK(b.startInstall() == UpdateReply::kNoRelease);
  }
  {
    Board b;
    b.port.publish("old0000", 9);
    b.check();
    CHECK(b.controller.stage() == UpdateStage::kOlder);
    CHECK(b.startInstall() == UpdateReply::kNoRelease);
  }
  {
    Board b;
    b.port.wifi = false;
    b.check();
    CHECK(b.controller.stage() == UpdateStage::kFailed && b.controller.error() == UpdateError::kNoNetwork);
  }
  {
    Board b;
    b.port.releaseMissing = true;
    b.check();
    CHECK(b.controller.error() == UpdateError::kNoRelease && b.port.liveBuffers == 0);
  }
  {
    Board b;
    std::snprintf(b.port.text, sizeof b.port.text, "{\"wersja\":\"def5678\",\"numer\":11}");
    b.port.releaseLength = std::strlen(b.port.text);
    b.check();
    CHECK(b.controller.error() == UpdateError::kBadRelease && !b.controller.releaseKnown());
  }
}

TEST(akt_udana_instalacja_przelacza_dopiero_na_koncu) {
  Board b;
  b.port.imageSize = 20001;
  b.port.maxPerRead = 1000;
  b.port.publish("def5678", 11);
  b.check();
  CHECK(b.startInstall() == UpdateReply::kOk);
  UpdateRun run(b.controller, b.port, kCurrent, "abc1234");
  CHECK(run.step());  // przygotowanie
  CHECK(b.controller.stage() == UpdateStage::kWriting && b.controller.blanking() && !b.port.bootSwitched);
  CHECK(b.port.liveInternalBytes == kOtaBufferBytes);
  int last = 0;
  while (run.step()) {
    CHECK(!b.port.bootSwitched);
    CHECK(b.controller.percent() >= last);
    last = b.controller.percent();
  }
  CHECK(run.restartWanted() && b.port.bootSwitched);
  CHECK(b.port.written == 20001 && b.port.largestWrite <= kOtaBufferBytes);
  CHECK(b.port.begins == 1 && b.port.ends == 1 && b.port.aborts == 0 && b.port.activations == 1);
  CHECK(b.port.liveBuffers == 0 && b.port.liveInternalBytes == 0 && b.port.peakInternalBytes == kOtaBufferBytes);
  CHECK(b.port.onlyOurAddress);
  CHECK(b.controller.stage() == UpdateStage::kRestarting && b.controller.blanking() && b.controller.percent() == 100);
  // W trakcie restartu nic nowego nie rusza i nie da się przerwać.
  CHECK(b.controller.requestCheck(b.port.now + 100000) == UpdateReply::kBusy);
  CHECK(b.controller.requestCancel(b.port.now) == UpdateReply::kBusy);
}

TEST(akt_zla_suma_rozmiar_i_obraz_zostawiaja_stara_partycje) {
  {
    Board b;
    b.port.publish("def5678", 11);
    b.port.corruptAt = 12345;
    b.check();
    CHECK(!b.install());
    CHECK(untouched(b) && b.controller.error() == UpdateError::kSha);
    CHECK(b.port.aborts == 1 && b.port.ends == 0 && b.port.activations == 0);
  }
  {
    Board b;
    b.port.publish("def5678", 11);
    b.port.declaredLength = 19999;  // serwer zapowiada inny rozmiar niż opis: nawet nie zaczynamy pisać
    b.check();
    CHECK(!b.install());
    CHECK(untouched(b) && b.controller.error() == UpdateError::kSize && b.port.begins == 0);
  }
  {
    Board b;
    b.port.publish("def5678", 11);
    b.port.declaredLength = 0;
    b.port.dropAt = 8192;
    b.port.dropAsEnd = true;  // plik krótszy niż w opisie
    b.check();
    CHECK(!b.install());
    CHECK(untouched(b) && b.controller.error() == UpdateError::kNetworkLost && b.port.aborts == 1);
  }
  {
    Board b;
    b.port.publish("def5678", 11);
    b.port.failEnd = true;
    b.check();
    CHECK(!b.install());
    CHECK(untouched(b) && b.controller.error() == UpdateError::kImage && b.port.aborts == 0 && b.port.activations == 0);
  }
}

TEST(akt_utrata_sieci_w_200_miejscach_zawsze_porzuca_zapis) {
  uint32_t seed = 12345;
  for (int i = 0; i < 200; ++i) {
    Board b;
    b.port.publish("def5678", 11);
    seed = seed * 1103515245u + 12345u;
    b.port.dropAt = (seed >> 8) % b.port.imageSize;
    b.port.dropAsEnd = i % 2 == 0;
    b.port.maxPerRead = 1 + (seed % 4096u) + 200u;
    b.check();
    CHECK(!b.install());
    CHECK(untouched(b));
    CHECK(b.controller.error() == UpdateError::kNetworkLost);
    CHECK(b.port.aborts == 1 && b.port.activations == 0);
  }
}

TEST(akt_przekroczenia_czasu_i_limit_calosci) {
  {
    Board b;
    b.port.publish("def5678", 11);
    b.port.timeoutsBeforeData = kOtaReadTimeouts - 1;  // chwilowe zacięcia są w porządku
    b.check();
    CHECK(b.install() && b.port.bootSwitched);
  }
  {
    Board b;
    b.port.publish("def5678", 11);
    b.port.timeoutsBeforeData = kOtaReadTimeouts;
    b.check();
    CHECK(!b.install());
    CHECK(untouched(b) && b.controller.error() == UpdateError::kTimeout);
  }
  {
    Board b;
    b.port.publish("def5678", 11);
    b.port.maxPerRead = 500;
    b.check();
    b.port.msPerRead = 20000;  // 40 kawałków po 20 s to ponad 5 minut
    CHECK(!b.install());
    CHECK(untouched(b) && b.controller.error() == UpdateError::kTimeout);
  }
}

TEST(akt_odmowy_przed_zapisem) {
  const auto refused = [](Board& b, UpdateError error) {
    CHECK(!b.drive());
    CHECK(untouched(b) && b.controller.error() == error && b.port.begins == 0 && b.port.peakInternalBytes == 0);
  };
  {
    Board b;
    b.port.publish("def5678", 11);
    b.check();
    CHECK(b.startInstall() == UpdateReply::kOk);
    b.port.block = kOtaMinInternalBlock - 1;
    refused(b, UpdateError::kMemory);
    std::string json;
    b.controller.jsonInto(json, b.port.now);
    CHECK(json.find("\"e\":\"pamiec\"") != std::string::npos && json.find("\"blok\":20") != std::string::npos);
  }
  {
    Board b;
    b.port.publish("def5678", 11);
    b.check();
    CHECK(b.startInstall() == UpdateReply::kOk);
    b.port.pending = true;  // sprawdzane drugi raz tuż przed zapisem
    refused(b, UpdateError::kPendingVerify);
  }
  {
    Board b;
    b.port.publish("def5678", 11);
    b.check();
    CHECK(b.startInstall() == UpdateReply::kOk);
    b.port.publish("fff9999", 12);  // wydanie zmieniło się po obejrzeniu przez telefon
    refused(b, UpdateError::kChanged);
  }
  {
    Board b;
    b.port.publish("def5678", 11);
    b.check();
    CHECK(b.startInstall() == UpdateReply::kOk);
    b.port.slot = b.port.imageSize - 1;
    refused(b, UpdateError::kTooBig);
  }
  {  // serwer nie oddaje pliku albo nie ma pamięci na bufor: też bez zapisu
    Board b;
    b.port.publish("def5678", 11);
    b.check();
    b.port.imageMissing = true;
    CHECK(!b.install());
    CHECK(untouched(b) && b.controller.error() == UpdateError::kServer && b.port.begins == 0);
  }
  {
    Board b;
    b.port.publish("def5678", 11);
    b.check();
    b.port.failBuffer = true;
    CHECK(!b.install());
    CHECK(untouched(b) && b.controller.error() == UpdateError::kMemory && b.port.begins == 0);
  }
  for (int which = 0; which < 3; ++which) {
    Board b;
    b.port.publish("def5678", 11);
    b.port.failBegin = which == 0;
    b.port.failWrite = which == 1;
    b.port.failActivate = which == 2;
    b.check();
    CHECK(!b.install());
    CHECK(untouched(b));
    CHECK(b.controller.error() == (which == 2 ? UpdateError::kActivate : UpdateError::kWrite));
  }
}

TEST(akt_przerwanie_przed_podjeciem_i_w_trakcie) {
  {
    Board b;
    b.port.publish("def5678", 11);
    b.check();
    CHECK(b.startInstall() == UpdateReply::kOk);
    CHECK(b.controller.requestCancel(b.port.now) == UpdateReply::kOk);
    CHECK(!b.drive());
    CHECK(untouched(b) && b.controller.error() == UpdateError::kCancelled && b.port.begins == 0);
  }
  {
    Board b;
    b.port.publish("def5678", 11);
    b.check();
    CHECK(b.startInstall() == UpdateReply::kOk);
    UpdateRun run(b.controller, b.port, kCurrent, "abc1234");
    CHECK(run.step());
    CHECK(run.step());
    CHECK(b.controller.requestCancel(b.port.now) == UpdateReply::kOk);
    CHECK(!run.step());
    CHECK(untouched(b) && b.controller.error() == UpdateError::kCancelled && b.port.aborts == 1);
  }
  {  // przebieg porzucony w połowie (np. koniec programu) też oddaje zapis i bufor
    Board b;
    b.port.publish("def5678", 11);
    b.check();
    CHECK(b.startInstall() == UpdateReply::kOk);
    {
      UpdateRun run(b.controller, b.port, kCurrent, "abc1234");
      CHECK(run.step());
    }
    CHECK(b.port.aborts == 1 && b.port.liveBuffers == 0 && !b.port.bootSwitched);
  }
}

TEST(akt_kod_60_sekund_trzy_proby_i_nie_trafia_do_telefonu) {
  Board b;
  b.port.publish("def5678", 11);
  b.check();
  UpdateController& c = b.controller;
  const int64_t t = b.port.now;
  CHECK(c.requestInstall(t, 11, "0000", false) == UpdateReply::kNoCode);
  CHECK(c.requestCode(t, 1234567, 12, false) == UpdateReply::kNoRelease);  // telefon widział co innego
  CHECK(c.requestCode(t, 1234567, 11, true) == UpdateReply::kPendingVerify);
  CHECK(c.requestCode(t, 1234567, 11, false) == UpdateReply::kOk);
  CHECK(std::strcmp(c.codeToShow(t), "4567") == 0 && c.codeSecondsLeft(t) == 60);
  std::string json;
  c.jsonInto(json, t);
  CHECK(json.find("4567") == std::string::npos && json.find("\"kodS\":60") != std::string::npos);
  CHECK(c.codeToShow(t + kOtaCodeValidMs)[0] == '\0');
  CHECK(c.requestInstall(t + kOtaCodeValidMs, 11, "4567", false) == UpdateReply::kNoCode);
  // Trzy błędne próby kasują kod i dają minutę przerwy; ponowna prośba nie zeruje licznika.
  const int64_t u = t + kOtaCodeValidMs;  // zegar tylko do przodu
  CHECK(c.requestCode(u, 42, 11, false) == UpdateReply::kOk && std::strcmp(c.codeToShow(u), "0042") == 0);
  CHECK(c.requestInstall(u, 11, "1111", false) == UpdateReply::kWrongCode);
  CHECK(c.requestCode(u, 9999, 11, false) == UpdateReply::kOk && std::strcmp(c.codeToShow(u), "0042") == 0);
  CHECK(c.requestInstall(u, 11, "2222", false) == UpdateReply::kWrongCode);
  CHECK(c.requestInstall(u, 11, "3333", false) == UpdateReply::kWrongCode);
  CHECK(c.codeToShow(u)[0] == '\0');
  CHECK(c.requestInstall(u, 11, "0042", false) == UpdateReply::kNoCode);
  CHECK(c.requestCode(u, 5, 11, false) == UpdateReply::kTooOften);
  CHECK(c.requestCode(u + kOtaCodeLockMs, 5, 11, false) == UpdateReply::kOk);
}

TEST(akt_limity_sprawdzania_i_instalacji) {
  Board b;
  b.port.publish("def5678", 11);
  UpdateController& c = b.controller;
  CHECK(c.requestCheck(1000) == UpdateReply::kOk);
  CHECK(c.requestCheck(1000) == UpdateReply::kBusy);
  b.drive();
  CHECK(c.requestCheck(1000 + kOtaCheckCooldownMs - 1) == UpdateReply::kTooOften);
  CHECK(c.requestCheck(1000 + kOtaCheckCooldownMs) == UpdateReply::kOk);
  b.drive();
  b.port.imageMissing = true;
  CHECK(!b.install());
  const int64_t failed = b.port.now;
  CHECK(c.requestCode(failed + kOtaFailCooldownMs - 100, 1, 11, false) == UpdateReply::kTooOften);
  CHECK(c.requestCode(failed + kOtaFailCooldownMs, 1, 11, false) == UpdateReply::kOk);
}

TEST(akt_polecenia_z_adresu_i_kody_odpowiedzi) {
  Board b;
  b.port.publish("def5678", 11);
  UpdateController& c = b.controller;
  UpdateReply reply = UpdateReply::kOk;
  CHECK(!applyUpdateCommand("c=jasniej", c, 1000, 1, false, reply));
  CHECK(!applyUpdateCommand("", c, 1000, 1, false, reply));
  CHECK(applyUpdateCommand("c=aktsprawdz", c, 1000, 1, false, reply) && reply == UpdateReply::kOk);
  b.drive();
  CHECK(applyUpdateCommand("c=aktkod&v=abc", c, 1000, 1, false, reply) && reply == UpdateReply::kBadCommand);
  CHECK(applyUpdateCommand("c=aktkod&v=11", c, 1000, 7, false, reply) && reply == UpdateReply::kOk);
  CHECK(applyUpdateCommand("c=aktinstaluj&v=11&kod=12", c, 1000, 1, false, reply) && reply == UpdateReply::kBadCommand);
  CHECK(applyUpdateCommand("c=aktinstaluj&v=11&kod=1111", c, 1000, 1, false, reply) && reply == UpdateReply::kWrongCode);
  CHECK(applyUpdateCommand("c=aktprzerwij", c, 1000, 1, false, reply) && reply == UpdateReply::kOk);
  CHECK(c.codeToShow(1000)[0] == '\0');
  const UpdateReply all[] = {UpdateReply::kOk,       UpdateReply::kBusy,   UpdateReply::kTooOften,  UpdateReply::kPendingVerify,
                             UpdateReply::kNoRelease, UpdateReply::kNoCode, UpdateReply::kWrongCode, UpdateReply::kBadCommand};
  for (const UpdateReply r : all) {
    CHECK(updateReplyHttp(r) < 500 && updateReplyHttp(r) != 401);  // 5xx strona ponawia, 401 to parowanie
    CHECK(updateReplyCode(r)[0] != '\0');
  }
}
