#include "frame_loop.h"

#include "fetch_task.h"
#include "frame_report.h"

using namespace tablica;
using namespace tablica::app;

namespace {

// Zasoby ekranu F8 tworzone przy pierwszej potrzebie. false: nie ma pamięci, tablica zostaje przy planie.
bool ensureF8() {
  if (f8Ready) return true;
  if (f8Tried || cache == nullptr) return false;
  f8Tried = true;
  void* map = ps_malloc(f8LayersSize());
  void* view = ps_malloc(sizeof(F8View));
  if (map == nullptr || view == nullptr) return false;
  cache->f8 = createF8Layers(map);
  f8View = new (view) F8View();
  planesOk = beginPlanes(config);
  if (!planesOk) Serial.println("BLAD: zadanie samolotow, F8 bez samolotow");
  f8Ready = true;
  return true;
}

void showLines(const char* title, const std::string& l1, const std::string& l2, const std::string& l3,
               const std::string& l4) {
  fw::drawMessage(frame, title, l1, l2, l3, l4);
  panels.show(frame, config.layout, config.colorOrder,
              limitedBrightness(frame, panels.colorBits(), config.settings.brightnessDay,
                                config.settings.powerLimitAmps, config.settings.power));
}

// Adres tablicy w sieci domowej: bieżący, a bez WiFi ostatni znany (oznaczony napisem OSTATNI).
std::string addressLine() {
  const std::string ip = wifiIpText();
  if (!ip.empty()) return "IP " + ip;
  if (!config.lastIp.empty()) return "IP OSTATNI " + config.lastIp;
  return "";
}

void showMessage(const char* line) { showLines("TABLICA", line, "WERSJA " WERSJA, "BOOT 3 S: USTAWIENIA", addressLine()); }

}  // namespace

