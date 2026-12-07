#pragma once
// Ustawienia urządzenia i formularz portalu na telefonie. Bez Arduino: testowane na komputerze.
// Hasło WiFi i token nigdy nie wracają do formularza.
#include <string>
#include <string_view>

#include "settings.h"
#include "uklad_paneli.h"
#include "wifi_wynik.h"

namespace tablica {
namespace fw {

// Warianty sterownika paneli (docs/02_sprzet.md): scalak i zegar.
constexpr int kDriverVariants = 6;
const char* driverName(int variant);

// Pamięć buforów DMA paneli (docs/11_odpornosc.md, punkt 5). Bufory DMA leżą w pamięci wewnętrznej:
// 8 bitów z podwójnym buforem to ok. 134 KB, 6 bitów ok. 104 KB, pojedynczy bufor ok. połowy. Pojedynczy bufor
// jest rysowany na wyświetlanym obrazie (możliwe drobne zakłócenia przy zmianie klatki). Tryb 0 to dotychczasowy.
constexpr int kPanelMemoryModes = 5;
struct PanelMemory {
  int bits;
  bool doubleBuffer;
  int approxKb;  // bufory DMA wraz z deskryptorami, wyliczone ze wzoru biblioteki (nie pomiar)
};
PanelMemory panelMemory(int mode);
const char* panelMemoryName(int mode);

struct DeviceConfig {
  std::string wifiName;
  std::string wifiPassword;
  // Druga sieć z wyprzedzeniem (przeprowadzka): tablica próbuje ostatniej działającej, potem drugiej
  // (firmware/logika/wifi_sieci). Zapis w pamięci: osobny klucz, stary zapis jednej sieci działa bez zmian.
  std::string wifi2Name;
  std::string wifi2Password;
  int wifiPreferred = 0;  // którą sieć próbować pierwszą (0 albo 1): ostatnia, z którą się połączono
  std::string token;  // token odczytu prywatnego repo
  Settings settings = firstRunSettings();
  PanelLayout layout;
  int colorOrder = 0;
  int driver = 0;
  int panelMemory = 1;  // domyślnie 6 bitów, podwójny bufor; tryb pamięci buforów paneli (panelMemory())
  int fetchMinutes = 30;
  std::string lastIp;  // ostatni adres tablicy w sieci domowej (pokazywany w ustawieniach, nie zapisywany z formularza)
  // Pomiary watomierzem z gniazdka (docs/INSTRUKCJA.md), 0 = brak kalibracji.
  double wattsBlack = 0;
  double wattsGray = 0;

  // Pierwsze uruchomienie: niska jasność, dopóki ktoś jej świadomie nie podniesie.
  static Settings firstRunSettings();
  bool hasWifi() const { return !wifiName.empty(); }
  bool hasWifi2() const { return hasWifi() && !wifi2Name.empty(); }
  int wifiCount() const { return hasWifi2() ? 2 : hasWifi() ? 1 : 0; }
};

// Siec i token zapisujemy jednym kluczem pamieci, zeby przerwany zapis (zanik zasilania) nie zostawil
// nowej nazwy sieci ze starym haslem. Odczyt zwraca false dla uciętego albo uszkodzonego wpisu.
std::string packCredentials(std::string_view wifiName, std::string_view wifiPassword, std::string_view token);
bool unpackCredentials(std::string_view packed, std::string& wifiName, std::string& wifiPassword, std::string& token);

std::string urlDecode(std::string_view text);
std::string htmlEscape(std::string_view text);
// Wartość pola z treści "a=1&b=2" (zdekodowana). found = false, gdy pola nie ma.
std::string formField(std::string_view body, std::string_view name, bool& found);

// Wpisuje do `config` pola formularza. Pola puste dla sekretów zostawiają dotychczasową wartość,
// liczby poza zakresem są przycinane albo pomijane. Zwraca pusty napis albo opis problemu.
// Sieć zmienia się tylko przy polu "zmien_siec" (nowa_siec, nowe_haslo, siec_otwarta); druga sieć tak samo przy
// "zmien_siec2" (nowa_siec2, nowe_haslo2, siec2_otwarta) i jest usuwana przez "usun_siec2"; token tylko przy
// "zmien_token" (nowy_token); samo wypełnione pole (autouzupełnianie) jest pomijane, a `notes` (jeśli podane)
// dostaje o tym uwagę dla strony potwierdzenia.
std::string applyForm(DeviceConfig& config, std::string_view body, std::string* notes = nullptr);

// Cała strona ustawień (HTML). `notice` pokazywany u góry. `attempts` (opcjonalnie): wynik ostatniej próby połączenia
// z każdą siecią w tym uruchomieniu (tylko RAM); pokazywany pod nazwami sieci, bez haseł.
std::string settingsPage(const DeviceConfig& config, std::string_view version, std::string_view notice,
                         const WifiAttempts* attempts = nullptr);

}  // namespace fw
}  // namespace tablica
