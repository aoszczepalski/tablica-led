#include "aktualizacja.h"

#include <cstdio>
#include <cstring>

#include "json_reader.h"
#include "napis_zapis.h"  // queryValue, queryNumber

namespace tablica {
namespace fw {
namespace {

// Kopia tekstu do stałej tablicy: bez znaków sterujących, cudzysłowów i ukośników (idzie potem do JSON-a),
// za długi ucinany przed początkiem znaku UTF-8.
void copyText(char* out, size_t capacity, const std::string& in) {
  size_t n = 0;
  for (const char c : in) {
    const auto u = static_cast<unsigned char>(c);
    if (u < 0x20 || c == '"' || c == '\\') continue;
    if (n + 1 >= capacity) {
      if ((u & 0xC0) == 0x80) {  // ucięty w środku znaku: cofamy cały znak
        while (n > 0 && (static_cast<unsigned char>(out[n - 1]) & 0xC0) == 0x80) --n;
        if (n > 0) --n;
      }
      break;
    }
    out[n++] = c;
  }
  out[n] = '\0';
}

bool versionOk(const std::string& text) {
  if (text.empty() || text.size() >= sizeof ReleaseInfo().version) return false;
  for (const char c : text) {
    const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' ||
                    c == '_';
    if (!ok) return false;
  }
  return true;
}

class PortLock {
 public:
  explicit PortLock(UpdatePort& port) : port_(port) { port_.lock(); }
  ~PortLock() { port_.unlock(); }
  PortLock(const PortLock&) = delete;
  PortLock& operator=(const PortLock&) = delete;

