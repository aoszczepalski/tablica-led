// Pobieranie spolki.json i kalendarz.json (firmware/logika/pliki_dodatkowe): kolejka bez równoległych połączeń,
// zgoda według pamięci, harmonogram, 304, plik uszkodzony i stary. Sprzętu tu nie ma: sieć udaje test.
#include <fstream>
#include <iterator>
#include <string>

#include "civil_time.h"
#include "data_model.h"
#include "pliki_dodatkowe.h"
#include "screen_choice.h"
#include "settings.h"
#include "testing.h"

using namespace tablica;
using namespace tablica::fw;

namespace {

std::string readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

constexpr int64_t kMin = kMinuteMs;

// Kalendarz z jednym zdarzeniem ważności 3 o podanej godzinie UTC i opcjonalnym wynikiem.
std::string calendarJson(const char* utc, const char* actual) {
  std::string json = "{\"wersja\":1,\"wygenerowano_utc\":\"2026-12-10T08:00:00Z\",\"zdarzenia\":[{\"id\":\"x\",\"kraj\":\"US\","
                     "\"etykieta\":\"CPI\",\"waznosc\":3,\"rodzaj\":\"dane\",\"dzien\":\"2026-12-10\",\"utc\":\"";
  json += utc;
  json += "\",\"godzina_status\":\"potwierdzona\",\"pop\":\"+0.3\"";
  if (actual[0] != '\0') json += std::string(",\"wyn\":\"") + actual + "\"";
  json += "}]}";
  return json;
}

}  // namespace

TEST(pliki_dodatkowe_klasyfikacja_odpowiedzi) {
  CHECK(classifyExtraResponse(200, -1) == FileResult::kNew);
  CHECK(classifyExtraResponse(304, -1) == FileResult::kNotModified);
  CHECK(classifyExtraResponse(404, -1) == FileResult::kMissing);  // inaczej niż dane.json: pliku jeszcze nie ma
  CHECK(classifyExtraResponse(401, -1) == FileResult::kDenied);
  CHECK(classifyExtraResponse(403, 4000) == FileResult::kDenied);
  CHECK(classifyExtraResponse(403, 0) == FileResult::kError);  // limit zapytań
  CHECK(classifyExtraResponse(500, -1) == FileResult::kError);
  CHECK(classifyExtraResponse(-1, -1) == FileResult::kError);
  CHECK(classifyExtraResponse(0, -1) == FileResult::kError);
}

TEST(pliki_dodatkowe_zgoda_wedlug_realnego_kosztu_polaczenia) {
  // Progi wynikaja z pomiaru: koszt polaczenia 11 KB, blok w trakcie 9 KB (pliki_dodatkowe.h).
  CHECK(kExtraConnectCostInternal == 11 * 1024 && kExtraConnectBlockDuring == 9 * 1024);
  CHECK(kExtraMinFreeInternal == 26 * 1024 && kExtraMinBlockInternal == 16 * 1024);
  CHECK(kExtraMinFreeInternal >= 2 * kExtraConnectCostInternal);                       // co najmniej dwukrotny koszt
  CHECK(kExtraMinFreeInternal - kExtraConnectCostInternal >= 15 * 1024);               // zostaje 15 KB po zestawieniu
  CHECK(kExtraMinBlockInternal > kExtraConnectBlockDuring);                            // blok z zapasem nad zmierzonym
  CHECK(extraMemoryAllowsConnect(26 * 1024, 16 * 1024));
  CHECK(!extraMemoryAllowsConnect(26 * 1024 - 1, 16 * 1024));
  CHECK(!extraMemoryAllowsConnect(26 * 1024, 16 * 1024 - 1));
  CHECK(!extraMemoryAllowsConnect(0, 0));
  // Stan z tablicy po kilku godzinach (diagnostyka 6.12.2026): wolne 31 KB, blok 21-22 KB. Dane.json pobieral sie
  // poprawnie, a kalendarz byl odkladany 15 razy. Teraz idzie.
  CHECK(extraMemoryAllowsConnect(31 * 1024, 21 * 1024));
  CHECK(extraMemoryAllowsConnect(31 * 1024, 22 * 1024));
  CHECK(extraMemoryAllowsConnect(30 * 1024, 20 * 1024));  // i stan "po pobraniu" 31 KB, blok 20 KB
  // Nadal odmowa, gdy naprawde brakuje: blok 9 KB (jak w trakcie polaczenia) albo wolne 20 KB.
  CHECK(!extraMemoryAllowsConnect(31 * 1024, 9 * 1024));
  CHECK(!extraMemoryAllowsConnect(20 * 1024, 20 * 1024));
  CHECK(minutesAfterDeferral(1) == 2 && minutesAfterDeferral(2) == 5 && minutesAfterDeferral(3) == 10 &&
        minutesAfterDeferral(50) == 10);
}

