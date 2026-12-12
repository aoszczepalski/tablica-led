#include "pilot_trasy.h"

namespace tablica {
namespace pilot_detail {

// Odpowiedź wysyłana kawałkami po 1 KB (kodowanie chunked), bez kopii całości w pamięci wewnętrznej.
void sendText(int code, const char* type, const std::string& body, bool page = false) {
  httpd_resp_set_status(req, statusLine(code));
  httpd_resp_set_type(req, type);
  securityHeaders(page);
  constexpr size_t kChunk = 1024;
  if (body.size() <= kChunk) {
    httpd_resp_send(req, body.data(), static_cast<ssize_t>(body.size()));
    return;
  }
  for (size_t at = 0; at < body.size(); at += kChunk) {
    if (httpd_resp_send_chunk(req, body.data() + at, static_cast<ssize_t>(body.size() - at < kChunk ? body.size() - at : kChunk)) != ESP_OK) return;
  }
  httpd_resp_send_chunk(req, nullptr, 0);
}

void sendJson(int code, const std::string& body) { sendText(code, "application/json; charset=utf-8", body); }
// Stałe teksty bez tymczasowego std::string (dłuższe niż 15 znaków alokowałyby przy każdej odpowiedzi).
void sendJson(int code, const char* body) {
  httpd_resp_set_status(req, statusLine(code));
  httpd_resp_set_type(req, "application/json; charset=utf-8");
  securityHeaders(false);
  httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

// Adres, dla poleceń nagłówki przeciw cudzym stronom, a przy needsAuth także ciasteczko parowania. Nagłówki idą do
// buforów na stosie, werdykt wydaje przenośna logika (fw::judgeRequest, ta sama w teście pamięci). false: odpowiedź
// już wysłana.
bool admit(bool post, bool needsAuth) {
  requestsHandled = requestsHandled + 1;
  char host[64], origin[160], cookie[704];
  const int hostLen = headerInto("Host", host, sizeof host);
  const int originLen = post ? headerInto("Origin", origin, sizeof origin) : 0;
  const int cookieLen = needsAuth ? headerInto("Cookie", cookie, sizeof cookie) : 0;
  const bool pilotHeader = post && hasHeader("X-Pilot");
  // Zbyt długi Origin nie może uchodzić za brak Origin: wpisujemy wartość, która nigdy nie jest tą tablicą.
  const std::string_view originView = originLen < 0 ? std::string_view("?") : std::string_view(origin, originLen > 0 ? static_cast<size_t>(originLen) : 0);
  fw::RequestVerdict verdict;
  {
    Guard guard;
    verdict = fw::judgeRequest(auth, std::string_view(host, hostLen > 0 ? static_cast<size_t>(hostLen) : 0), originView, pilotHeader,
                               std::string_view(cookie, cookieLen > 0 ? static_cast<size_t>(cookieLen) : 0), post, needsAuth);
  }
  switch (verdict) {
    case fw::RequestVerdict::kOk: return true;
    case fw::RequestVerdict::kWrongHost: sendJson(421, "{\"blad\":\"zly adres\"}"); return false;
    case fw::RequestVerdict::kRejected: sendJson(403, "{\"blad\":\"odrzucone\"}"); return false;
    case fw::RequestVerdict::kNotPaired: sendJson(401, "{\"blad\":\"nie sparowano\"}"); return false;
  }
  return false;
}

// Dziennik awarii z pamięci nieulotnej: czytany tylko po zmianie (wpis dopisuje pilotLogEvent), nie przy zapytaniu.

void sendStatusOrDiagnostics(bool diagnostics) {
  if (!admit(false, true)) return;
  if (statusBuffer == nullptr) {
    sendJson(503, "{\"blad\":\"brak stanu\"}");
    return;
  }
  // Wszystko poniżej używa stałych buforów (stan, JSON, listy wierszy): zapytanie nie alokuje, więc nie rozdrabnia
  // pamięci wewnętrznej. Wartości chwilowe zbieramy poza blokadą, JSON budujemy pod nią, wysyłamy bez niej.
  fw::LiveFields live;
  live.nowMs = utcNowMs();
  live.freeHeap = ESP.getFreeHeap();
  live.minFreeInternal = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
  live.wifiRssi = WiFi.RSSI();
  const std::string ip = wifiIpText();
  live.ip = ip;
  {
    const WifiEvents events = wifiEvents();
    fw::LinkStats link;
    {
      Guard guard;
      link = supervisor.stats();
    }
    live.wifiDisconnects = events.disconnects;
    live.wifiLastReason = events.lastReason;
    live.wifiLastDisconnectAgoS =
        events.disconnects == 0 ? -1 : esp_timer_get_time() / 1000000 - static_cast<int64_t>(events.lastDisconnectS);
    live.wifiDownS = link.downSinceMs < 0 ? 0 : (monotonicMs() - link.downSinceMs) / 1000;
    live.wifiLongestDownS = link.longestDownMs / 1000;
    live.wifiReconnectTries = link.reconnectTries;
    // Dwie znane sieci: numer, nazwy (nigdy hasła) i chwila ostatniego przełączenia (z czasu pracy na UTC).
    {
      const WifiNetInfo net = wifiNetInfo();
      live.wifiNetCount = net.count;
      live.wifiNetNumber = wifiConnected() && net.active >= 0 ? net.active + 1 : 0;
      live.wifiNetName = live.wifiNetNumber > 0 ? std::string_view(fw::wifiNetworkName(*config, net.active)) : std::string_view();
      live.wifiNet1 = config->wifiName;
      live.wifiNet2 = config->wifi2Name;
      live.wifiSwitches = net.switches;
      for (int i = 0; i < 2; ++i) {
        live.wifiNetResult[i] = static_cast<int>(net.attempts.net[i].result);
        live.wifiNetCode[i] = net.attempts.net[i].reasonCode;
      }
      const int64_t upS = esp_timer_get_time() / 1000000;
      live.wifiSwitchMs = net.hasSwitch && live.nowMs > 0 ? live.nowMs - (upS - static_cast<int64_t>(net.lastSwitchUptimeS)) * 1000 : 0;
    }
    live.serverRestarts = link.serverRestarts;
    live.serverProbeFails = link.serverProbeFails;
    live.serverRequests = requestsHandled;
    live.mdnsRunning = mdnsRunning;
    live.mdnsRestarts = link.mdnsRestarts;
  }
  if (crashLogDirty) {
    crashLogDirty = false;
    crashLogCached = fw::crashLogLines(loadCrashLog());
  }
  live.crashLog = &crashLogCached;
  static fw::LineList memoryLines;  // wiersze "pamięć pilota": start i zapytania, stała pojemność
  memoryLines.clear();
  for (int i = 0; i < startStageCount; ++i) memoryLines.push_back(startStages[i]);
  {
    char text[560];
    // Netto po ciszy tylko przy wszystkich gniazdach zamkniętych: przy otwartych pomiar jest niemożliwy (nie ma liczby).
    char closedText[64] = "jeszcze nie było";
    if (silence.blockedSockets > 0) {
      snprintf(closedText, sizeof closedText, "pomiar niemożliwy: %u gniazd otwartych", static_cast<unsigned>(silence.blockedSockets));
    } else if (silence.count > 0) {
      snprintf(closedText, sizeof closedText, "%d B (serii %u)", static_cast<int>(silence.net), static_cast<unsigned>(silence.count));
    }
    snprintf(text, sizeof text,
             "zapytania %u w %u seriach; netto po pauzie 2 s: ostatnia seria %d B, od pierwszego zapytania %d B, najgorsza seria %d B; "
             "po 130 s ciszy (przy wszystkich gniazdach zamkniętych): %s; w trakcie zapytania najwięcej %d B, spadek bloku %u B; stos serwera wolny min %u B; "
             "gniazda otwarte teraz %u, najwięcej %u",
             static_cast<unsigned>(requestMemory.count), static_cast<unsigned>(requestMemory.bursts),
             static_cast<int>(requestMemory.lastNet), static_cast<int>(requestMemory.sinceStartNet),
             static_cast<int>(requestMemory.worstNet), closedText, static_cast<int>(requestMemory.worstDrop),
             static_cast<unsigned>(requestMemory.worstBlockLoss),
             static_cast<unsigned>(requestMemory.stackFree == 0xffffffffu ? 0 : requestMemory.stackFree),
             static_cast<unsigned>(requestMemory.openSockets), static_cast<unsigned>(requestMemory.peakSockets));
    memoryLines.push_back(text);
    snprintf(text, sizeof text,
             "zamknięcia połączeń pilota: przez klienta %u (po naszej stronie bez TIME_WAIT), przez serwer %u (TIME_WAIT 120 s po naszej "
             "stronie), reset albo błąd %u; po serii zapytań pamięć wraca dopiero po %u s ciszy",
             static_cast<unsigned>(closedByClient), static_cast<unsigned>(closedByServer),
             static_cast<unsigned>(closedOther), static_cast<unsigned>(kSettleMs / 1000));
    memoryLines.push_back(text);
    snprintf(text, sizeof text,
             "mDNS: ponowne uruchomienia zmierzone %d, razem wolna pamięć wewnętrzna %+d B, zajęte %+d B (po krótkich zerwaniach WiFi, do %u s, mDNS nie jest restartowany)",
             static_cast<int>(mdnsMeasuredRestarts > 0 ? mdnsMeasuredRestarts - 1 : 0), static_cast<int>(mdnsRestartFreeDelta),
             static_cast<int>(mdnsRestartBlockDelta), static_cast<unsigned>(fw::kMdnsRestartMinDownMs / 1000));
    memoryLines.push_back(text);
  }
  live.pilotMemory = &memoryLines;
  live.uptimeS = esp_timer_get_time() / 1000000;
  live.resetReason = resetReasonName(esp_reset_reason());
  const PlanesDiag planes = planesDiag();
  live.planesMs = planes.lastMs;
  live.planesStatus = planes.lastStatus;
  live.planesErrorMs = planes.errorMs;
  live.planesErrorStatus = planes.errorStatus;
  const std::string* json = nullptr;
  {
    Guard guard;
    json = diagnostics ? &statusBuffer->buildDiagnostics(live) : &statusBuffer->build(live);
  }
  sendJson(200, *json);  // tekst w buforze czyta tylko zadanie serwera (jedno); pilotReport dotyka stanu, nie tekstu
}

void handleStatus() { sendStatusOrDiagnostics(false); }
void handleDiagnostics() { sendStatusOrDiagnostics(true); }

// Ustawienia z planem i treściami zapisanymi na tablicy (scratch: bez kopii na stosie zadania serwera).
const Settings& liveSettingsCopy() {
  planScratch = config->settings;
  Guard guard;
  planScratch.schedule.plan = livePlan;
  planScratch.custom = liveContent;
  return planScratch;
}

// Napis i odliczania (C5): polecenie w całości w adresie (logika/napis_zapis). false: to inne polecenie.
bool handleContentCommand(const char* query) {
  CustomContent next;
  {
    Guard guard;
    next = liveContent;
  }
  const int64_t now = utcNowMs();
  const char* reason = "";
  const fw::ContentChange change = fw::applyContentCommand(query, now, next, reason);
  if (change == fw::ContentChange::kNotMine) return false;
  if (change == fw::ContentChange::kError || now < 0) {
    char text[160];
    snprintf(text, sizeof text, "{\"blad\":\"zle polecenie\",\"powod\":\"%s\"}", now < 0 ? "brak czasu" : reason);
    sendJson(400, text);
    return true;
  }
  const bool saved = change == fw::ContentChange::kText ? saveCustomText(next.text) : saveCountdowns(next);
  if (!saved) {
    sendJson(500, "{\"blad\":\"zapis sie nie udal\"}");
    return true;
  }
  {
    Guard guard;
    liveContent = next;
    if (next.text.text[0] == '\0') remote.textStripUntilMs = 0;
  }
  sendJson(200, "{\"ok\":true}");
  return true;
}

// Alarmy cen (C6): polecenie w całości w adresie (logika/alarmy_zapis). false: to inne polecenie.
bool handleAlarmCommand(const char* query) {
  if (alarmEngine == nullptr) return false;
  const char* reason = "";
  AlarmConfig toSave;
  fw::AlarmCommand result = fw::AlarmCommand::kNotMine;
  {
    Guard guard;
    result = fw::applyAlarmCommand(query, alarmEngine->config, alarmEngine->state, reason);
    if (result == fw::AlarmCommand::kDone || result == fw::AlarmCommand::kSave) alarmEngine->dirty = true;
    toSave = alarmEngine->config;
  }
  if (result == fw::AlarmCommand::kNotMine) return false;
  if (result == fw::AlarmCommand::kError) {
    char text[160];
    snprintf(text, sizeof text, "{\"blad\":\"zle polecenie\",\"powod\":\"%s\"}", reason);
    sendJson(400, text);
  } else if (result == fw::AlarmCommand::kSave && !saveAlarms(toSave)) {
    sendJson(500, "{\"blad\":\"zapis sie nie udal\"}");
  } else {
    sendJson(200, "{\"ok\":true}");
  }
  return true;
}

void handleAlarmsGet() {
  if (!admit(false, true)) return;
  {
    Guard guard;
    if (alarmEngine != nullptr) fw::alarmsJsonInto(alarmJson, alarmEngine->config, alarmEngine->state);
  }
  sendJson(200, alarmJson);  // bufor zapisuje tylko to zadanie serwera
}

// Aktualizacja programu (C2): polecenia aktsprawdz, aktkod, aktinstaluj, aktprzerwij. Odpowiedzi 2xx i 4xx.
bool handleUpdateCommand(const char* query) {
  fw::UpdateReply reply = fw::UpdateReply::kOk;
  if (!updateCommand(query, reply)) return false;
  char text[64];
  snprintf(text, sizeof text, "{\"ok\":%s,\"kod\":\"%s\"}", reply == fw::UpdateReply::kOk ? "true" : "false",
           fw::updateReplyCode(reply));
  sendJson(fw::updateReplyHttp(reply), text);
  return true;
}

// Stan aktualizacji pod osobnym adresem: /api/stan nie rośnie ani o bajt.
void handleUpdateGet() {
  if (!admit(false, true)) return;
  sendJson(200, updateStatusJson());
}

// "Test po wgraniu" (samotest.js): liczby o pamięci i połączeniach pod osobnym adresem. Bufor na stosie, bez alokacji.
void handleSelfTest() {
  if (!admit(false, true)) return;
  fw::SelfTestSample sample;
  sample.freeInternal = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  sample.largestBlock = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  sample.minFreeInternal = static_cast<uint32_t>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
  if (statusBuffer != nullptr) {
    Guard guard;
    const fw::ResponseBufferStats& stats = statusBuffer->stats();
    sample.bufferCapacity = stats.capacity;
    sample.bufferChanges = stats.capacityChanges;
    sample.bufferPeak = stats.peakBytes;
    sample.bufferBuilds = stats.builds;
  }
  int fds[kMaxSockets];
  size_t clients = kMaxSockets;
  if (httpServer != nullptr && httpd_get_client_list(httpServer, &clients, fds) == ESP_OK) {
    sample.openSockets = static_cast<uint32_t>(clients);
  }
  sample.peakSockets = requestMemory.peakSockets > sample.openSockets ? requestMemory.peakSockets : sample.openSockets;
  sample.closedByClient = closedByClient;
  sample.closedByServer = closedByServer;
  sample.closedOther = closedOther;
  sample.requests = requestsHandled;
  sample.uptimeS = esp_timer_get_time() / 1000000;
  static const uint32_t bootId = esp_random();
  sample.bootId = bootId;
  sample.version = WERSJA;
  sample.resetReason = resetReasonName(esp_reset_reason());
  char text[fw::kSelfTestJsonCapacity];
  if (fw::selfTestJson(text, sizeof text, sample) == 0) {
    sendJson(500, "{\"blad\":\"za duzy\"}");
    return;
  }
  sendJson(200, text);
}

void handleCommand() {
  if (!admit(true, true)) return;
  Command command;
  char query[200], nameBuf[80], valueBuf[80], minBuf[80];
  if (httpd_req_get_url_query_str(req, query, sizeof query) != ESP_OK) query[0] = '\0';
  if (handleContentCommand(query)) return;
  if (handleAlarmCommand(query)) return;
  if (handleUpdateCommand(query)) return;
  if (!fw::commandFromArgs(queryArg(query, "c", nameBuf, sizeof nameBuf), queryArg(query, "v", valueBuf, sizeof valueBuf),
                           queryArg(query, "min", minBuf, sizeof minBuf), command)) {
    sendJson(400, "{\"blad\":\"zle polecenie\"}");
    return;
  }
  const int64_t now = utcNowMs();
  if (now < 0 || !remoteApply(command, now, liveSettingsCopy())) {
    sendJson(400, "{\"blad\":\"zle polecenie\"}");
    return;
  }
  if (command.kind == CommandKind::kChangeColors) saveChangePalette(command.value);  // wybór kolorów jest trwały
  // Wybór ekranu na stałe jest trwały (zostaje po restarcie); "wróć do planu" też go kończy. Wybór na czas (minuty > 0)
  // nie jest zapisywany: po restarcie znika.
  if ((command.kind == CommandKind::kPinScreen && command.minutes <= 0) || command.kind == CommandKind::kResume) remoteSaveChoice();
  sendJson(200, "{\"ok\":true}");
}

// Treść polecenia planu (ładunek w zapisie szesnastkowym) do bufora na stosie. false: brak, za długa albo błąd odczytu.
bool readBody(char* buffer, size_t capacity, size_t& length) {
  const size_t total = req->content_len;
  length = 0;
  if (total == 0 || total > capacity) return false;
  int timeouts = 0;
  while (length < total) {
    const int got = httpd_req_recv(req, buffer + length, total - length);
    if (got == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 3) continue;
    if (got <= 0) return false;
    length += static_cast<size_t>(got);
  }
  return true;
}

// Odpowiedź planu: plan z `settings` (zapisany albo szkic) i to, co plan pokazuje teraz, za godzinę i kiedy się zmieni.
void sendPlan(const Settings& settings, bool preview) {
  const int64_t now = utcNowMs();
  if (now < 0) {
    sendJson(503, "{\"blad\":\"brak czasu\"}");
    return;
  }
  ChoiceAvailability avail;
  uint32_t version;
  {
    Guard guard;
    avail = choiceAvail;
    version = planVersion;
  }
  fw::planJsonInto(planJson, settings, preview, version, now, avail);
  sendJson(200, planJson);
}


void sendPlanError(const char* reason) {
  char text[200];
  snprintf(text, sizeof text, "{\"blad\":\"zly plan\",\"powod\":\"%s\"}", reason);
  sendJson(400, text);
}

void handlePlanGet() {
  if (!admit(false, true)) return;
  sendPlan(liveSettingsCopy(), false);
}

// Zapis planu z pilota. Walidacja w rdzeniu (planValid): niedozwolony ekran, granice, liczba przedziałów. Zapis do flash
// najwyżej co 2 s (jeden blob ok. 80 B).
void handlePlanSave() {
  if (!admit(true, true)) return;
  char body[fw::kPlanBodyMax];
  size_t length = 0;
  if (!readBody(body, sizeof body, length)) {
    sendPlanError("brak tresci albo za dluga");
    return;
  }
  const fw::PlanDecode decoded = fw::decodePlanHex(std::string_view(body, length), planDraft);
  if (decoded != fw::PlanDecode::kOk) {
    sendPlanError(fw::planDecodeText(decoded));
    return;
  }
  if (monotonicMs() - lastPlanSaveMs < 2000) {
    sendJson(429, "{\"blad\":\"za czesto\"}");
    return;
  }
  lastPlanSaveMs = monotonicMs();
  if (!saveUserPlan(planDraft)) {
    sendJson(500, "{\"blad\":\"zapis planu sie nie udal\"}");
    return;
  }
  {
    Guard guard;
    livePlan = planDraft;
    planVersion = planVersion + 1;
  }
  sendPlan(liveSettingsCopy(), false);
}

// Podgląd szkicu bez zapisu: to samo co GET, ale dla planu z treści polecenia.
void handlePlanPreview() {
  if (!admit(true, true)) return;
  char body[fw::kPlanBodyMax];
  size_t length = 0;
  if (!readBody(body, sizeof body, length)) {
    sendPlanError("brak tresci albo za dluga");
    return;
  }
  const fw::PlanDecode decoded = fw::decodePlanHex(std::string_view(body, length), planDraft);
  if (decoded != fw::PlanDecode::kOk) {
    sendPlanError(fw::planDecodeText(decoded));
    return;
  }
  planScratch = config->settings;
  planScratch.schedule.plan = planDraft;
  sendPlan(planScratch, true);
}

void handlePlanDefault() {
  if (!admit(true, true)) return;
  clearUserPlan();
  {
    Guard guard;
    livePlan = UserPlan();
    planVersion = planVersion + 1;
  }
  sendPlan(liveSettingsCopy(), false);
}

// Rysowanie z telefonu (C11, docs/18_rysowanie.md)
// Wszystkie zapytania niosą numer strony (?o=, losowy, z localStorage). Usługa (logika/rysunki.h) stoi pod mutexem
// DrawingLock; odpowiedzi to krótkie JSON-y z polem "kod" (strona tłumaczy je na polski), a numer ostatniej paczki
// ("seq") pozwala stronie zsynchronizować licznik po błędzie.
struct DrawReply {
  int http;
  const char* kod;
};

DrawReply drawReply(fw::DrawStatus status) {
  switch (status) {
    case fw::DrawStatus::kOk: return {200, "ok"};
    case fw::DrawStatus::kDuplicate: return {200, "powtorka"};
    case fw::DrawStatus::kBusy: return {409, "zajete"};
    case fw::DrawStatus::kNoSession: return {409, "brak_sesji"};
    case fw::DrawStatus::kBadPacket: return {400, "paczka"};
    case fw::DrawStatus::kBadSeq: return {409, "seq"};
    case fw::DrawStatus::kTooMany: return {429, "za_czesto"};
    case fw::DrawStatus::kNoMemory: return {503, "pamiec"};
    case fw::DrawStatus::kBadName: return {400, "nazwa"};
    case fw::DrawStatus::kBadSlot: return {400, "numer"};
    case fw::DrawStatus::kFull: return {409, "pelne"};
    case fw::DrawStatus::kNoSpace: return {503, "miejsce"};
    case fw::DrawStatus::kIo: return {500, "zapis"};
    case fw::DrawStatus::kNotFound: return {404, "brak"};
    case fw::DrawStatus::kCorrupt: return {500, "uszkodzony"};
  }
  return {500, "blad"};
}

void sendDrawReply(fw::DrawStatus status, unsigned seq, int slot) {
  const DrawReply reply = drawReply(status);
  char text[112];
  std::snprintf(text, sizeof text, "{\"ok\":%s,\"kod\":\"%s\",\"seq\":%u,\"n\":%d}", reply.http == 200 ? "true" : "false", reply.kod, seq, slot);
  sendJson(reply.http, text);
}

// Liczba dziesiętna z parametru adresu. -1: nie liczba albo za duża.
int64_t drawNumber(std::string_view text) {
  if (text.empty()) return -1;
  int64_t value = 0;
  for (const char c : text) {
    if (c < '0' || c > '9') return -1;
    value = value * 10 + (c - '0');
    if (value > 0xffffffffll) return -1;
  }
  return value;
}

// Numer strony (?o=, niezerowy) i numer rysunku (?n=, brak: 0). false: odpowiedź już wysłana.
bool drawArgs(uint32_t& owner, int& slot) {
  char query[96], a[24], b[16];
  if (httpd_req_get_url_query_str(req, query, sizeof query) != ESP_OK) query[0] = '\0';
  const int64_t o = drawNumber(queryArg(query, "o", a, sizeof a));
  const std::string_view n = queryArg(query, "n", b, sizeof b);
  const int64_t number = n.empty() ? 0 : drawNumber(n);
  if (o <= 0) {
    sendDrawReply(fw::DrawStatus::kNoSession, 0, 0);
    return false;
  }
  if (number < 0 || number > 1000) {
    sendDrawReply(fw::DrawStatus::kBadSlot, 0, 0);
    return false;
  }
  owner = static_cast<uint32_t>(o);
  slot = static_cast<int>(number);
  return true;
}

// POST /api/rysuj: jedna paczka (do 256 B, rdzeń sprawdza format i numer kolejny).
void handleDrawPacket() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  if (req->content_len > kDrawPacketMax) {
    sendJson(413, "{\"ok\":false,\"kod\":\"za_duze\"}");
    return;
  }
  uint8_t body[kDrawPacketMax];
  size_t length = 0;
  if (!readBody(reinterpret_cast<char*>(body), sizeof body, length)) {
    sendDrawReply(fw::DrawStatus::kBadPacket, 0, 0);
    return;
  }
  fw::DrawStatus status;
  unsigned seq;
  {
    DrawingLock drawing;
    status = drawing.service().packet(owner, body, length, monotonicMs());
    seq = drawing.service().lastSeq();
  }
  sendDrawReply(status, seq, 0);
}

// POST /api/rysuj/sesja?o=&k=start|stop
void handleDrawSession() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  char query[96], kind[12];
  if (httpd_req_get_url_query_str(req, query, sizeof query) != ESP_OK) query[0] = '\0';
  const std::string_view k = queryArg(query, "k", kind, sizeof kind);
  fw::DrawStatus status;
  unsigned seq;
  {
    DrawingLock drawing;
    const int64_t wall = utcNowMs();
    if (k == "start") {
      status = drawing.service().start(owner, monotonicMs());
    } else if (k == "stop") {
      status = drawing.service().stop(owner, monotonicMs(), wall > 0 ? static_cast<uint32_t>(wall / 1000) : 0);
    } else {
      status = fw::DrawStatus::kBadPacket;
    }
    seq = drawing.service().lastSeq();
  }
  sendDrawReply(status, seq, 0);
}

// GET /api/plotno?o=: surowe płótno (128x64 RGB, 24 576 B) dla strony właściciela, po kawałkach (mutex tylko na czas
// kopiowania kawałka do bufora na stosie). Nagłówek X-Seq: numer ostatniej paczki.
void handleCanvas() {
  if (!admit(false, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  unsigned seq = 0;
  fw::DrawStatus status;
  {
    DrawingLock drawing;
    status = drawing.service().touch(owner, monotonicMs());
    seq = drawing.service().lastSeq();
    if (status == fw::DrawStatus::kOk && drawing.service().livePixels() == nullptr) status = fw::DrawStatus::kNoSession;
  }
  if (status != fw::DrawStatus::kOk) {
    sendDrawReply(status, seq, 0);
    return;
  }
  char seqText[12];
  std::snprintf(seqText, sizeof seqText, "%u", seq);
  httpd_resp_set_type(req, "application/octet-stream");
  httpd_resp_set_hdr(req, "X-Seq", seqText);
  securityHeaders(false);
  constexpr size_t kPart = 1536;
  uint8_t part[kPart];
  const size_t total = kDrawCanvasBytes;
  for (size_t at = 0; at < total; at += kPart) {
    const size_t count = total - at < kPart ? total - at : kPart;
    {
      DrawingLock drawing;
      const Rgb* pixels = drawing.service().livePixels();
      if (pixels == nullptr) return;
      std::memcpy(part, reinterpret_cast<const uint8_t*>(pixels) + at, count);
    }
    if (httpd_resp_send_chunk(req, reinterpret_cast<const char*>(part), static_cast<ssize_t>(count)) != ESP_OK) return;
  }
  httpd_resp_send_chunk(req, nullptr, 0);
}

// GET /api/rysunki: lista zapisanych (tylko nazwy i liczniki, bez numeru strony).
void handleDrawList() {
  if (!admit(false, true)) return;
  {
    DrawingLock drawing;
    drawing.service().listJson(drawJson);
  }
  sendJson(200, drawJson);  // tekst w buforze czyta tylko zadanie serwera
}

// POST /api/rysunki/zapisz?o=&n=: nazwa w treści (UTF-8, do 24 B). n=0: pierwszy wolny numer.
void handleDrawSave() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  char raw[kRysNameBytes * 2];
  size_t length = 0;
  if (!readBody(raw, sizeof raw, length)) {
    sendDrawReply(fw::DrawStatus::kBadName, 0, 0);
    return;
  }
  char name[kRysNameBytes + 1];
  const size_t cleaned = rysNameClean(raw, length, name, sizeof name);
  name[cleaned] = '\0';
  fw::DrawStatus status;
  int saved = 0;
  unsigned seq;
  {
    DrawingLock drawing;
    const int64_t wall = utcNowMs();
    status = drawing.service().save(owner, slot, name, wall > 0 ? static_cast<uint32_t>(wall / 1000) : 0, monotonicMs(), &saved);
    seq = drawing.service().lastSeq();
  }
  sendDrawReply(status, seq, saved);
}

// POST /api/rysunki/otworz?o=&n=: wczytuje rysunek na płótno sesji (strona potem pobiera /api/plotno).
void handleDrawOpen() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  fw::DrawStatus status;
  unsigned seq;
  {
    DrawingLock drawing;
    status = drawing.service().open(owner, slot, monotonicMs());
    seq = drawing.service().lastSeq();
  }
  sendDrawReply(status, seq, slot);
}

// POST /api/rysunki/usun?o=&n=
void handleDrawDelete() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  fw::DrawStatus status;
  unsigned seq;
  bool wasPinned = false;
  {
    DrawingLock drawing;
    wasPinned = drawing.service().pinnedSlot() == slot;
    status = drawing.service().remove(owner, slot);
    seq = drawing.service().lastSeq();
  }
  if (status == fw::DrawStatus::kOk && wasPinned) {
    Guard guard;  // plik zniknął: wybór na stałe traci rysunek, pętla rysowania go anuluje (validateChoice)
    choiceAvail.drawingPinned = 0;
  }
  sendDrawReply(status, seq, slot);
}

