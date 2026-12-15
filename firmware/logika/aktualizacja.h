#pragma once
// Aktualizacja programu z pilota (C2, docs/22_c2_aktualizacja_z_pilota.md): opis wydania, stan operacji, kod z tablicy,
// limity i przebieg pobrania z zapisem. Bez Arduino: sprzęt wchodzi przez UpdatePort (firmware/src/tablica/
// aktualizacja_sprzet.cpp), testy i symulator mają własne porty (tests/test_aktualizacja.cpp, sim/api.cpp).
//
// Zasady, których nie wolno obejść:
//  - pobieramy tylko z TABLICA_INSTALLER (ota_zasady.h); telefon nie wysyła pliku ani adresu,
//  - partycja startowa zmienia się wyłącznie po zgodnym rozmiarze, sumie SHA-256 i sprawdzeniu obrazu,
//  - każdy błąd i przerwanie kończy się otaAbort() i zwolnieniem bufora; działająca wersja zostaje aktywna,
//  - nic tu nie potwierdza wersji "do sprawdzenia" i nie skraca czasu do potwierdzenia.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "ota_zasady.h"
#include "sha256.h"

namespace tablica {
namespace fw {

constexpr size_t kOtaBufferBytes = 4096;              // jedyny bufor w pamięci wewnętrznej, tylko na czas instalacji
constexpr size_t kOtaMinInternalBlock = 21 * 1024;    // mniejszy największy blok: odmowa (próg niezmierzony na sprzęcie)
constexpr size_t kOtaReleaseTextMax = 1024;           // wersja.json większy od tego jest odrzucany
constexpr uint32_t kOtaMaxImageBytes = 0x330000;      // rozmiar slotu app0/app1 (firmware/partycje.csv)
constexpr int64_t kOtaCodeValidMs = 60 * 1000;
constexpr int kOtaCodeTries = 3;
constexpr int64_t kOtaCodeLockMs = 60 * 1000;         // przerwa po trzech błędnych kodach
constexpr int64_t kOtaCheckCooldownMs = 30 * 1000;
constexpr int64_t kOtaInstallCooldownMs = 10 * 60 * 1000;
constexpr int64_t kOtaFailCooldownMs = 2 * 60 * 1000;  // po nieudanej albo przerwanej instalacji
constexpr int kOtaReadTimeouts = 3;                    // kolejnych przekroczeń czasu odczytu
constexpr int64_t kOtaTotalLimitMs = 5 * 60 * 1000;    // cała instalacja
constexpr size_t kOtaNoteMax = 80;                     // opis wydania (bajty UTF-8)
constexpr size_t kOtaJsonCapacity = 2048;              // stały bufor GET /api/akt (od progu PSRAM, jeden blok)

// Opis wydania z wersja.json (firmware/wydanie.py). Stałe tablice: bez alokacji.
struct ReleaseInfo {
  char version[16] = {};
  int64_t number = 0;
  uint32_t size = 0;
  uint8_t sha256[kSha256Bytes] = {};
  char date[24] = {};
  char note[kOtaNoteMax + 1] = {};
};

// Wymagane: wersja, numer, rozmiar, sha256. Opcjonalne: czas, opis (za długi jest ucinany na granicy znaku).
// false: brak któregoś pola, złe wartości, uszkodzony albo za długi JSON; `out` jest wtedy nieistotny.
bool parseRelease(std::string_view json, ReleaseInfo& out);

enum class UpdateStage : uint8_t {
  kIdle, kChecking, kAvailable, kUpToDate, kOlder, kPreparing, kDownloading, kWriting, kVerifying, kRestarting, kFailed
};

enum class UpdateError : uint8_t {
  kNone, kNoNetwork, kNoRelease, kBadRelease, kMemory, kPendingVerify, kNotNewer, kChanged, kTooBig, kServer, kSize,
  kNetworkLost, kTimeout, kWrite, kSha, kImage, kActivate, kCancelled
};

// Krótka nazwa błędu dla strony i dziennika (pusta dla kNone).
const char* updateErrorCode(UpdateError error);

enum class UpdateReply : uint8_t { kOk, kBusy, kTooOften, kPendingVerify, kNoRelease, kNoCode, kWrongCode, kBadCommand };

int updateReplyHttp(UpdateReply reply);          // 200, 400, 403, 409, 410, 429 (nigdy 5xx: strona by ponawiała)
const char* updateReplyCode(UpdateReply reply);  // "ok", "zajete", ...

enum class UpdateJob : uint8_t { kNone, kCheck, kInstall };

// Stan operacji. Wszystkie wywołania pod jedną blokadą (UpdatePort::lock po stronie przebiegu). Bez alokacji.
class UpdateController {
 public:
  // ---- polecenia z telefonu ----
  UpdateReply requestCheck(int64_t nowMs);
  // Prosi o czterocyfrowy kod na panelu. seenNumber: numer wydania, który telefon pokazuje.
  UpdateReply requestCode(int64_t nowMs, uint32_t random, int64_t seenNumber, bool pendingVerify);
  UpdateReply requestInstall(int64_t nowMs, int64_t seenNumber, std::string_view code, bool pendingVerify);
  // Kasuje kod; przerywa instalację do chwili sprawdzania (potem nie ma odwrotu).
  UpdateReply requestCancel(int64_t nowMs);

  // Kod do pokazania na tablicy ("" gdy brak). Nigdy nie idzie do telefonu.
  const char* codeToShow(int64_t nowMs) const;
  int codeSecondsLeft(int64_t nowMs) const;