 private:
  UpdatePort& port_;
};

}  // namespace

bool parseRelease(std::string_view json, ReleaseInfo& out) {
  out = ReleaseInfo();
  if (json.empty() || json.size() > kOtaReleaseTextMax) return false;
  bool haveVersion = false, haveNumber = false, haveSize = false, haveSha = false;
  JsonReader reader(json);
  const bool isObject = reader.object([&](std::string_view key) {
    std::string text;
    double value = 0;
    if (key == "wersja") {
      if (reader.string(text) && versionOk(text)) {
        copyText(out.version, sizeof out.version, text);
        haveVersion = true;
      }
    } else if (key == "numer") {
      if (reader.number(value)) haveNumber = buildNumberFromJson(value, out.number);
    } else if (key == "rozmiar") {
      if (reader.number(value) && value >= 1.0 && value <= static_cast<double>(kOtaMaxImageBytes) &&
          static_cast<double>(static_cast<uint32_t>(value)) == value) {
        out.size = static_cast<uint32_t>(value);
        haveSize = true;
      }
    } else if (key == "sha256") {
      if (reader.string(text)) haveSha = sha256FromHex(text.data(), text.size(), out.sha256);
    } else if (key == "czas") {
      if (reader.string(text)) copyText(out.date, sizeof out.date, text);
    } else if (key == "opis") {
      if (reader.string(text)) copyText(out.note, sizeof out.note, text);
    }
  });
  return isObject && reader.ok() && reader.atEnd() && haveVersion && haveNumber && haveSize && haveSha;
}

const char* updateErrorCode(UpdateError error) {
  switch (error) {
    case UpdateError::kNone: return "";
    case UpdateError::kNoNetwork: return "siec";
    case UpdateError::kNoRelease: return "brak_wydania";
    case UpdateError::kBadRelease: return "zly_opis";
    case UpdateError::kMemory: return "pamiec";
    case UpdateError::kPendingVerify: return "niepotwierdzona";
    case UpdateError::kNotNewer: return "nie_nowsza";
    case UpdateError::kChanged: return "zmienione";
    case UpdateError::kTooBig: return "za_duzy";
    case UpdateError::kServer: return "serwer";
    case UpdateError::kSize: return "rozmiar";
    case UpdateError::kNetworkLost: return "zerwane";
    case UpdateError::kTimeout: return "czas";
    case UpdateError::kWrite: return "zapis";
    case UpdateError::kSha: return "suma";
    case UpdateError::kImage: return "obraz";
    case UpdateError::kActivate: return "przelaczenie";
    case UpdateError::kCancelled: return "przerwane";
  }
  return "";
}

int updateReplyHttp(UpdateReply reply) {
  switch (reply) {
    case UpdateReply::kOk: return 200;
    case UpdateReply::kBusy: return 409;
    case UpdateReply::kTooOften: return 429;
    case UpdateReply::kPendingVerify: return 409;
    case UpdateReply::kNoRelease: return 409;
    case UpdateReply::kNoCode: return 410;
    case UpdateReply::kWrongCode: return 403;
    case UpdateReply::kBadCommand: return 400;
  }
  return 400;
}

const char* updateReplyCode(UpdateReply reply) {
  switch (reply) {
    case UpdateReply::kOk: return "ok";
    case UpdateReply::kBusy: return "zajete";
    case UpdateReply::kTooOften: return "za_czesto";
    case UpdateReply::kPendingVerify: return "niepotwierdzona";
    case UpdateReply::kNoRelease: return "brak_wydania";
    case UpdateReply::kNoCode: return "brak_kodu";
    case UpdateReply::kWrongCode: return "zly_kod";
    case UpdateReply::kBadCommand: return "zle_polecenie";
  }
  return "";
}

bool UpdateController::busy() const {
  switch (stage_) {
    case UpdateStage::kChecking:
    case UpdateStage::kPreparing:
    case UpdateStage::kDownloading:
    case UpdateStage::kWriting:
    case UpdateStage::kVerifying:
    case UpdateStage::kRestarting: return true;
    default: return false;
  }
}

bool UpdateController::blanking() const {
  return stage_ == UpdateStage::kWriting || stage_ == UpdateStage::kVerifying || stage_ == UpdateStage::kRestarting;
}

UpdateReply UpdateController::requestCheck(int64_t nowMs) {
  if (busy()) return UpdateReply::kBusy;
  if (nowMs < nextCheckMs_) return UpdateReply::kTooOften;
  nextCheckMs_ = nowMs + kOtaCheckCooldownMs;
  stage_ = UpdateStage::kChecking;
  error_ = UpdateError::kNone;
  job_ = UpdateJob::kCheck;
  releaseKnown_ = releaseNewer_ = false;
  percent_ = 0;
  codeUntilMs_ = 0;
  return UpdateReply::kOk;
}

UpdateReply UpdateController::requestCode(int64_t nowMs, uint32_t random, int64_t seenNumber, bool pendingVerify) {
  if (busy()) return UpdateReply::kBusy;
  if (pendingVerify) return UpdateReply::kPendingVerify;
  if (!releaseKnown_ || !releaseNewer_ || seenNumber != release_.number) return UpdateReply::kNoRelease;
  if (nowMs < nextInstallMs_ || nowMs < codeLockedUntilMs_) return UpdateReply::kTooOften;
  // Działający kod zostaje: kolejne prośby nie zerują licznika błędnych prób.
  if (nowMs < codeUntilMs_) return UpdateReply::kOk;
  std::snprintf(code_, sizeof code_, "%04u", static_cast<unsigned>(random % 10000u));
  codeUntilMs_ = nowMs + kOtaCodeValidMs;
  codeTries_ = 0;
  return UpdateReply::kOk;
}

UpdateReply UpdateController::requestInstall(int64_t nowMs, int64_t seenNumber, std::string_view code,
                                             bool pendingVerify) {
  if (busy()) return UpdateReply::kBusy;
  if (pendingVerify) return UpdateReply::kPendingVerify;
  if (!releaseKnown_ || !releaseNewer_ || seenNumber != release_.number) return UpdateReply::kNoRelease;
  if (nowMs < nextInstallMs_) return UpdateReply::kTooOften;
  if (nowMs >= codeUntilMs_) return UpdateReply::kNoCode;
  if (code != std::string_view(code_)) {
    if (++codeTries_ >= kOtaCodeTries) {
      codeUntilMs_ = 0;
      codeLockedUntilMs_ = nowMs + kOtaCodeLockMs;
    }
    return UpdateReply::kWrongCode;
  }
  codeUntilMs_ = 0;  // kod jednorazowy
  nextInstallMs_ = nowMs + kOtaInstallCooldownMs;
  seen_ = seenNumber;
  stage_ = UpdateStage::kPreparing;
  error_ = UpdateError::kNone;
  job_ = UpdateJob::kInstall;
  cancel_ = false;
  percent_ = 0;
  blockBytes_ = 0;
  return UpdateReply::kOk;
}

UpdateReply UpdateController::requestCancel(int64_t nowMs) {
  codeUntilMs_ = 0;
  if (stage_ == UpdateStage::kVerifying || stage_ == UpdateStage::kRestarting) return UpdateReply::kBusy;
  if (stage_ == UpdateStage::kPreparing && job_ == UpdateJob::kInstall) {  // jeszcze nikt tego nie podjął
    job_ = UpdateJob::kNone;
    fail(UpdateError::kCancelled, nowMs);
  } else if (stage_ == UpdateStage::kPreparing || stage_ == UpdateStage::kDownloading || stage_ == UpdateStage::kWriting) {
    cancel_ = true;
  }
  return UpdateReply::kOk;
}

const char* UpdateController::codeToShow(int64_t nowMs) const { return nowMs < codeUntilMs_ ? code_ : ""; }

int UpdateController::codeSecondsLeft(int64_t nowMs) const {
  return nowMs < codeUntilMs_ ? static_cast<int>((codeUntilMs_ - nowMs + 999) / 1000) : 0;
}

UpdateJob UpdateController::takeJob() {
  const UpdateJob job = job_;
  job_ = UpdateJob::kNone;
  return job;
}

void UpdateController::setRelease(const ReleaseInfo& release, bool newer) {
  release_ = release;
  releaseKnown_ = true;
  releaseNewer_ = newer;
}

void UpdateController::finishCheck(UpdateStage stage, UpdateError error) {
  stage_ = stage;
  error_ = error;
}

void UpdateController::fail(UpdateError error, int64_t nowMs) {
  stage_ = UpdateStage::kFailed;
  error_ = error;
  cancel_ = false;
  nextInstallMs_ = nowMs + kOtaFailCooldownMs;
}

void UpdateController::jsonInto(std::string& out, int64_t nowMs, bool simulated) const {
  out.clear();
  char part[200];
  const int64_t wait = nextInstallMs_ > nowMs && !busy() ? (nextInstallMs_ - nowMs + 999) / 1000 : 0;
  std::snprintf(part, sizeof part, "{\"s\":%d,\"e\":\"%s\",\"pct\":%d,\"kodS\":%d,\"za\":%d,\"blok\":%u,\"sym\":%d",
                static_cast<int>(stage_), updateErrorCode(error_), percent_, codeSecondsLeft(nowMs), static_cast<int>(wait),
                static_cast<unsigned>(blockBytes_ / 1024), simulated ? 1 : 0);
  out += part;
  if (releaseKnown_) {
    const uint8_t* h = release_.sha256;
    std::snprintf(part, sizeof part, ",\"w\":\"%s\",\"num\":%lld,\"roz\":%u,\"sha\":\"%02x%02x%02x...%02x%02x\",\"nowsza\":%d",
                  release_.version, static_cast<long long>(release_.number), static_cast<unsigned>(release_.size), h[0], h[1],
                  h[2], h[30], h[31], releaseNewer_ ? 1 : 0);
    out += part;
    std::snprintf(part, sizeof part, ",\"data\":\"%s\",\"opis\":\"%s\"", release_.date, release_.note);
    out += part;
  }
  out += '}';
}

// ---------- przebieg ----------

bool UpdateRun::step() {
  if (!active_) {
    UpdateJob job;
    {
      PortLock hold(port_);
      job = controller_.takeJob();
    }
    if (job == UpdateJob::kNone) return false;
    if (job == UpdateJob::kCheck) {
      runCheck();
      return false;
    }
    active_ = true;
    restartWanted_ = false;
    prepare();
  } else if (writing_ && done_ < release_.size) {
    chunk();
  } else {
    verify();
  }
  return active_;
}

VersionOrder UpdateRun::order(const ReleaseInfo& release) const {
  // Skrót commitu nie ma kolejności: decyduje numer wydania. Ten sam skrót to zawsze "bez zmian".
  if (std::strcmp(release.version, currentVersion_) == 0) return VersionOrder::kSame;
  return compareBuilds(currentNumber_, release.number);
}

UpdateError UpdateRun::readRelease(ReleaseInfo& out) {
  uint8_t* text = port_.allocate(kOtaReleaseTextMax + 1, false);
  if (text == nullptr) return UpdateError::kMemory;
  UpdateError result = UpdateError::kNone;
  int64_t length = 0;
  size_t got = 0;
  if (!port_.open(TABLICA_INSTALLER "wersja.json", length)) {
    result = UpdateError::kNoRelease;
  } else {
    int timeouts = 0;
    while (got <= kOtaReleaseTextMax) {
      const int n = port_.read(text + got, kOtaReleaseTextMax + 1 - got);
      if (n > 0) {
        got += static_cast<size_t>(n);
        continue;
      }
      if (n == UpdatePort::kReadTimeout && ++timeouts < kOtaReadTimeouts) continue;
      if (n < 0) result = UpdateError::kNoRelease;
      break;
    }
    if (result == UpdateError::kNone && length > 0 && static_cast<int64_t>(got) < length) result = UpdateError::kNoRelease;
  }
  port_.close();
  if (result == UpdateError::kNone && !parseRelease(std::string_view(reinterpret_cast<const char*>(text), got), out)) {
    result = UpdateError::kBadRelease;
  }
  port_.release(text);
  return result;
}

void UpdateRun::runCheck() {
  ReleaseInfo found;
  const UpdateError error = port_.online() ? readRelease(found) : UpdateError::kNoNetwork;
  PortLock hold(port_);
  if (error != UpdateError::kNone) {
    controller_.finishCheck(UpdateStage::kFailed, error);
    return;
  }
  const VersionOrder result = order(found);
  controller_.setRelease(found, result == VersionOrder::kNewer);
  if (result == VersionOrder::kNewer) controller_.finishCheck(UpdateStage::kAvailable, UpdateError::kNone);
  else if (result == VersionOrder::kSame) controller_.finishCheck(UpdateStage::kUpToDate, UpdateError::kNone);
  else if (result == VersionOrder::kOlder) controller_.finishCheck(UpdateStage::kOlder, UpdateError::kNone);
  else controller_.finishCheck(UpdateStage::kFailed, UpdateError::kBadRelease);
}

bool UpdateRun::cancelled() {
  PortLock hold(port_);
  return controller_.cancelRequested();
}

void UpdateRun::fail(UpdateError error) {
  cleanup();
  PortLock hold(port_);
  controller_.fail(error, port_.nowMs());
}

void UpdateRun::cleanup() {
  if (writing_) port_.otaAbort();
  writing_ = false;
  if (open_) port_.close();
  open_ = false;
  if (buffer_ != nullptr) port_.release(buffer_);
  buffer_ = nullptr;
  active_ = false;
}

// Warunki, opis wydania jeszcze raz, bufor, połączenie z plikiem i otwarcie zapisu.
void UpdateRun::prepare() {
  startedMs_ = port_.nowMs();
  done_ = 0;
  timeouts_ = 0;
  if (decideWrite(port_.pendingVerify()) != WriteVerdict::kAllowed) return fail(UpdateError::kPendingVerify);
  if (!port_.online()) return fail(UpdateError::kNoNetwork);
  const size_t block = port_.largestInternalBlock();
  if (block < kOtaMinInternalBlock) {
    {
      PortLock hold(port_);
      controller_.setMemoryBlock(block);
    }
    return fail(UpdateError::kMemory);
  }
  const UpdateError error = readRelease(release_);
  if (error != UpdateError::kNone) return fail(error);
  int64_t seen;
  {
    PortLock hold(port_);
    seen = controller_.seenNumber();
    controller_.setRelease(release_, order(release_) == VersionOrder::kNewer);
  }
  if (release_.number != seen) return fail(UpdateError::kChanged);
  // Z pilota nigdy starsza ani ta sama: powrót do starszej tylko w ustawieniach (BOOT) albo instalatorem przez kabel.
  if (decideInstall(order(release_), false) != InstallVerdict::kInstall) return fail(UpdateError::kNotNewer);
  if (release_.size > port_.slotBytes()) return fail(UpdateError::kTooBig);
  if (cancelled()) return fail(UpdateError::kCancelled);
  {
    PortLock hold(port_);
    controller_.setStage(UpdateStage::kDownloading);
  }
  buffer_ = port_.allocate(kOtaBufferBytes, true);
  if (buffer_ == nullptr) return fail(UpdateError::kMemory);
  int64_t length = 0;
  open_ = true;  // close() także po nieudanym otwarciu
  if (!port_.open(TABLICA_INSTALLER "tablica.ota.bin", length)) return fail(UpdateError::kServer);
  if (length > 0 && length != static_cast<int64_t>(release_.size)) return fail(UpdateError::kSize);
  if (!port_.otaBegin()) return fail(UpdateError::kWrite);
  writing_ = true;
  sha_.reset();
  PortLock hold(port_);
  controller_.setStage(UpdateStage::kWriting);
}

void UpdateRun::chunk() {
  if (cancelled()) return fail(UpdateError::kCancelled);
  if (port_.nowMs() - startedMs_ > kOtaTotalLimitMs) return fail(UpdateError::kTimeout);
  const size_t left = release_.size - done_;
  const int n = port_.read(buffer_, left < kOtaBufferBytes ? left : kOtaBufferBytes);
  if (n == UpdatePort::kReadTimeout) {
    if (++timeouts_ >= kOtaReadTimeouts) return fail(UpdateError::kTimeout);
    return;
  }
  // Błąd odczytu albo koniec odpowiedzi przed zapowiedzianym rozmiarem: połączenie zerwane.
  if (n <= 0) return fail(UpdateError::kNetworkLost);
  const auto bytes = static_cast<size_t>(n);
  if (bytes > left) return fail(UpdateError::kSize);
  timeouts_ = 0;
  sha_.update(buffer_, bytes);
  if (!port_.otaWrite(buffer_, bytes)) return fail(UpdateError::kWrite);
  done_ += static_cast<uint32_t>(bytes);
  PortLock hold(port_);
  controller_.setProgress(static_cast<int>(static_cast<uint64_t>(done_) * 100u / release_.size));
}

// Cały plik zapisany: suma, obraz, dopiero potem partycja startowa.
void UpdateRun::verify() {
  bool stop;
  {
    PortLock hold(port_);
    stop = controller_.cancelRequested();
    if (!stop) controller_.setStage(UpdateStage::kVerifying);  // od teraz przerwać się nie da
  }
  if (stop) return fail(UpdateError::kCancelled);
  uint8_t digest[kSha256Bytes] = {};
  sha_.finish(digest);
  if (std::memcmp(digest, release_.sha256, kSha256Bytes) != 0) return fail(UpdateError::kSha);
  writing_ = false;  // otaEnd zamyka zapis, także gdy obraz jest zły
  if (!port_.otaEnd()) return fail(UpdateError::kImage);
  if (!port_.otaActivate()) return fail(UpdateError::kActivate);
  cleanup();
  restartWanted_ = true;
  PortLock hold(port_);
  controller_.setStage(UpdateStage::kRestarting);
}

bool applyUpdateCommand(std::string_view query, UpdateController& controller, int64_t nowMs, uint32_t random,
                        bool pendingVerify, UpdateReply& reply) {
  char name[16] = {};
  if (queryValue(query, "c", name, sizeof name) < 0) return false;
  const std::string_view command(name);
  if (command != "aktsprawdz" && command != "aktkod" && command != "aktinstaluj" && command != "aktprzerwij") {
    return false;
  }
  long long number = 0;
  if (!queryNumber(query, "v", 0, number)) {
    reply = UpdateReply::kBadCommand;
  } else if (command == "aktsprawdz") {
    reply = controller.requestCheck(nowMs);
  } else if (command == "aktkod") {
    reply = controller.requestCode(nowMs, random, number, pendingVerify);
  } else if (command == "aktprzerwij") {
    reply = controller.requestCancel(nowMs);
  } else {
    char code[8] = {};
    if (queryValue(query, "kod", code, sizeof code) != 4) reply = UpdateReply::kBadCommand;
    else reply = controller.requestInstall(nowMs, number, code, pendingVerify);
  }
  return true;
}

}  // namespace fw
}  // namespace tablica