// POST /api/rysunki/stale?o=&n=: n>0 wczytuje rysunek do pokazywania na stałe, n=0 zwalnia bufor. Samo przypięcie ekranu
// robi potem zwykłe polecenie "wybor" (minuty 0), które sprawdza, że rysunek jest gotowy.
void handleDrawPin() {
  if (!admit(true, true)) return;
  uint32_t owner = 0;
  int slot = 0;
  if (!drawArgs(owner, slot)) return;
  fw::DrawStatus status = fw::DrawStatus::kOk;
  bool pinned = false;
  {
    DrawingLock drawing;
    if (slot == 0) {
      drawing.service().unpin();
    } else {
      status = drawing.service().pin(slot);
    }
    pinned = drawing.service().pinnedSlot() >= 0;
  }
  if (status == fw::DrawStatus::kOk) {
    Guard guard;
    choiceAvail.drawingPinned = pinned ? 1 : 0;
  }
  sendDrawReply(status, 0, slot);
}

void handleFrame() {
  if (!admit(false, true)) return;
  if (frameSource == nullptr) {
    sendJson(503, "{\"blad\":\"brak klatki\"}");
    return;
  }
  httpd_resp_set_type(req, "application/octet-stream");
  securityHeaders(false);
  httpd_resp_send(req, reinterpret_cast<const char*>(frameSource->data()), static_cast<ssize_t>(kWidth) * kHeight * 3);
}