  // ---- przebieg ----
  bool hasJob() const { return job_ != UpdateJob::kNone; }
  UpdateJob job() const { return job_; }  // zlecenie jeszcze niepodjęte
  UpdateJob takeJob();
  void setStage(UpdateStage stage) { stage_ = stage; }
  void setProgress(int percent) { percent_ = percent; }
  void setRelease(const ReleaseInfo& release, bool newer);
  void finishCheck(UpdateStage stage, UpdateError error);
  void fail(UpdateError error, int64_t nowMs);
  bool cancelRequested() const { return cancel_; }
  void setMemoryBlock(size_t bytes) { blockBytes_ = static_cast<uint32_t>(bytes); }

  // ---- odczyt ----
  UpdateStage stage() const { return stage_; }
  UpdateError error() const { return error_; }
  int percent() const { return percent_; }
  int64_t seenNumber() const { return seen_; }
  const ReleaseInfo& release() const { return release_; }
  bool releaseKnown() const { return releaseKnown_; }
  bool busy() const;
  // Panele mają być wygaszone (zapis, sprawdzanie, restart).
  bool blanking() const;
  // Stan dla strony (GET /api/akt). `simulated`: symulator, strona pokazuje wtedy wyraźny opis.
  void jsonInto(std::string& out, int64_t nowMs, bool simulated = false) const;

 private:
  UpdateStage stage_ = UpdateStage::kIdle;
  UpdateError error_ = UpdateError::kNone;
  UpdateJob job_ = UpdateJob::kNone;
  ReleaseInfo release_;
  bool releaseKnown_ = false;
  bool releaseNewer_ = false;
  bool cancel_ = false;
  int percent_ = 0;
  uint32_t blockBytes_ = 0;
  int64_t seen_ = 0;
  char code_[5] = {};
  int64_t codeUntilMs_ = 0;
  int codeTries_ = 0;
  int64_t codeLockedUntilMs_ = 0;
  int64_t nextCheckMs_ = 0;
  int64_t nextInstallMs_ = 0;
};

// Sprzęt (albo atrapa). read(): liczba bajtów, 0 koniec odpowiedzi, kReadTimeout albo kReadError.
class UpdatePort {
 public:
  static constexpr int kReadTimeout = -1;
  static constexpr int kReadError = -2;

  virtual ~UpdatePort() = default;
  virtual void lock() {}
  virtual void unlock() {}
  virtual int64_t nowMs() = 0;
  virtual bool online() = 0;          // WiFi i zegar
  virtual bool pendingVerify() = 0;   // działająca wersja czeka na potwierdzenie
  virtual size_t largestInternalBlock() = 0;
  virtual uint8_t* allocate(size_t bytes, bool internal) = 0;
  virtual void release(uint8_t* buffer) = 0;
  // true tylko dla odpowiedzi 200; contentLength <= 0: nieznana.
  virtual bool open(const char* url, int64_t& contentLength) = 0;
  virtual int read(uint8_t* dst, size_t capacity) = 0;
  virtual void close() = 0;
  virtual uint32_t slotBytes() = 0;   // rozmiar nieaktywnego slotu, 0: nie ma
  virtual bool otaBegin() = 0;
  virtual bool otaWrite(const uint8_t* data, size_t size) = 0;
  virtual bool otaEnd() = 0;          // sprawdzenie obrazu; po wywołaniu (też nieudanym) nie wołać otaAbort
  virtual void otaAbort() = 0;
  virtual bool otaActivate() = 0;     // ustawia partycję startową: jedyny punkt bez powrotu
};

// Przebieg w krokach: tablica woła step() w pętli w zadaniu pobierania, symulator po jednym kroku na zapytanie.
class UpdateRun {
 public:
  UpdateRun(UpdateController& controller, UpdatePort& port, int64_t currentNumber, const char* currentVersion)
      : controller_(controller), port_(port), currentNumber_(currentNumber), currentVersion_(currentVersion) {}
  ~UpdateRun() { cleanup(); }
  UpdateRun(const UpdateRun&) = delete;
  UpdateRun& operator=(const UpdateRun&) = delete;

  // Jeden krok. true: jest dalszy ciąg tej operacji.
  bool step();
  // Po udanej instalacji: partycja startowa ustawiona, trzeba restartu.
  bool restartWanted() const { return restartWanted_; }
  bool active() const { return active_; }

 private:
  void runCheck();
  void prepare();
  void chunk();
  void verify();
  void fail(UpdateError error);
  void cleanup();
  UpdateError readRelease(ReleaseInfo& out);
  VersionOrder order(const ReleaseInfo& release) const;
  bool cancelled();

  UpdateController& controller_;
  UpdatePort& port_;
  int64_t currentNumber_;
  const char* currentVersion_;
  ReleaseInfo release_;
  Sha256 sha_;
  uint8_t* buffer_ = nullptr;
  bool open_ = false;
  bool writing_ = false;
  bool active_ = false;
  bool restartWanted_ = false;
  uint32_t done_ = 0;
  int timeouts_ = 0;
  int64_t startedMs_ = 0;
};

// Polecenie z adresu /api/polecenie (c=aktsprawdz, aktkod&v=N, aktinstaluj&v=N&kod=NNNN, aktprzerwij).
// false: to nie jest polecenie aktualizacji. Wołać pod blokadą stanu.
bool applyUpdateCommand(std::string_view query, UpdateController& controller, int64_t nowMs, uint32_t random,
                        bool pendingVerify, UpdateReply& reply);

}  // namespace fw
}  // namespace tablica