TEST(pliki_dodatkowe_brak_pliku_404_to_nie_brak_dostepu) {
  ExtraFilePlanner p;
  const int64_t now = fromWarsaw(2026, 12, 7, 12, 0);
  CHECK(!p.settled(ExtraFile::kSpolki));
  p.answered(ExtraFile::kSpolki, FileResult::kMissing, 404, 0, now, kNoTime, nullptr);
  const FileFetchInfo& i = p.info(ExtraFile::kSpolki);
  CHECK(i.lastResult == FileResult::kMissing && !i.loaded && i.failures == 0);
  CHECK(i.nextDueMs == now + kSpolkiMissingMin * kMin);
  CHECK(p.settled(ExtraFile::kSpolki));
  // Ekran: bez pliku przycisk jest nieaktywny z powodem "brak danych", a przed odpowiedzią serwera "czekam".
  BoardData board;
  const Settings s = sanitized(Settings());
  const int wig = choiceIndexFromId("omowienia.wig20"), cal = choiceIndexFromId("kalendarz.dzien");
  ChoiceAvailability a = choiceAvailability(board, true, true, false);
  CHECK(choiceStatus(wig, s, a) == ChoiceStatus::kNoData);
  CHECK(choiceStatus(cal, s, a) == ChoiceStatus::kWaiting);
  a = choiceAvailability(board, true, false, true);
  CHECK(choiceStatus(wig, s, a) == ChoiceStatus::kWaiting);
  CHECK(choiceStatus(cal, s, a) == ChoiceStatus::kNoData);
}

TEST(pliki_dodatkowe_plik_uszkodzony_nie_zastepuje_dobrego) {
  const std::string good = readFile("mock/spolki.json");
  CHECK(good.size() > 4000 && good.size() < 8 * 1024);
  SpolkiData held;
  CHECK(judgeSpolki(good, kNoTime, held) == LoadVerdict::kAccepted);
  const std::size_t wigCount = held.wig20.items.size();
  CHECK(wigCount == 20 && held.mag7.items.size() == 7);
  SpolkiData fresh;
  CHECK(judgeSpolki(good.substr(0, good.size() / 2), held.generatedMs, fresh) == LoadVerdict::kBad);  // ucięty
  CHECK(judgeSpolki("", held.generatedMs, fresh) == LoadVerdict::kBad);
  CHECK(judgeSpolki("<html>blad</html>", held.generatedMs, fresh) == LoadVerdict::kBad);
  CHECK(judgeSpolki("{\"wersja\":2,\"wig20\":{\"spolki\":[]}}", held.generatedMs, fresh) == LoadVerdict::kBad);
  CHECK(judgeSpolki("{\"wersja\":1}", held.generatedMs, fresh) == LoadVerdict::kBad);  // żadnej pozycji
  CHECK(held.wig20.items.size() == wigCount);  // stary plik nietknięty

  const std::string goodCal = readFile("mock/kalendarz.json");
  CHECK(goodCal.size() > 4000 && goodCal.size() < 8 * 1024);
  CalendarData cal;
  CHECK(judgeCalendar(goodCal, kNoTime, cal) == LoadVerdict::kAccepted);
  const std::size_t events = cal.events.size();
  CHECK(events > 20);
  CalendarData freshCal;
  CHECK(judgeCalendar(goodCal.substr(0, 700), cal.generatedMs, freshCal) == LoadVerdict::kBad);
  CHECK(judgeCalendar("{\"wersja\":3,\"zdarzenia\":[]}", cal.generatedMs, freshCal) == LoadVerdict::kBad);
  CHECK(judgeCalendar("[]", cal.generatedMs, freshCal) == LoadVerdict::kBad);
  CHECK(cal.events.size() == events);
}

