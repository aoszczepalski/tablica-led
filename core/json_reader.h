#pragma once
// Mały czytnik JSON bez bibliotek i bez wyjątków. Czyta tekst po kolei, bez budowania drzewa,
// więc na tablicy nie zajmuje dodatkowej pamięci.
#include <string>
#include <string_view>

namespace tablica {

class JsonReader {
 public:
  explicit JsonReader(std::string_view text) : text_(text) {}

  // false po pierwszym błędzie składni; potem wszystkie odczyty nic nie robią.
  bool ok() const { return ok_; }
  // true, gdy po przeczytanej wartości zostały już tylko odstępy.
  bool atEnd();

  // Każdy odczyt zjada następną wartość, nawet gdy ma inny typ (wtedy zwraca false).

  // Dla obiektu wywołuje field(klucz) dla każdego pola. Pole, którego field nie przeczyta, jest pomijane.
  template <class Field>
  bool object(Field field) {
    if (!enter('{')) return false;
    if (!close('}')) {
      std::string key;
      do {
        if (!readKey(key)) break;
        const std::size_t before = pos_;
        field(std::string_view(key));
        if (ok_ && pos_ == before) skip();
      } while (next('}'));
    }
    --depth_;
    return ok_;
  }

  // Dla tablicy wywołuje element() dla każdej pozycji.
  template <class Element>
  bool array(Element element) {
    if (!enter('[')) return false;
    if (!close(']')) {
      do {
        const std::size_t before = pos_;
        element();
        if (ok_ && pos_ == before) skip();
      } while (next(']'));
    }
    --depth_;
    return ok_;
  }

  bool number(double& out);
  bool string(std::string& out);
  bool boolean(bool& out);
  void skip();

 private:
  static constexpr int kMaxDepth = 32;

  void space();
  char peek();
  bool fail();
  bool enter(char open);
  bool close(char closing);
  // Po elemencie: true dla przecinka (jest następny), false dla nawiasu zamykającego albo błędu.
  bool next(char closing);
  bool readKey(std::string& key);
  bool readString(std::string* out);
  bool literal(std::string_view word);

  std::string_view text_;
  std::size_t pos_ = 0;
  int depth_ = 0;
  bool ok_ = true;
};

}  // namespace tablica