void handleRefresh() {
  if (!admit(true, true)) return;
  bool allowed = false;
  {
    Guard guard;
    allowed = refreshLimiter.allow(monotonicMs());
  }
  if (!allowed) {
    sendJson(429, "{\"blad\":\"za czesto\"}");
    return;
  }
  if (refreshHook != nullptr) refreshHook();
  sendJson(200, "{\"ok\":true}");
}

void handleShowPin() {
  if (!admit(true, false)) return;
  std::string pin;
  {
    Guard guard;
    pin = auth.beginPairing(monotonicMs(), esp_random());
  }
  if (pin.empty()) {
    sendJson(429, "{\"blad\":\"przerwa po zlych probach\"}");
    return;
  }
  Serial.println("pilot: pokazuje PIN do parowania");  // sam PIN tylko na tablicy
  sendJson(200, "{\"ok\":true}");
}

void handlePair() {
  if (!admit(true, false)) return;
  const uint32_t random[4] = {esp_random(), esp_random(), esp_random(), esp_random()};
  char query[200], pinBuf[80];
  if (httpd_req_get_url_query_str(req, query, sizeof query) != ESP_OK) query[0] = '\0';
  const std::string_view pin = queryArg(query, "pin", pinBuf, sizeof pinBuf);
  std::string token;
  fw::PairResult result;
  std::string saved;
  {
    Guard guard;
    result = auth.tryPin(pin, monotonicMs(), random, token);
    if (result == fw::PairResult::kOk) saved = auth.serialize();
  }
  switch (result) {
    case fw::PairResult::kOk:
      savePilotTokens(saved);
      {
        const std::string cookie = fw::cookieHeaderValue(token);  // musi żyć do końca wysyłania
        httpd_resp_set_type(req, "application/json; charset=utf-8");
        securityHeaders(false);
        httpd_resp_set_hdr(req, "Set-Cookie", cookie.c_str());
        httpd_resp_send(req, "{\"ok\":true}", HTTPD_RESP_USE_STRLEN);
      }
      Serial.println("pilot: sparowano telefon");
      return;
    case fw::PairResult::kWrongPin: sendJson(403, "{\"blad\":\"zly pin\"}"); return;
    case fw::PairResult::kNoPin: sendJson(410, "{\"blad\":\"najpierw pokaz pin\"}"); return;
    case fw::PairResult::kLocked: sendJson(429, "{\"blad\":\"przerwa\"}"); return;
  }
}