TEST(pliki_dodatkowe_plik_stary_nie_zastepuje_nowszego_a_swiezosc_szarzeje_i_zolknie) {
  const std::string text = readFile("mock/spolki.json");
  SpolkiData held;
  CHECK(judgeSpolki(text, kNoTime, held) == LoadVerdict::kAccepted);
  // Plik wygenerowany wcześniej niż ten, który tablica ma (zapóźniona kopia): odrzucony.
  SpolkiData fresh;
  CHECK(judgeSpolki(text, held.generatedMs + 60000, fresh) == LoadVerdict::kStale);
  // Ten sam albo nowszy: przyjęty.
  CHECK(judgeSpolki(text, held.generatedMs, fresh) == LoadVerdict::kAccepted);
  CHECK(judgeSpolki(text, held.generatedMs - 60000, fresh) == LoadVerdict::kAccepted);
  // Kalendarz tak samo.
  CalendarData cal, freshCal;
  const std::string calText = readFile("mock/kalendarz.json");
  CHECK(judgeCalendar(calText, kNoTime, cal) == LoadVerdict::kAccepted);
  CHECK(judgeCalendar(calText, cal.generatedMs + 1000, freshCal) == LoadVerdict::kStale);
  CHECK(judgeCalendar(calText, cal.generatedMs, freshCal) == LoadVerdict::kAccepted);

  // Dobry, ale coraz starszy plik: kurs szarzeje po zamknięciu następnej sesji i żółknie po drugiej (z pól pliku).
  const SpolkaPosition& pko = held.wig20.items[0];
  CHECK(spolkiFreshness(pko, fromWarsaw(2026, 12, 5, 12, 0)) == 0);   // sobota po piątkowej sesji
  CHECK(spolkiFreshness(pko, fromWarsaw(2026, 12, 7, 18, 0)) == 1);   // poniedziałek po zamknięciu GPW
  CHECK(spolkiFreshness(pko, fromWarsaw(2026, 12, 8, 18, 0)) == 2);   // wtorek po zamknięciu GPW
  // Plik zostaje na ekranie także po tygodniu bez odświeżenia (nic go nie kasuje, tylko żółknie).
  CHECK(spolkiFreshness(pko, fromWarsaw(2026, 12, 14, 12, 0)) == 2);
}

