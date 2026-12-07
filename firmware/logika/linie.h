#pragma once
// Lista wierszy tekstu ze stałymi buforami: clear() niczego nie zwalnia, a kolejne push_back wpisuje tekst do już
// posiadanego napisu (jego pojemność zostaje). Zastępuje std::vector<std::string> w stanie pilota, który jest budowany
// co sekundę: zwykły wektor zwalnia i alokuje te same małe bloki przy każdym obiegu, co rozdrabnia pamięć wewnętrzną.
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "tekst_pierscien.h"

namespace tablica {
namespace fw {

class LineList {
 public:
  LineList() = default;
  LineList(const LineList& other) { copyFrom(other); }
  LineList(LineList&& other) noexcept : pool_(std::move(other.pool_)), used_(other.used_), maxBytes_(other.maxBytes_) { other.used_ = 0; }
  LineList& operator=(const LineList& other) {
    if (this != &other) copyFrom(other);
    return *this;
  }
  LineList& operator=(LineList&& other) noexcept {
    if (this != &other) {
      pool_ = std::move(other.pool_);
      used_ = other.used_;
      maxBytes_ = other.maxBytes_;
      other.used_ = 0;
    }
    return *this;
  }
  LineList& operator=(const std::vector<std::string>& lines) {
    used_ = 0;
    for (const std::string& line : lines) push_back(std::string_view(line));
    return *this;
  }
  LineList& operator=(std::initializer_list<std::string> lines) {
    used_ = 0;
    for (const std::string& line : lines) push_back(std::string_view(line));
    return *this;
  }

  void clear() { used_ = 0; }  // napisy zostają w rezerwie razem z pojemnością
  // Rezerwuje od razu `lines` wierszy po `bytesPerLine` bajtów i od tej chwili skraca dłuższe wiersze do tej długości
  // (bez przecinania znaku UTF-8). Wołać raz, na starcie, w zakresie ModelInPsram: wtedy wszystkie bufory są w PSRAM,
  // a dopisywanie wierszy nigdy nie alokuje (inaczej lista rośnie wiersz po wierszu w pamięci wewnętrznej, przez godziny).
  void reserve(size_t lines, size_t bytesPerLine) {
    pool_.reserve(lines);
    while (pool_.size() < lines) pool_.emplace_back();
    for (std::string& line : pool_) line.reserve(bytesPerLine);
    maxBytes_ = bytesPerLine;
  }
  void push_back(std::string_view text) {
    if (maxBytes_ != 0) text = truncateUtf8(text, maxBytes_);
    if (used_ == pool_.size()) pool_.emplace_back();
    pool_[used_].assign(text.data(), text.size());
    ++used_;
  }
  void push_back(const char* text) { push_back(std::string_view(text)); }
  void push_back(const std::string& text) { push_back(std::string_view(text)); }

  size_t size() const { return used_; }
  bool empty() const { return used_ == 0; }
  const std::string& operator[](size_t i) const { return pool_[i]; }
  const std::string& front() const { return pool_.front(); }
  const std::string& back() const { return pool_[used_ - 1]; }
  const std::string* begin() const { return pool_.data(); }
  const std::string* end() const { return pool_.data() + used_; }
  void swap(LineList& other) noexcept {
    pool_.swap(other.pool_);
    std::swap(used_, other.used_);
    std::swap(maxBytes_, other.maxBytes_);
  }
  // Pojemność napisów w rezerwie (bajty), do Diagnostyki.
  size_t reservedBytes() const {
    size_t sum = 0;
    for (const std::string& s : pool_) sum += s.capacity();
    return sum;
  }

 private:
  void copyFrom(const LineList& other) {
    used_ = 0;
    for (size_t i = 0; i < other.used_; ++i) push_back(std::string_view(other.pool_[i]));
  }
  std::vector<std::string> pool_;
  size_t used_ = 0;
  size_t maxBytes_ = 0;  // 0: bez limitu długości wiersza
};

}  // namespace fw
}  // namespace tablica
