#pragma once
// Pierścień krótkich wpisów tekstowych o stałej liczbie slotów i stałej długości (Diagnostyka: pamięć co 10 minut, etapy
// startu, ostatnie pobrania, zacięcia klatek). Wszystkie sloty są rezerwowane raz, w init() (na tablicy w zakresie
// ModelInPsram, czyli w PSRAM), a push() tylko kopiuje tekst do już zarezerwowanej pojemności: nie alokuje i niczego nie
// zwalnia. Wcześniej każdy nowy wpis był osobnym blokiem w pamięci wewnętrznej tworzonym dopiero przy pierwszym użyciu
// slotu, więc pamięć wewnętrzna kurczyła się przez godziny, aż lista się zapełniła (docs/11_odpornosc.md).
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace tablica {
namespace fw {

// Skraca tekst do najwyżej `maxBytes` bajtów, nie przecinając znaku UTF-8 w środku.
inline std::string_view truncateUtf8(std::string_view text, std::size_t maxBytes) {
  if (text.size() <= maxBytes) return text;
  std::size_t n = maxBytes;
  while (n > 0 && (static_cast<unsigned char>(text[n]) & 0xC0) == 0x80) --n;
  return text.substr(0, n);
}

class TextRing {
 public:
  // Rezerwuje `slots` wpisów po `bytes` bajtów. Wołać raz, na starcie. Ponowne wołanie czyści pierścień.
  void init(std::size_t slots, std::size_t bytes) {
    slots_.clear();
    slots_.resize(slots);
    for (std::string& slot : slots_) slot.reserve(bytes);
    bytes_ = bytes;
    next_ = 0;
    total_ = 0;
  }
  bool ready() const { return !slots_.empty(); }

  // Dopisuje wpis (najstarszy znika, gdy pierścień pełny). Tekst dłuższy niż slot jest skracany. Bez alokacji.
  void push(std::string_view text) {
    if (slots_.empty()) return;
    const std::string_view cut = truncateUtf8(text, bytes_);
    slots_[next_].assign(cut.data(), cut.size());
    next_ = (next_ + 1) % slots_.size();
    ++total_;
  }

  // Ile wpisów jest teraz (do liczby slotów) i ile zapisano od początku.
  std::size_t size() const { return total_ < slots_.size() ? static_cast<std::size_t>(total_) : slots_.size(); }
  uint32_t total() const { return total_; }
  // Wpis o numerze i od najstarszego z zachowanych (0) do najnowszego (size() - 1).
  const std::string& at(std::size_t i) const {
    const std::size_t first = total_ < slots_.size() ? 0 : next_;
    return slots_[(first + i) % slots_.size()];
  }
  // Suma pojemności slotów (bajty): stała po init(), do testu "niczego nie przybyło".
  std::size_t capacityBytes() const {
    std::size_t sum = 0;
    for (const std::string& slot : slots_) sum += slot.capacity();
    return sum;
  }

 private:
  std::vector<std::string> slots_;
  std::size_t bytes_ = 0;
  std::size_t next_ = 0;
  uint32_t total_ = 0;
};

}  // namespace fw
}  // namespace tablica