TEST(pliki_dodatkowe_brak_pamieci_odklada_bez_polaczenia_i_bez_utraty_pliku) {
  FetchQueue q;
  ExtraFilePlanner& p = q.extras();
  p.setEnabled(ExtraFile::kHeat, false);  // heat mapy wyłączone (domyślne ustawienie): nie biorą udziału w kolejce
  p.restored(ExtraFile::kSpolki, fromWarsaw(2026, 12, 4, 22, 5), 5719);
  int64_t now = fromWarsaw(2026, 12, 7, 12, 0);
  int connections = 0;
  const uint32_t lowFree = 30 * 1024, lowBlock = 14 * 1024;
  int rounds = 0;
  int64_t spacing[4] = {};
  int64_t last = now;
  for (; rounds < 4; ++rounds) {
    FetchSource src = FetchSource::kData;
    CHECK(q.next(now, false, src));
    CHECK(src == FetchSource::kSpolki);
    CHECK(q.begin(src));
    // Zgoda sprawdzana po zajęciu miejsca, tuż przed połączeniem.
    if (extraMemoryAllowsConnect(lowFree, lowBlock)) ++connections;
    else q.extras().deferred(ExtraFile::kSpolki, now, lowFree, lowBlock);
    q.end(src);
    spacing[rounds] = p.info(ExtraFile::kSpolki).nextDueMs - now;
    CHECK(!q.next(now, false, src) || src != FetchSource::kSpolki);
    last = p.info(ExtraFile::kSpolki).nextDueMs;
    now = last;
    // kalendarz nie ma pliku ani terminu w przyszłości: też do wzięcia, ale go pomijamy w tym teście
    p.answered(ExtraFile::kCalendar, FileResult::kMissing, 404, 0, now, kNoTime, nullptr);
  }
  CHECK(connections == 0);  // brak pamięci: ani jednego połączenia
  CHECK(spacing[0] == 2 * kMin && spacing[1] == 5 * kMin && spacing[2] == 10 * kMin && spacing[3] == 10 * kMin);
  const FileFetchInfo& i = p.info(ExtraFile::kSpolki);
  CHECK(i.lastResult == FileResult::kDeferredMemory && i.deferrals == 4 && i.failures == 0);
  CHECK(i.deferFreeBytes == lowFree && i.deferBlockBytes == lowBlock);
  CHECK(i.loaded && i.generatedMs == fromWarsaw(2026, 12, 4, 22, 5));  // stary plik zostaje
  // Pamięć wraca: połączenie dochodzi do skutku, licznik kolejnych odłożeń zeruje się.
  CHECK(extraMemoryAllowsConnect(48 * 1024, 30 * 1024));
  p.answered(ExtraFile::kSpolki, FileResult::kNotModified, 304, 0, now, i.generatedMs, nullptr);
  CHECK(p.info(ExtraFile::kSpolki).deferralsInRow == 0 && p.info(ExtraFile::kSpolki).deferrals == 4);
}

TEST(pliki_dodatkowe_przy_realnym_stanie_pamieci_nie_ma_odkladania) {
  // Realny stan z diagnostyki 6.12.2026 (wolne 31 KB, blok 21-22 KB): zadne z pietnastu kolejnych pytan o kalendarz
  // nie jest odkladane.
  FetchQueue q;
  ExtraFilePlanner& p = q.extras();
  p.setEnabled(ExtraFile::kHeat, false);
  p.setEnabled(ExtraFile::kSpolki, false);
  int64_t now = fromWarsaw(2026, 12, 6, 19, 0);
  int connections = 0;
  for (int round = 0; round < 15; ++round) {
    FetchSource src = FetchSource::kData;
    CHECK(q.next(now, false, src));
    CHECK(src == FetchSource::kCalendar);
    CHECK(q.begin(src));
    const uint32_t freeNow = static_cast<uint32_t>(31 - round % 2) * 1024, block = static_cast<uint32_t>(21 + round % 2) * 1024;
    if (extraMemoryAllowsConnect(freeNow, block)) {
      ++connections;
      p.answered(ExtraFile::kCalendar, FileResult::kNotModified, 304, 0, now, kNoTime, nullptr);
    } else {
      p.deferred(ExtraFile::kCalendar, now, freeNow, block);
    }
    q.end(src);
    now = p.info(ExtraFile::kCalendar).nextDueMs;
  }
  CHECK(connections == 15);
  CHECK(p.info(ExtraFile::kCalendar).deferrals == 0 && p.info(ExtraFile::kCalendar).deferralsInRow == 0);
}