void handleLogoutAll() {
  if (!admit(true, true)) return;
  {
    Guard guard;
    auth.revokeAll();
  }
  savePilotTokens("");
  sendJson(200, "{\"ok\":true}");
}

void servePage(const char* type, const char* body, bool page) {
  if (!admit(false, false)) return;
  httpd_resp_set_type(req, type);
  securityHeaders(page);
  httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

void handleDrawJs() { servePage("text/javascript; charset=utf-8", kPilotDrawJs, false); }
void handlePlanJs() { servePage("text/javascript; charset=utf-8", kPilotPlanJs, false); }
void handleTextJs() { servePage("text/javascript; charset=utf-8", kPilotTextJs, false); }
void handleAlarmsJs() { servePage("text/javascript; charset=utf-8", kPilotAlarmsJs, false); }
void handleUpdateJs() { servePage("text/javascript; charset=utf-8", kPilotUpdateJs, false); }
void handleSelfTestJs() { servePage("text/javascript; charset=utf-8", kPilotSelfTestJs, false); }
void handlePage() { servePage("text/html; charset=utf-8", kPilotIndex, true); }
void handleCss() { servePage("text/css; charset=utf-8", kPilotCss, false); }
void handleJs() { servePage("text/javascript; charset=utf-8", kPilotJs, false); }
void handleManifest() { servePage("application/manifest+json; charset=utf-8", kPilotManifest, false); }
void handleIcon() {
  if (!admit(false, false)) return;
  httpd_resp_set_type(req, "image/png");
  securityHeaders(false);
  httpd_resp_send(req, reinterpret_cast<const char*>(kPilotIcon), static_cast<ssize_t>(kPilotIconSize));
}

}  // namespace pilot_detail
}  // namespace tablica
