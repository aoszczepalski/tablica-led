#include "portal.h"

#include <Arduino.h>
#include <DNSServer.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_https_ota.h>
#include <esp_random.h>

#include <string>

#include "ekrany_pomocnicze.h"
#include "json_reader.h"
#include "power_estimate.h"
#include "siec.h"
#include "siec_probna.h"
#include "wifi_sieci.h"
#include "wspolne/pamiec.h"

namespace fw = tablica::fw;

#define INSTALLER "https://aoszczepalski.github.io/tablica-led/instalator/"

namespace {

constexpr uint32_t kIdleLimitMs = 10 * 60 * 1000;

std::string encoded(const String& text) {
  static const char hex[] = "0123456789ABCDEF";
  std::string out;
  for (std::size_t i = 0; i < text.length(); ++i) {
    const auto c = static_cast<unsigned char>(text[i]);
    if (isalnum(c)) {
      out += static_cast<char>(c);
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 15];
    }
  }
  return out;
}

void sendMessage(WebServer& server, const char* text) {
  String page = F("<!doctype html><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\">"
                  "<body style=\"font:18px sans-serif;padding:24px\"><p>");
  page += text;
  page += F("</p>");
  server.send(200, "text/html; charset=utf-8", page);
}

// Jedna próba połączenia w trybie ustawień (telefon zostaje połączony z punktem dostępu tablicy).
class PortalRadio : public fw::WifiRadio {
 public:
  bool tryConnect(const std::string& name, const std::string& password, uint32_t timeoutMs) override {
    WiFi.begin(name.c_str(), password.empty() ? nullptr : password.c_str());
    const uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) delay(200);
    return WiFi.status() == WL_CONNECTED;
  }
};

// Sprawdza stronę instalatora i instaluje nowszy program. Zwraca opis wyniku; true = trzeba restartu.
bool updateFromInternet(const fw::DeviceConfig& config, std::string& message) {
  if (!config.hasWifi()) {
    message = "Najpierw zapisz nazwę i hasło sieci WiFi.";
    return false;
  }
  WiFi.mode(WIFI_AP_STA);
  // Obie znane sieci (ostatnia działająca pierwsza), tak samo jak w pracy tablicy.
  fw::WifiNetworks networks;
  networks.begin(config, 0);
  PortalRadio radio;
  if (!networks.connect(config, radio, 0) || !syncClock()) {
    message = "Nie udało się połączyć z WiFi albo ustawić czasu.";
    return false;
  }
  const std::string info = downloadPublic(INSTALLER "wersja.json");
  std::string newest;
  tablica::JsonReader reader(info);
  reader.object([&](std::string_view key) {
    if (key == "wersja") reader.string(newest);
  });
  if (newest.empty()) {
    message = "Nie udało się sprawdzić najnowszej wersji.";
    return false;
  }
  if (newest == WERSJA) {
    message = "Masz najnowszą wersję.";
    return false;
  }
  esp_http_client_config_t http = {};
  http.url = INSTALLER "tablica.ota.bin";
  http.crt_bundle_attach = esp_crt_bundle_attach;
  http.timeout_ms = 20000;
  http.buffer_size = 4096;
  esp_https_ota_config_t ota = {};
  ota.http_config = &http;
  const esp_err_t error = esp_https_ota(&ota);
  if (error != ESP_OK) {
    message = std::string("Aktualizacja nieudana: ") + esp_err_to_name(error);
    return false;
  }
  message = "Zainstalowano nową wersję. Tablica uruchamia się ponownie.";
  return true;
}

}  // namespace