TEST(pliki_dodatkowe_kolejnosc_polaczen_nigdy_rownolegle) {
  FetchQueue q;
  const int64_t now = fromWarsaw(2026, 12, 7, 18, 0);
  int inFlight = 0, maxInFlight = 0;
  FetchSource order[8] = {};
  int count = 0;
  bool dataDue = true;
  FetchSource src = FetchSource::kData;
  // Wszystkie cztery źródła mają termin naraz (start tablicy): najpierw dane, potem spolki, kalendarz, heat mapy.
  while (q.next(now, dataDue, src) && count < 8) {
    CHECK(q.begin(src));
    ++inFlight;
    maxInFlight = inFlight > maxInFlight ? inFlight : maxInFlight;
    CHECK(q.busy());
    // Podczas trwającego połączenia nic nowego nie ruszy, a próba otwarcia drugiego jest odmówiona.
    FetchSource other = FetchSource::kData;
    CHECK(!q.next(now, true, other));
    CHECK(!q.begin(FetchSource::kCalendar));
    order[count++] = src;
    if (src == FetchSource::kData) dataDue = false;
    else if (src == FetchSource::kSpolki) q.extras().answered(ExtraFile::kSpolki, FileResult::kNotModified, 304, 0, now, kNoTime, nullptr);
    else if (src == FetchSource::kCalendar) q.extras().answered(ExtraFile::kCalendar, FileResult::kNotModified, 304, 0, now, kNoTime, nullptr);
    else q.extras().answered(ExtraFile::kHeat, FileResult::kNotModified, 304, 0, now, kNoTime, nullptr);
    --inFlight;
    q.end(src);
  }
  CHECK(count == 4);
  CHECK(order[0] == FetchSource::kData && order[1] == FetchSource::kSpolki && order[2] == FetchSource::kCalendar &&
        order[3] == FetchSource::kHeat);
  CHECK(maxInFlight == 1);
  CHECK(q.started() == 4 && q.refused() == 4 * 1);  // po jednej odmowie begin() w każdej turze
  CHECK(!q.next(now, false, src));                  // nic więcej do zrobienia
  // end() cudzego źródła nie zwalnia miejsca.
  CHECK(q.begin(FetchSource::kData));
  q.end(FetchSource::kSpolki);
  CHECK(q.busy());
  q.end(FetchSource::kData);
  CHECK(!q.busy());
}

