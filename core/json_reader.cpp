#include "json_reader.h"

#include <cmath>
#include <cstdlib>

namespace tablica {
namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }

int hexValue(char c) {
  if (isDigit(c)) return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

void appendUtf8(std::string& out, unsigned code) {
  if (code < 0x80) {
    out += static_cast<char>(code);
  } else if (code < 0x800) {
    out += static_cast<char>(0xC0 | (code >> 6));
    out += static_cast<char>(0x80 | (code & 0x3F));
  } else {
    out += static_cast<char>(0xE0 | (code >> 12));
    out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (code & 0x3F));
  }
}

}  // namespace

void JsonReader::space() {
  while (pos_ < text_.size() &&
         (text_[pos_] == ' ' || text_[pos_] == '\n' || text_[pos_] == '\r' || text_[pos_] == '\t')) {
    ++pos_;
  }
}

char JsonReader::peek() {
  space();
  return pos_ < text_.size() ? text_[pos_] : '\0';
}

bool JsonReader::fail() {
  ok_ = false;
  return false;
}

bool JsonReader::atEnd() {
  space();
  return pos_ == text_.size();
}

bool JsonReader::enter(char open) {
  if (!ok_) return false;
  if (peek() != open) {
    skip();
    return false;
  }
  if (depth_ >= kMaxDepth) return fail();
  ++depth_;
  ++pos_;
  return true;
}

bool JsonReader::close(char closing) {
  if (peek() != closing) return false;
  ++pos_;
  return true;
}

bool JsonReader::next(char closing) {
  if (!ok_) return false;
  const char c = peek();
  if (c == ',') {
    ++pos_;
    return true;
  }
  if (c != closing) return fail();
  ++pos_;
  return false;
}

bool JsonReader::readKey(std::string& key) {
  if (peek() != '"' || !readString(&key)) return fail();
  if (peek() != ':') return fail();
  ++pos_;
  return true;
}

// Zakłada, że pos_ stoi na cudzysłowie. out == nullptr: tylko przejście przez napis.
bool JsonReader::readString(std::string* out) {
  ++pos_;
  if (out != nullptr) out->clear();
  while (pos_ < text_.size()) {
    char c = text_[pos_++];
    if (c == '"') return true;
    if (static_cast<unsigned char>(c) < 0x20) return fail();
    if (c == '\\') {
      if (pos_ >= text_.size()) return fail();
      c = text_[pos_++];
      switch (c) {
        case '"':
        case '\\':
        case '/': break;
        case 'b': c = '\b'; break;
        case 'f': c = '\f'; break;
        case 'n': c = '\n'; break;
        case 'r': c = '\r'; break;
        case 't': c = '\t'; break;
        case 'u': {
          if (text_.size() - pos_ < 4) return fail();
          unsigned code = 0;
          for (int i = 0; i < 4; ++i) {
            const int v = hexValue(text_[pos_++]);
            if (v < 0) return fail();
            code = code * 16 + static_cast<unsigned>(v);
          }
          if (out != nullptr) appendUtf8(*out, code);
          continue;
        }
        default: return fail();
      }
    }
    if (out != nullptr) *out += c;
  }
  return fail();
}

bool JsonReader::literal(std::string_view word) {
  if (text_.substr(pos_, word.size()) != word) return fail();
  pos_ += word.size();
  return true;
}

bool JsonReader::number(double& out) {
  if (!ok_) return false;
  const char first = peek();
  if (first != '-' && !isDigit(first)) {
    skip();
    return false;
  }
  const std::size_t start = pos_;
  auto digits = [this]() {
    const std::size_t from = pos_;
    while (pos_ < text_.size() && isDigit(text_[pos_])) ++pos_;
    return pos_ > from;
  };
  if (text_[pos_] == '-') ++pos_;
  if (!digits()) return fail();
  if (pos_ < text_.size() && text_[pos_] == '.') {
    ++pos_;
    if (!digits()) return fail();
  }
  if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
    ++pos_;
    if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
    if (!digits()) return fail();
  }
  const std::string copy(text_.substr(start, pos_ - start));
  const double value = std::strtod(copy.c_str(), nullptr);
  if (!std::isfinite(value)) return false;
  out = value;
  return true;
}

bool JsonReader::string(std::string& out) {
  if (!ok_) return false;
  if (peek() != '"') {
    skip();
    return false;
  }
  return readString(&out);
}

bool JsonReader::boolean(bool& out) {
  if (!ok_) return false;
  const char c = peek();
  if (c == 't' && literal("true")) {
    out = true;
    return true;
  }
  if (c == 'f' && literal("false")) {
    out = false;
    return true;
  }
  if (ok_) skip();
  return false;
}

void JsonReader::skip() {
  if (!ok_) return;
  const char c = peek();
  if (c == '{') {
    object([](std::string_view) {});
  } else if (c == '[') {
    array([]() {});
  } else if (c == '"') {
    readString(nullptr);
  } else if (c == 't') {
    literal("true");
  } else if (c == 'f') {
    literal("false");
  } else if (c == 'n') {
    literal("null");
  } else if (c == '-' || isDigit(c)) {
    double ignored = 0;
    number(ignored);
  } else {
    fail();
  }
}

}  // namespace tablica
