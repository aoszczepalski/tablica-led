#include "pliki_dodatkowe.h"

#include "civil_time.h"

namespace tablica {
namespace fw {

int minutesAfterDeferral(int deferralsInRow) { return deferralsInRow <= 1 ? 2 : deferralsInRow == 2 ? 5 : 10; }

FileResult classifyExtraResponse(int status, int rateRemaining) {
  if (status == 200) return FileResult::kNew;
  if (status == 304) return FileResult::kNotModified;
  if (status == 404) return FileResult::kMissing;
  if (status == 401) return FileResult::kDenied;
  if (status == 403 && rateRemaining != 0) return FileResult::kDenied;
  return FileResult::kError;
}

bool isAnswered(FileResult result) { return result == FileResult::kNew || result == FileResult::kNotModified; }

LoadVerdict judgeSpolki(std::string_view body, int64_t heldGeneratedMs, SpolkiData& fresh) {
  if (parseSpolki(body, fresh) != ParseStatus::kOk) return LoadVerdict::kBad;
  if (heldGeneratedMs != kNoTime && fresh.generatedMs != kNoTime && fresh.generatedMs < heldGeneratedMs) {
    return LoadVerdict::kStale;
  }
  return LoadVerdict::kAccepted;
}

LoadVerdict judgeCalendar(std::string_view body, int64_t heldGeneratedMs, CalendarData& fresh) {
  if (parseCalendar(body, fresh) != ParseStatus::kOk) return LoadVerdict::kBad;
  if (heldGeneratedMs != kNoTime && fresh.generatedMs != kNoTime && fresh.generatedMs < heldGeneratedMs) {
    return LoadVerdict::kStale;
  }
  return LoadVerdict::kAccepted;
}

LoadVerdict judgeHeat(std::string_view body, int64_t heldGeneratedMs, HeatBoards& fresh) {
  if (parseHeatBoards(body, fresh) != ParseStatus::kOk) return LoadVerdict::kBad;
  if (heldGeneratedMs != kNoTime && fresh.generatedMs != kNoTime && fresh.generatedMs < heldGeneratedMs) {
    return LoadVerdict::kStale;
  }
  return LoadVerdict::kAccepted;
}

namespace {

// Zamknięcie giełdy o minucie doby `minuteOfDay` w dniu `dayNumber` (dni od 1.01.1970, data w Warszawie).
int64_t closeOfDay(int64_t dayNumber, int minuteOfDay) {
  int y = 0, m = 0, d = 0;
  civilFromDays(dayNumber, y, m, d);
  return fromWarsaw(y, m, d, minuteOfDay / 60, minuteOfDay % 60);
}

bool tradingDay(int64_t closeMs) { return toWarsaw(closeMs).weekday < 5; }

int64_t warsawDayNumber(int64_t utcMs) {
  const LocalTime t = toWarsaw(utcMs);
  return daysFromCivil(t.year, t.month, t.day);
}

}  // namespace

bool spolkiPendingSlot(int64_t nowMs, int64_t heldGeneratedMs, SpolkiSlot& out) {
  const int64_t today = warsawDayNumber(nowMs);
  for (int delta = 0; delta >= -1; --delta) {
    for (int index = 1; index >= 0; --index) {
      const int64_t close = closeOfDay(today + delta, kSpolkiCloseMinutes[index]);
      if (!tradingDay(close)) continue;
      const int64_t start = close + kSpolkiFirstTryAfterCloseMin * kMinuteMs;
      if (start > nowMs) continue;
      if (heldGeneratedMs != kNoTime && heldGeneratedMs >= close) return false;  // najnowszy termin zaspokojony
      out.closeMs = close;
      out.startMs = start;
      return true;
    }
  }
  return false;
}

int64_t spolkiNextSlotStartMs(int64_t nowMs) {
  const int64_t today = warsawDayNumber(nowMs);
  for (int delta = 0; delta <= 8; ++delta) {
    for (int index = 0; index < 2; ++index) {
      const int64_t close = closeOfDay(today + delta, kSpolkiCloseMinutes[index]);
      if (!tradingDay(close)) continue;
      const int64_t start = close + kSpolkiFirstTryAfterCloseMin * kMinuteMs;
      if (start > nowMs) return start;
    }
  }
  return kNoTime;
}

int minutesToNextCalendarFetch(int regularMinutes, int64_t nowMs, const CalendarData* cal) {
  int minutes = regularMinutes;
  if (cal != nullptr) {
    for (const CalEvent& e : cal->events) {
      if (e.session || e.importance < kCalendarMinImportance || e.utcMs == kNoTime || e.actual[0] != '\0') continue;
      const int64_t start = e.utcMs - kCalendarLeadMin * kMinuteMs;
      const int64_t end = e.utcMs + kCalendarWindowMin * kMinuteMs;
      if (start <= nowMs && nowMs < end) {
        if (minutes > kCalendarWindowPollMin) minutes = kCalendarWindowPollMin;
      } else if (start > nowMs) {
        const int until = static_cast<int>((start - nowMs + kMinuteMs - 1) / kMinuteMs);
        if (until < minutes) minutes = until;
      }
    }
  }
  return minutes < 1 ? 1 : minutes;
}

// ---------- ExtraFilePlanner ----------

void ExtraFilePlanner::restored(ExtraFile file, int64_t generatedMs, uint32_t bytes) {
  FileFetchInfo& i = info_[static_cast<int>(file)];
  i.loaded = true;
  i.generatedMs = generatedMs;
  i.bytes = bytes;
}

bool ExtraFilePlanner::next(int64_t nowMs, ExtraFile& out) const {
  bool found = false;
  int64_t best = 0;
  for (int k = 0; k < kExtraFiles; ++k) {
    const FileFetchInfo& i = info_[k];
    if (disabled_[k]) continue;
    if (i.nextDueMs > nowMs) continue;
    if (!found || i.nextDueMs < best) {
      found = true;
      best = i.nextDueMs;
      out = static_cast<ExtraFile>(k);
    }
  }
  return found;
}

int64_t ExtraFilePlanner::nextDueMs() const {
  int64_t best = kNoTime;
  for (int k = 0; k < kExtraFiles; ++k) {
    if (disabled_[k]) continue;
    if (best == kNoTime || info_[k].nextDueMs < best) best = info_[k].nextDueMs;
  }
  return best;
}

void ExtraFilePlanner::setEnabled(ExtraFile file, bool enabled) {
  const int k = static_cast<int>(file);
  if (disabled_[k] == !enabled) return;
  disabled_[k] = !enabled;
  if (enabled) info_[k].nextDueMs = 0;
}

void ExtraFilePlanner::deferred(ExtraFile file, int64_t nowMs, uint32_t freeBytes, uint32_t largestBlock) {
  FileFetchInfo& i = info_[static_cast<int>(file)];
  i.lastResult = FileResult::kDeferredMemory;
  i.lastAttemptMs = nowMs;
  ++i.deferrals;
  ++i.deferralsInRow;
  i.deferFreeBytes = freeBytes;
  i.deferBlockBytes = largestBlock;
  i.nextDueMs = nowMs + minutesAfterDeferral(i.deferralsInRow) * kMinuteMs;
}

bool ExtraFilePlanner::settled(ExtraFile file) const {
  const FileFetchInfo& i = info_[static_cast<int>(file)];
  if (i.loaded) return true;
  return i.lastResult != FileResult::kNone && i.lastResult != FileResult::kDeferredMemory && i.lastResult != FileResult::kError;
}

void ExtraFilePlanner::answered(ExtraFile file, FileResult result, int status, uint32_t bytes, int64_t nowMs,
                                int64_t generatedMs, const CalendarData* cal) {
  FileFetchInfo& i = info_[static_cast<int>(file)];
  i.lastResult = result;
  i.lastAttemptMs = nowMs;
  i.status = status;
  i.deferralsInRow = 0;
  switch (result) {
    case FileResult::kNew:
      ++i.ok;
      i.lastAnswerMs = i.lastNewMs = nowMs;
      i.bytes = bytes;
      i.generatedMs = generatedMs;
      i.loaded = true;
      i.failures = 0;
      break;
    case FileResult::kNotModified:
      ++i.notModified;
      i.lastAnswerMs = nowMs;
      i.failures = 0;
      break;
    case FileResult::kBadFile:
    case FileResult::kStale:
      ++i.errors;
      i.lastAnswerMs = nowMs;
      i.bytes = bytes;
      ++i.failures;
      break;
    case FileResult::kMissing:
    case FileResult::kDenied:
      ++i.errors;
      break;
    case FileResult::kError:
      ++i.errors;
      ++i.failures;
      break;
    default:
      break;
  }
  i.nextDueMs = dueAfterAnswer(file, result, nowMs, cal);
}

int64_t ExtraFilePlanner::dueAfterAnswer(ExtraFile file, FileResult result, int64_t nowMs, const CalendarData* cal) {
  FileFetchInfo& i = info_[static_cast<int>(file)];
  const bool failed = result == FileResult::kError;
  if (file == ExtraFile::kCalendar) {
    if (result == FileResult::kMissing) return nowMs + kCalendarMissingMin * kMinuteMs;
    if (result == FileResult::kDenied) return nowMs + kCalendarRegularMin * kMinuteMs;
    if (failed || result == FileResult::kBadFile || result == FileResult::kStale) {
      return nowMs + minutesToNextFetch(FetchOutcome::kRetry, i.failures, kCalendarRegularMin) * kMinuteMs;
    }
    return nowMs + minutesToNextCalendarFetch(kCalendarRegularMin, nowMs, cal) * kMinuteMs;
  }
  if (file == ExtraFile::kHeat) {
    if (result == FileResult::kMissing || result == FileResult::kDenied) return nowMs + kHeatMissingMin * kMinuteMs;
    if (failed || result == FileResult::kBadFile || result == FileResult::kStale) {
      return nowMs + minutesToNextFetch(FetchOutcome::kRetry, i.failures, kHeatRetryMin) * kMinuteMs;
    }
    if (!i.loaded) return nowMs + kHeatNoFileMin * kMinuteMs;
    return nowMs + kHeatRegularMin * kMinuteMs;
  }
  // spolki.json
  if (result == FileResult::kMissing || result == FileResult::kDenied) return nowMs + kSpolkiMissingMin * kMinuteMs;
  if (failed) return nowMs + minutesToNextFetch(FetchOutcome::kRetry, i.failures, kSpolkiRetryMin) * kMinuteMs;
  if (!i.loaded) return nowMs + kSpolkiNoFileMin * kMinuteMs;  // serwer odpowiedział, ale tablica nie ma pliku
  SpolkiSlot slot;
  if (spolkiPendingSlot(nowMs, i.generatedMs, slot)) {
    if (i.slotStartMs != slot.startMs) {
      i.slotStartMs = slot.startMs;
      i.answersInSlot = 0;
    }
    ++i.answersInSlot;
    if (i.answersInSlot < kSpolkiMaxAnswersPerSlot) return nowMs + kSpolkiRetryMin * kMinuteMs;
  }
  const int64_t nextSlot = spolkiNextSlotStartMs(nowMs);
  return nextSlot == kNoTime ? nowMs + 24 * 60 * kMinuteMs : nextSlot;
}

// ---------- FetchQueue ----------

bool FetchQueue::next(int64_t nowMs, bool dataDue, FetchSource& out) const {
  if (busy_) return false;
  if (dataDue) {
    out = FetchSource::kData;
    return true;
  }
  ExtraFile file = ExtraFile::kSpolki;
  if (!extras_.next(nowMs, file)) return false;
  out = file == ExtraFile::kSpolki ? FetchSource::kSpolki : file == ExtraFile::kCalendar ? FetchSource::kCalendar : FetchSource::kHeat;
  return true;
}

bool FetchQueue::begin(FetchSource source) {
  if (busy_) {
    ++refused_;
    return false;
  }
  busy_ = true;
  current_ = source;
  ++started_;
  return true;
}

void FetchQueue::end(FetchSource source) {
  if (busy_ && current_ == source) busy_ = false;
}

}  // namespace fw
}  // namespace tablica