TEST(pliki_dodatkowe_spolki_dwa_razy_na_dobe_i_ponowienie) {
  // Piątek 4.12: terminy 17:35 (po GPW 17:05) i 22:30 (po USA 22:00). Tablica ma plik z czwartku wieczorem.
  const int64_t thu = fromWarsaw(2026, 12, 3, 22, 10);
  SpolkiSlot slot;
  CHECK(!spolkiPendingSlot(fromWarsaw(2026, 12, 4, 17, 0), thu, slot));   // przed terminem nic do roboty
  CHECK(spolkiPendingSlot(fromWarsaw(2026, 12, 4, 17, 36), thu, slot));
  CHECK(slot.closeMs == fromWarsaw(2026, 12, 4, 17, 5) && slot.startMs == fromWarsaw(2026, 12, 4, 17, 35));
  CHECK(spolkiNextSlotStartMs(fromWarsaw(2026, 12, 4, 17, 36)) == fromWarsaw(2026, 12, 4, 22, 30));
  // Po plikach z 17:20 pierwszy termin jest zaspokojony, drugi dopiero się zacznie.
  const int64_t fri = fromWarsaw(2026, 12, 4, 17, 20);
  CHECK(!spolkiPendingSlot(fromWarsaw(2026, 12, 4, 20, 0), fri, slot));
  CHECK(spolkiPendingSlot(fromWarsaw(2026, 12, 4, 22, 31), fri, slot) && slot.closeMs == fromWarsaw(2026, 12, 4, 22, 0));
  // Piątkowy plik z 22:10 zaspokaja wszystko do poniedziałku, termin po weekendzie to poniedziałek 17:35.
  const int64_t friNight = fromWarsaw(2026, 12, 4, 22, 10);
  CHECK(!spolkiPendingSlot(fromWarsaw(2026, 12, 5, 12, 0), friNight, slot));
  CHECK(!spolkiPendingSlot(fromWarsaw(2026, 12, 6, 23, 0), friNight, slot));
  CHECK(spolkiNextSlotStartMs(fromWarsaw(2026, 12, 5, 12, 0)) == fromWarsaw(2026, 12, 7, 17, 35));

  // Dwa terminy na dobę: licznik wyjść z kolejki w ciągu doby roboczej, plik nigdy nie dociera (serwer odpowiada 304).
  ExtraFilePlanner p;
  p.setEnabled(ExtraFile::kHeat, false);
  p.restored(ExtraFile::kSpolki, thu, 5700);
  p.answered(ExtraFile::kCalendar, FileResult::kNotModified, 304, 0, fromWarsaw(2026, 12, 4, 0, 0), kNoTime, nullptr);
  int fetches = 0;
  int64_t firstAfterSlot1 = kNoTime, firstAfterSlot2 = kNoTime;
  for (int64_t t = fromWarsaw(2026, 12, 4, 0, 1); t < fromWarsaw(2026, 12, 5, 3, 0); t += kMin) {
    ExtraFile f = ExtraFile::kSpolki;
    if (!p.next(t, f) || f != ExtraFile::kSpolki) {
      // kalendarz nie jest przedmiotem tego testu: odsuwamy go
      if (p.next(t, f)) p.answered(ExtraFile::kCalendar, FileResult::kNotModified, 304, 0, t, kNoTime, nullptr);
      continue;
    }
    if (t < fromWarsaw(2026, 12, 4, 17, 35) && fetches == 0) {
      // pierwsze wyjście po starcie: tablica z restored() sprawdza od razu (jednorazowo), plik bez zmian
      p.answered(ExtraFile::kSpolki, FileResult::kNotModified, 304, 0, t, thu, nullptr);
      continue;
    }
    ++fetches;
    if (t >= fromWarsaw(2026, 12, 4, 22, 30)) {
      if (firstAfterSlot2 == kNoTime) firstAfterSlot2 = t;
    } else if (firstAfterSlot1 == kNoTime) {
      firstAfterSlot1 = t;
    }
    p.answered(ExtraFile::kSpolki, FileResult::kNotModified, 304, 0, t, thu, nullptr);  // dane jeszcze nie przyszły
  }
  CHECK(firstAfterSlot1 == fromWarsaw(2026, 12, 4, 17, 35));
  CHECK(firstAfterSlot2 == fromWarsaw(2026, 12, 4, 22, 30));
  // Ponowienie co 20 minut, nie więcej niż 6 odpowiedzi na termin: dwa terminy to najwyżej 12 pytań na dobę.
  CHECK(fetches == 2 * kSpolkiMaxAnswersPerSlot);

  // Plik przychodzi w trakcie ponawiania: termin zaspokojony, następne pytanie dopiero w kolejnym terminie.
  ExtraFilePlanner q;
  q.restored(ExtraFile::kSpolki, thu, 5700);
  const int64_t t1 = fromWarsaw(2026, 12, 4, 17, 55);
  q.answered(ExtraFile::kSpolki, FileResult::kNotModified, 304, 0, t1, thu, nullptr);
  CHECK(q.info(ExtraFile::kSpolki).nextDueMs == t1 + kSpolkiRetryMin * kMin);
  const int64_t t2 = t1 + kSpolkiRetryMin * kMin;
  q.answered(ExtraFile::kSpolki, FileResult::kNew, 200, 5900, t2, fromWarsaw(2026, 12, 4, 18, 0), nullptr);
  CHECK(q.info(ExtraFile::kSpolki).nextDueMs == fromWarsaw(2026, 12, 4, 22, 30));
  CHECK(q.info(ExtraFile::kSpolki).bytes == 5900 && q.info(ExtraFile::kSpolki).loaded);
}

TEST(pliki_dodatkowe_blad_sieci_ponawia_szybko_potem_zwykle) {
  ExtraFilePlanner p;
  int64_t now = fromWarsaw(2026, 12, 7, 18, 0);
  const int expected[] = {2, 5, 10, 10};
  for (int k = 0; k < 4; ++k) {
    p.answered(ExtraFile::kCalendar, FileResult::kError, -1, 0, now, kNoTime, nullptr);
    const int64_t due = p.info(ExtraFile::kCalendar).nextDueMs;
    // kalendarz: szybkie ponowienia 2, 5, 10, potem zwykły odstęp 45 minut
    CHECK(due - now == (k < 3 ? expected[k] : kCalendarRegularMin) * kMin);
    now = due;
  }
  CHECK(p.info(ExtraFile::kCalendar).failures == 4 && p.info(ExtraFile::kCalendar).errors == 4);
  // Po sukcesie błędy się zerują.
  p.answered(ExtraFile::kCalendar, FileResult::kNotModified, 304, 0, now, kNoTime, nullptr);
  CHECK(p.info(ExtraFile::kCalendar).failures == 0 && p.info(ExtraFile::kCalendar).notModified == 1);
  // Spolki bez pliku po odpowiedzi 200 z plikiem zepsutym: ponowienie za 30 minut, nic nie zostaje wczytane.
  p.answered(ExtraFile::kSpolki, FileResult::kBadFile, 200, 900, now, kNoTime, nullptr);
  CHECK(!p.info(ExtraFile::kSpolki).loaded && p.info(ExtraFile::kSpolki).nextDueMs == now + kSpolkiNoFileMin * kMin);
}

