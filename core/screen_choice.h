#pragma once
// Wybór ekranów w pilocie: grupa (NOTOWANIA, HEAT MAPY, OMOWIENIA, KALENDARZ, ŚWIAT, INNE) i widok w grupie. Jedna tabela
// opisuje wszystkie kafle: dodanie ekranu to zmiana wpisu (programmed, screen, board), bez zmian w pilocie
// i w poleceniach. Nowe wiersze tylko na końcu tabeli, identyfikatory starych bez zmian (zapis w pamięci nieulotnej to
// "1:identyfikator", numery wierszy idą w Remote::choice i w wyborDost). Wybrany na stałe ekran zostaje na tablicy do
// zmiany przez właściciela i przeżywa restart (Settings::pinnedGroup i pinnedView). Wybór na czas (kPinScreen z minutami)
// wygasa i nie jest zapisywany. Opis wyboru: docs/01_ekrany.md, układ strony: docs/17_pilot_uklad.md.
#include <cstdint>
#include <string>
#include <string_view>

#include "scheduler.h"
#include "settings.h"

namespace tablica {

struct BoardData;

// Strona pilota pokazuje trzy sekcje: Rynki (grupy 0 do 3), Świat i niebo (kWorld), Inne (kOther).
enum class ChoiceGroup : uint8_t { kQuotes = 0, kHeat = 1, kDiscussions = 2, kCalendar = 3, kWorld = 4, kOther = 5 };
constexpr int kChoiceGroups = 6;
constexpr int kChoiceEntries = 18;  // liczba wierszy tabeli (strona pilota ma tę samą listę, pilnuje tego test)

// Czego wpis potrzebuje, żeby jego przycisk działał (poza tym, że ekran jest zaprogramowany).
enum class ChoiceNeed : uint8_t {
  kNothing,
  kHeatBoard,  // heatEnabled w ustawieniach i wczytana plansza o numerze `board`
  kSpolkiWig20,  // wczytany spolki.json z pozycjami WIG20
  kSpolkiMag7,   // wczytany spolki.json z pozycjami MAG 7
  kCalendarData,  // wczytany kalendarz.json z co najmniej jednym wpisem
  kF8Enabled,     // próby F8 włączone w ustawieniach (Settings::f8Enabled)
  kDrawing,       // rysowanie: pamięć na płótno jest dostępna (ChoiceAvailability::drawingReady)
  kCustomText,    // zapisany własny napis albo trwające odliczanie (ChoiceAvailability::customPages)
};

// Kody są częścią odpowiedzi /api/stan (wyborDost), strona pilota ma do nich teksty.
enum class ChoiceStatus : uint8_t {
  kAvailable = 0,
  kNotProgrammed = 1,  // ekran jeszcze nie istnieje w rdzeniu
  kDisabled = 2,       // wyłączone w ustawieniach
  kNoData = 3,         // brak danych (plik albo plansza)
  kWaiting = 4,        // dane jeszcze nie pobrane od startu: nie wiadomo, czy są
};

struct ChoiceEntry {
  ChoiceGroup group;
  int view;         // numer widoku w grupie (kolejność przycisków)
  const char* id;   // trwały identyfikator (zapis w pamięci nieulotnej), nie zmieniać po wydaniu
  bool programmed;  // false: ekranu jeszcze nie ma w rdzeniu, przycisk nieaktywny
  Screen screen;    // ekran do pokazania (ważne, gdy programmed)
  int board;        // plansza heat map albo -1
  ChoiceNeed need;
  bool timedOnly;  // tylko wybór na czas: "na stałe" odrzucone i nigdy niezapisywane (F8: stałe odpytywanie adsb.fi)
};

// Co tablica ma teraz do pokazania. Domyślnie nic (przycisk zależny od danych jest wtedy nieaktywny).
constexpr int kBoardsUnknown = -1;
struct ChoiceAvailability {
  int heatBoards = 0;  // liczba plansz w wczytanym heatmapy.json, kBoardsUnknown: jeszcze nie wiadomo
  int spolkiWig20 = 0;  // liczba pozycji WIG20 w wczytanym spolki.json, kBoardsUnknown: jeszcze nie wiadomo
  int spolkiMag7 = 0;   // liczba pozycji MAG 7 jak wyżej
  int calendarEvents = 0;  // liczba wpisów w wczytanym kalendarz.json, kBoardsUnknown: jeszcze nie wiadomo
  bool drawingReady = false;  // rysowanie: tablica ma pamięć (PSRAM) na płótno, wybór na czas możliwy
  int drawingPinned = 0;      // rysowanie: 1, gdy jest zapisany rysunek do pokazywania na stałe (wczytany do pamięci)
  int customPages = 0;        // napis i trwające odliczania (core/custom_content), 0: nie ma czego pokazać
};

const ChoiceEntry& choiceEntry(int index);   // index 0..kChoiceEntries-1
int choiceIndex(int group, int view);        // -1, gdy w tabeli nie ma takiej pary
int choiceIndexFromId(std::string_view id);  // -1, gdy nieznany
// Czy wybór wiersza wolno zapisać w pamięci nieulotnej (nie NOTOWANIA, nie wiersz tylko na czas).
bool choicePersistable(int index);
ChoiceStatus choiceStatus(int index, const Settings& settings, const ChoiceAvailability& avail);
// dataSettled: był już udany odczyt danych od startu (bez tego brak pliku heat map to jeszcze "nie wiadomo").
ChoiceAvailability choiceAvailability(const BoardData& data, bool dataSettled);
// To samo z osobnym "rozstrzygnięciem" dla każdego pliku: spolki.json i kalendarz.json pobiera tablica osobno od dane.json
// (firmware/logika/pliki_dodatkowe.h), więc "nie wiadomo" trwa do pierwszej odpowiedzi o tym właśnie pliku.
ChoiceAvailability choiceAvailability(const BoardData& data, bool heatSettled, bool spolkiSettled, bool calendarSettled);

// Zapis wyboru w pamięci nieulotnej: pusty napis (brak wyboru) albo "1:identyfikator". Wersja w napisie pozwala
// zmienić format później; napis nieznany, uszkodzony albo z nieznanym identyfikatorem daje brak wyboru (-1).
std::string pinnedChoiceText(int index);
int pinnedChoiceFromText(std::string_view text);

}  // namespace tablica