namespace tablica {
namespace app {

void runFrame() {
  loopBeats = loopBeats + 1;
  uint32_t started = millis();
  uint32_t startedUs = micros();
  if (button.poll() == Press::kLong) {
    setBootNote("portal", 1);
    showMessage("PUSC PRZYCISK");
    while (button.held()) delay(20);
    ESP.restart();
  }

  const int64_t now = utcNowMs();
  if (now < 0) {
    showMessage(const_cast<const char*>(netStatus));
    delay(250);
    return;
  }

  // Ustawienia z planem własnym z pilota (zmienia się w czasie pracy, zapis w pamięci nieulotnej): kopia co obieg, bez alokacji.
  Settings liveSettings = config.settings;
  uint32_t planVersion = 0;
  remoteGetPlan(liveSettings.schedule.plan, &planVersion);
  remoteGetContent(liveSettings.custom);
  const Settings& settings = liveSettings;
  // Raz po starcie, gdy pilot jest włączony: adres, pod którym wejdzie telefon (gdy tablica.local nie działa).
  static bool addressShown = false;
  if (!addressShown && settings.remoteEnabled) {
    addressShown = true;
    const std::string ip = wifiIpText();
    if (!ip.empty()) {
      showLines("PILOT", "TABLICA.LOCAL ALBO", "HTTP://" + ip, "WERSJA " WERSJA, "");
      delay(6000);
      // To celowe czekanie (ekran z adresem), a nie zacięcie: nie liczy się do czasu klatki.
      started = millis();
      startedUs = micros();
    }
  }
  if (f8TrialPending) {  // próba z portalu: 5 minut F8 jak z pilota
    f8TrialPending = false;
    remoteApply(Command{CommandKind::kF8Trial, 0, 0}, now, settings);
  }
  // Wybór ekranu z pilota zależy od danych (heat mapy): stan danych co obieg, a wybór bez danych wraca do NOTOWAN.
  ChoiceAvailability choiceAvail;
  heatEnabledNow = settings.heatEnabled;
  {
    xSemaphoreTake(boardLock, portMAX_DELAY);
    // Pliki dodatkowe są pobierane osobno: "nie wiadomo" trwa do pierwszej odpowiedzi o tym pliku (albo do odmowy dostępu).
    choiceAvail = choiceAvailability(board, fetchQueue.extras().settled(fw::ExtraFile::kHeat) || lastFetchState == 3, fetchQueue.extras().settled(fw::ExtraFile::kSpolki) || lastFetchState == 3,
                                     fetchQueue.extras().settled(fw::ExtraFile::kCalendar) || lastFetchState == 3);
    xSemaphoreGive(boardLock);
  }
  {
    const DrawingStats drawStats = drawingStats();  // rysowanie: pamięć na płótno i rysunek zapisany do pokazania na stałe
    choiceAvail.drawingReady = drawStats.ready;
    choiceAvail.drawingPinned = drawStats.pinned >= 0 ? 1 : 0;
  }
  choiceAvail.customPages = customPages(settings.custom, now);  // napis i trwające odliczania (C5)
  remoteSetAvailability(choiceAvail);
  if (remoteValidateChoice(settings)) remoteSaveChoice();
  const Remote remote = remoteGet(now);
  Settings drawing = withRemote(settings, remote);
  // Automatyczna jasność (domyślnie wyłączona): odczyt czujnika, wygładzanie i krzywa w rdzeniu.
  static LightController lightControl;
  static int64_t lightUpdatedMs = 0;
  static double lastBrightness = 0;
  static double requestedBrightness = 0;  // jasność przed ogranicznikiem prądu (do pilota: "ograniczone do X%")
  const double lux = lightSensorPoll(settings.autoBrightness);
  if (lux >= 0 && now - lightUpdatedMs >= 1000) {  // raz na sekundę
    lightUpdatedMs = now;
    lightControl.update(now, lux, estimateSelfLux(frame, lastBrightness, settings), settings);
  }
  const AutoLight autoLight = lightControl.state(now, settings);
  const Shown shown = resolve(remote, now, settings, autoLight, choiceAvail);
  applyPlanView(drawing, shown);  // plansza heat i widok kalendarza z planu własnego
  Screen screen = shown.screen;
  if (screen == Screen::kWarsaw && !ensureF8()) screen = shown.planned;  // bez pamięci F8 nie ruszamy
  const bool blanking = updateBlanking();  // aktualizacja z pilota pisze do pamięci programu: panele czarne
  const bool showPlanes = screen == Screen::kWarsaw && !blanking;
  static bool planesAsked = false;
  if (planesAsked != (showPlanes && planesOk)) {
    planesAsked = showPlanes && planesOk;
    planesWanted(planesAsked);
  }
  if (cache != nullptr) {
    if (showPlanes) planesView(now, *f8View);
    cache->f8View = showPlanes ? f8View : nullptr;
  }
  // Zegar animacji rusza od zera przy każdym nowym pokazie ekranu.
  static int64_t shownSince = 0;
  static Screen shownScreen = Screen::kDay;
  static uint32_t screenStarted = 0;
  if (shown.startMs != shownSince || screen != shownScreen) {
    shownSince = shown.startMs;
    shownScreen = screen;
    screenStarted = millis();
  }
  const std::string pin = pilotPin();
  char updateDigits[5] = {};
  const bool showUpdateCode = !blanking && pin.empty() && updateCode(updateDigits);
  double brightness = shown.brightness;
  const uint32_t phaseLockUs = micros();
  xSemaphoreTake(boardLock, portMAX_DELAY);
  const uint32_t phaseRenderUs = micros();
  const uint32_t animAt = millis();  // chwila próbkowania zegara animacji: od niej liczymy sen do następnej diody paska
  const int64_t animMs = static_cast<int64_t>(animAt - screenStarted);
  const int64_t frameWait0 = frameWaitMs(screen, settings, animMs);  // ile klatka ma trwać (potem liczone od nowa po rysowaniu)
  if (frameAlarms != nullptr) {  // ocena progów i banery: pod blokadą danych (kolejność blokad: dane, potem pilot)
    remoteUpdateAlarms(board, now, frameAlarms->banners, frameAlarms->status);
    board.alarms = &frameAlarms->banners;
  }
  if (blanking) {
    frame.clear();
    brightness = 0;
  } else if (showUpdateCode) {  // potwierdzenie aktualizacji: kod widzi tylko ktoś przy tablicy
    char line[16];
    snprintf(line, sizeof line, "KOD %s", updateDigits);
    fw::drawMessage(frame, "AKTUALIZACJA", line, "WPISZ GO W TELEFONIE", "WAZNY 1 MINUTE");
    if (brightness < 40) brightness = 40;
  } else if (!pin.empty()) {  // parowanie telefonu: PIN zamiast ekranu
    fw::drawMessage(frame, "PILOT", "PIN " + pin, "WPISZ GO W TELEFONIE", "WAZNY 2 MINUTY");
    if (brightness < 40) brightness = 40;
  } else if (screen == Screen::kDrawing) {
    // Rysowanie: piksele z usługi pod jej mutexem (krótko, bez czekania na zapis rysunku). Bez blokady zostaje poprzednia klatka.
    if (drawingTryLock(5)) {
      board.drawingPixels = drawingPixels(shown.timed);
      renderScreen(frame, screen, screenTimeMs(remote, screen, now), animMs, board, drawing, cache);
      board.drawingPixels = nullptr;
      drawingUnlock();
    }
  } else {
    renderScreen(frame, screen, screenTimeMs(remote, screen, now), animMs, board, drawing, cache);
  }
  drawingSetShown(screen == Screen::kDrawing && shown.timed && pin.empty() && !blanking && !showUpdateCode);
  board.alarms = nullptr;
  // Wolna chwila klatki: długie obliczenia następnych ekranów (mapa na następną minutę, niebo F5) po jednym wierszu, dopóki
  // zmieści się kolejny wiersz (oszacowanie z poprzedniego) przed końcem klatki. Ekrany z paskiem mają mało luzu: tam nic
  // się nie zmieści i pasek zostaje równy. Poza tymi ekranami nic nie liczy się w jednej klatce po wejściu na ekran.
  if (!blanking && cache != nullptr) {
    static uint32_t rowUs = 20000;  // oszacowanie czasu jednego kawałka (najdłuższy dotąd, zaczynamy ostrożnie)
    const uint32_t frameBudgetUs = static_cast<uint32_t>(frameWait0) * 1000;
    while (micros() - phaseRenderUs + rowUs + 5000 < frameBudgetUs) {
      const uint32_t stepStart = micros();
      if (!prewarmCaches(settings, board, now, cache)) break;
      const uint32_t took = micros() - stepStart;
      rowUs = took > rowUs / 2 ? (took > rowUs ? took : rowUs - (rowUs - took) / 8) : rowUs - rowUs / 8;
      if (rowUs < 2000) rowUs = 2000;
    }
  }
  xSemaphoreGive(boardLock);
  const uint32_t phaseRenderEndUs = micros();
  // Brak WiFi: mała pomarańczowa ikona w wolnym rogu każdego ekranu, dopiero po 60 s ciągłego braku. Pilot trzyma
  // stałe WiFi, więc jego zerwanie liczy się od razu; bez pilota liczy się nieudane połączenie przy ostatnim pobraniu.
  static NoWifiTimer noWifiTimer;
  const bool wifiLost = fetchNoWifi || (settings.remoteEnabled && !wifiConnected());
  if (noWifiTimer.update(wifiLost, millis()) && pin.empty() && !blanking && !showUpdateCode) {
    xSemaphoreTake(boardLock, portMAX_DELAY);  // ikona na ekranie Dzień zależy od danych pogody
    drawNoWifiIcon(frame, screen, millis(), &board);
    xSemaphoreGive(boardLock);
  }

  requestedBrightness = brightness;
  brightness = limitedBrightness(frame, settings.colorBits, brightness, settings.powerLimitAmps, settings.power);
  lastBrightness = brightness;
  // Dithering tylko na gradientach nieba (F5 i Księżyc i niebo); mapa i ekran dzienny bez, żeby nie było jasnych kropek.
  const uint32_t showStartUs = micros();
  panels.show(frame, config.layout, config.colorOrder, brightness, screen == Screen::kXmas || screen == Screen::kSky);
  const uint32_t phaseShowEndUs = micros();

  confirmUpdate();

  reportStatus(FrameReport{settings, drawing, remote, shown, autoLight, choiceAvail, screen, now, brightness,
                           requestedBrightness, lux, planVersion});

  // Tempo klatek wybiera rdzeń (core/render: frameWaitMs): ekrany z paskiem budzą się na granicach diod paska.
  const uint32_t spent = millis() - started;
  const int64_t frameWait = frameWaitMs(screen, settings, animMs);  // od chwili animAt
  recordFrame(FrameTiming{spent, started, startedUs, phaseLockUs, phaseRenderUs, phaseRenderEndUs, showStartUs,
                          phaseShowEndUs},
              screen, brightness);
  const uint32_t sinceAnim = millis() - animAt;
  const uint32_t wanted = frameWait > static_cast<int64_t>(sinceAnim) ? static_cast<uint32_t>(frameWait - sinceAnim) : 1;
  const uint32_t sleepStart = millis();
  delay(wanted);
  const uint32_t slept = millis() - sleepStart;
  lastSleepLateMs = slept > wanted ? slept - wanted : 0;  // spóźnienie obudzenia: zadanie rysowania czekało na procesor
}

}  // namespace app
}  // namespace tablica