TEST(pliki_dodatkowe_kalendarz_co_45_minut_i_okna_publikacji) {
  CHECK(kCalendarRegularMin == 45);
  const int64_t pub = utcMsFromCivil(2026, 12, 10, 13, 30);
  CalendarData cal;
  CHECK(judgeCalendar(calendarJson("2026-12-10T13:30:00Z", ""), kNoTime, cal) == LoadVerdict::kAccepted);
  CHECK(cal.events.size() == 1);
  // Daleko od publikacji: zwykły odstęp.
  CHECK(minutesToNextCalendarFetch(45, pub - 6 * 60 * kMin, &cal) == 45);
  CHECK(minutesToNextCalendarFetch(45, pub - 6 * 60 * kMin, nullptr) == 45);
  // 40 minut przed: budzenie na początek okna (2 minuty przed publikacją) jest bliżej niż 45 minut.
  CHECK(minutesToNextCalendarFetch(45, pub - 40 * kMin, &cal) == 38);
  CHECK(minutesToNextCalendarFetch(45, pub - 10 * kMin, &cal) == 8);
  // W oknie (od 2 minut przed do 35 minut po): co 5 minut.
  CHECK(minutesToNextCalendarFetch(45, pub - 2 * kMin, &cal) == 5);
  CHECK(minutesToNextCalendarFetch(45, pub + 10 * kMin, &cal) == 5);
  CHECK(minutesToNextCalendarFetch(45, pub + 34 * kMin, &cal) == 5);
  CHECK(minutesToNextCalendarFetch(45, pub + 35 * kMin, &cal) == 45);
  // Po opublikowaniu wyniku okno znika.
  CalendarData done;
  CHECK(judgeCalendar(calendarJson("2026-12-10T13:30:00Z", "+0.4"), kNoTime, done) == LoadVerdict::kAccepted);
  CHECK(minutesToNextCalendarFetch(45, pub + 10 * kMin, &done) == 45);
  // Planista stosuje te okna po odpowiedzi.
  ExtraFilePlanner p;
  p.answered(ExtraFile::kCalendar, FileResult::kNotModified, 304, 0, pub - 10 * kMin, kNoTime, &cal);
  CHECK(p.info(ExtraFile::kCalendar).nextDueMs == pub - 2 * kMin);
  p.answered(ExtraFile::kCalendar, FileResult::kNew, 200, 5900, pub, cal.generatedMs, &cal);
  CHECK(p.info(ExtraFile::kCalendar).nextDueMs == pub + 5 * kMin);
  // Zdarzenia słabsze (waga 1) i sesje giełd nie otwierają okien.
  CalendarData weak;
  const std::string text = "{\"wersja\":1,\"zdarzenia\":[{\"kraj\":\"PL\",\"etykieta\":\"X\",\"waznosc\":1,\"dzien\":\"2026-12-10\","
                           "\"utc\":\"2026-12-10T13:30:00Z\"}]}";
  CHECK(judgeCalendar(text, kNoTime, weak) == LoadVerdict::kAccepted);
  CHECK(minutesToNextCalendarFetch(45, pub, &weak) == 45);
}