void runPortal(fw::DeviceConfig& config, Panels& panels, Button& button) {
  const uint64_t mac = ESP.getEfuseMac();
  char network[20], password[12];
  snprintf(network, sizeof network, "TABLICA-%04X", static_cast<unsigned>((mac >> 32) & 0xffff));
  // Nowe hasło przy każdym wejściu; widzi je tylko ktoś, kto patrzy na tablicę (i port szeregowy).
  snprintf(password, sizeof password, "%08u", static_cast<unsigned>(esp_random() % 100000000u));
  WiFi.mode(WIFI_AP);
  WiFi.softAP(network, password);
  const IPAddress address = WiFi.softAPIP();
  Serial.printf("Tryb ustawien. Siec: %s  haslo: %s  strona: http://%s\n", network, password,
                address.toString().c_str());

  tablica::FrameBuffer& frame = *new tablica::FrameBuffer();  // z pamięci tylko w trybie ustawień
  fw::drawSetupScreen(frame, network, password, address.toString().c_str());
  const int brightness = config.settings.brightnessDay > 20 ? config.settings.brightnessDay : 20;
  panels.show(frame, config.layout, config.colorOrder,
              tablica::limitedBrightness(frame, panels.colorBits(), brightness, config.settings.powerLimitAmps,
                                         config.settings.power));

  DNSServer dns;
  dns.start(53, "*", address);  // telefon sam otwiera stronę ustawień
  WebServer server(80);
  uint32_t lastRequest = millis();
  bool restart = false;

  server.on("/", HTTP_GET, [&]() {
    lastRequest = millis();
    server.send(200, "text/html; charset=utf-8", fw::settingsPage(config, WERSJA, "").c_str());
  });
  server.on("/zapisz", HTTP_POST, [&]() {
    lastRequest = millis();
    std::string body;
    for (int i = 0; i < server.args(); ++i) {
      if (server.argName(i) == "plain") continue;
      body += encoded(server.argName(i)) + "=" + encoded(server.arg(i)) + "&";
    }
    const fw::DeviceConfig before = config;
    std::string notes;
    const std::string problem = fw::applyForm(config, body, &notes);
    if (!problem.empty()) {
      server.send(200, "text/html; charset=utf-8", fw::settingsPage(config, WERSJA, problem).c_str());
      return;
    }
    saveConfig(config);
    // Zmiana którejkolwiek sieci zeruje "ostatnią działającą" (applyForm ustawia 0): zapisujemy to jednym małym kluczem.
    if (fw::networkChanged(before, config) || before.wifi2Name != config.wifi2Name ||
        before.wifi2Password != config.wifi2Password) {
      saveLastNetwork(config.wifiPreferred);
    }
    // Zmiana sieci jest próbna: po 2 minutach bez połączenia tablica wraca do poprzedniej (main.cpp).
    if (fw::networkChanged(before, config)) {
      std::string oldName, oldPassword;
      const bool trialRunning = networkTrialPending() && loadPreviousNetwork(oldName, oldPassword);
      if (trialRunning && oldName == config.wifiName && oldPassword == config.wifiPassword) {
        endNetworkTrial();  // użytkownik sam wrócił do sprawdzonej sieci
      } else if (before.hasWifi() || trialRunning) {
        startNetworkTrial(before.wifiName, before.wifiPassword, trialRunning);
      }
    }
    // Co się zmieniło, bez haseł i tokenów (tylko "zmienione" albo "bez zmian").
    std::string html = "Zapisano.<br><br>";
    const std::string summary = fw::changesSummary(before, config, notes);
    for (const char c : fw::htmlEscape(summary)) html += c == '\n' ? std::string("<br>") : std::string(1, c);
    html += "<br>Tablica uruchamia się ponownie.";
    sendMessage(server, html.c_str());
    restart = true;
  });
  server.on("/f8", HTTP_POST, [&]() {
    lastRequest = millis();
    if (!config.settings.f8Enabled) {
      sendMessage(server, "Najpierw włącz próby F8 i zapisz.");
      return;
    }
    setBootNote("f8", 1);
    sendMessage(server, "Tablica uruchamia się ponownie i pokaże F8 przez 5 minut.");
    restart = true;
  });
  server.on("/aktualizuj", HTTP_POST, [&]() {
    std::string message;
    restart = updateFromInternet(config, message);
    sendMessage(server, message.c_str());
    lastRequest = millis();
  });
  server.on(
      "/wgraj", HTTP_POST,
      [&]() {
        const bool ok = !Update.hasError() && Update.isFinished();
        sendMessage(server, ok ? "Wgrano. Tablica uruchamia się ponownie."
                               : "Wgrywanie nieudane. Użyj pliku z końcówką .ota.bin.");
        restart = ok;
        lastRequest = millis();
      },
      [&]() {
        HTTPUpload& upload = server.upload();
        lastRequest = millis();
        if (upload.status == UPLOAD_FILE_START) Update.begin(UPDATE_SIZE_UNKNOWN);
        else if (upload.status == UPLOAD_FILE_WRITE) Update.write(upload.buf, upload.currentSize);
        else if (upload.status == UPLOAD_FILE_END) Update.end(true);
        else if (upload.status == UPLOAD_FILE_ABORTED) Update.abort();
      });
  server.onNotFound([&]() {
    server.sendHeader("Location", String("http://") + address.toString() + "/");
    server.send(302, "text/plain", "");
  });
  server.begin();

  while (!restart) {
    dns.processNextRequest();
    server.handleClient();
    if (button.poll() == Press::kShort) break;
    if (config.hasWifi() && millis() - lastRequest > kIdleLimitMs) break;
    delay(5);
  }
  delay(1500);  // odpowiedź zdąży dotrzeć do telefonu
  while (button.held()) delay(20);  // wciśnięty BOOT przy starcie to tryb wgrywania
  ESP.restart();
  for (;;) delay(1000);
}