TEST(pliki_dodatkowe_dane_json_nie_gubi_wskaznikow_na_pliki_dodatkowe) {
  // Wczytanie nowego dane.json do obiektu, który ma już spolki i kalendarz, zachowuje oba wskaźniki.
  SpolkiData spolki;
  CalendarData cal;
  CHECK(judgeSpolki(readFile("mock/spolki.json"), kNoTime, spolki) == LoadVerdict::kAccepted);
  CHECK(judgeCalendar(readFile("mock/kalendarz.json"), kNoTime, cal) == LoadVerdict::kAccepted);
  BoardData board;
  board.spolki = &spolki;
  board.calendar = &cal;
  CHECK(parseBoardData(readFile("mock/dane.json"), board) == ParseStatus::kOk);
  CHECK(board.spolki == &spolki && board.calendar == &cal);
  // Zepsuty dane.json nie rusza niczego.
  CHECK(parseBoardData("{}", board) != ParseStatus::kOk);
  CHECK(board.spolki == &spolki && board.calendar == &cal);
}

// Heat mapy: heatmapy.json pytane co godzinę (krypto), wyłączone przy heatEnabled == false, błąd ponawia szybciej.
TEST(pliki_dodatkowe_heat_co_godzine_wylaczone_bez_terminu_i_ponowienie) {
  ExtraFilePlanner p;
  const int64_t now = fromWarsaw(2026, 12, 8, 10, 0);
  p.setEnabled(ExtraFile::kHeat, false);
  p.setEnabled(ExtraFile::kSpolki, false);
  p.setEnabled(ExtraFile::kCalendar, false);
  ExtraFile f = ExtraFile::kSpolki;
  CHECK(!p.next(now, f));
  CHECK(p.nextDueMs() == kNoTime);  // nic nie ma terminu
  p.setEnabled(ExtraFile::kHeat, true);
  CHECK(p.next(now, f) && f == ExtraFile::kHeat);
  // Brak pliku w repo: za godzinę; plik przyjęty: co godzinę; 304: co godzinę.
  p.answered(ExtraFile::kHeat, FileResult::kMissing, 404, 0, now, kNoTime, nullptr);
  CHECK(p.info(ExtraFile::kHeat).nextDueMs == now + kHeatMissingMin * kMin);
  p.answered(ExtraFile::kHeat, FileResult::kNew, 200, 7784, now, now - 10 * kMin, nullptr);
  CHECK(p.info(ExtraFile::kHeat).nextDueMs == now + 60 * kMin);
  CHECK(p.settled(ExtraFile::kHeat));
  p.answered(ExtraFile::kHeat, FileResult::kNotModified, 304, 0, now + 60 * kMin, now - 10 * kMin, nullptr);
  CHECK(p.info(ExtraFile::kHeat).nextDueMs == now + 120 * kMin);
  // Błąd sieci: szybkie ponowienie, nie godzina.
  p.answered(ExtraFile::kHeat, FileResult::kError, 0, 0, now + 120 * kMin, now - 10 * kMin, nullptr);
  CHECK(p.info(ExtraFile::kHeat).nextDueMs - (now + 120 * kMin) < 30 * kMin);
  // Plik uszkodzony albo starszy od posiadanego: stary zostaje, ponowienie szybciej.
  p.answered(ExtraFile::kHeat, FileResult::kBadFile, 200, 500, now + 150 * kMin, now - 10 * kMin, nullptr);
  CHECK(p.info(ExtraFile::kHeat).loaded && p.info(ExtraFile::kHeat).generatedMs == now - 10 * kMin);
  CHECK(p.info(ExtraFile::kHeat).nextDueMs - (now + 150 * kMin) < 60 * kMin);
}

TEST(pliki_dodatkowe_heat_sad_nowy_plik_starszy_i_uszkodzony) {
  const std::string body = readFile("pipeline/testy/heatmapy/przyklad_zmyslony.json");
  CHECK(!body.empty());
  HeatBoards fresh;
  CHECK(judgeHeat(body, kNoTime, fresh) == LoadVerdict::kAccepted);
  CHECK(fresh.boards.size() == 4 && fresh.generatedMs != kNoTime);
  HeatBoards later;
  CHECK(judgeHeat(body, fresh.generatedMs + 3600 * 1000, later) == LoadVerdict::kStale);
  HeatBoards bad;
  CHECK(judgeHeat("{\"wersja\":1,\"plansze\":[", kNoTime, bad) == LoadVerdict::kBad);
}
