#include "engine/renderer/mini_json.h"

#include <cctype>
#include <cstdlib>
#include <sstream>
#include <utility>

namespace engine::renderer::detail {

const JsonValue* JsonValue::Find(const std::string& key) const {
  if (type != JsonType::kObject) {
    return nullptr;
  }
  auto it = object_val.find(key);
  if (it == object_val.end()) {
    return nullptr;
  }
  return &it->second;
}

namespace {

class JsonParser {
 public:
  explicit JsonParser(const std::string& input) : src_(input) {}

  bool Parse(JsonValue* out_root, std::string* out_error) {
    SkipWhitespace();
    if (!ParseValue(out_root, out_error)) {
      return false;
    }
    SkipWhitespace();
    if (pos_ != src_.size()) {
      return Fail("Unexpected trailing characters after JSON root", out_error);
    }
    return true;
  }

 private:
  void SkipWhitespace() {
    while (pos_ < src_.size()) {
      const char ch = src_[pos_];
      if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
        if (ch == '\n') {
          ++line_;
          col_ = 1;
        } else {
          ++col_;
        }
        ++pos_;
      } else {
        break;
      }
    }
  }

  void Advance(std::size_t count = 1) {
    for (std::size_t i = 0; i < count && pos_ < src_.size(); ++i) {
      if (src_[pos_] == '\n') {
        ++line_;
        col_ = 1;
      } else {
        ++col_;
      }
      ++pos_;
    }
  }

  bool Fail(const std::string& msg, std::string* out_error) const {
    if (out_error != nullptr) {
      std::ostringstream ss;
      ss << "JSON parse error at line " << line_ << ", col " << col_ << ": " << msg;
      *out_error = ss.str();
    }
    return false;
  }

  bool ParseValue(JsonValue* out_val, std::string* out_error) {
    SkipWhitespace();
    if (pos_ >= src_.size()) {
      return Fail("Unexpected end of input", out_error);
    }
    const char ch = src_[pos_];
    if (ch == '{') {
      return ParseObject(out_val, out_error);
    }
    if (ch == '[') {
      return ParseArray(out_val, out_error);
    }
    if (ch == '"') {
      out_val->type = JsonType::kString;
      return ParseString(&out_val->string_val, out_error);
    }
    if (ch == 't' && src_.compare(pos_, 4, "true") == 0) {
      Advance(4);
      out_val->type = JsonType::kBool;
      out_val->bool_val = true;
      return true;
    }
    if (ch == 'f' && src_.compare(pos_, 5, "false") == 0) {
      Advance(5);
      out_val->type = JsonType::kBool;
      out_val->bool_val = false;
      return true;
    }
    if (ch == 'n' && src_.compare(pos_, 4, "null") == 0) {
      Advance(4);
      out_val->type = JsonType::kNull;
      return true;
    }
    if (ch == '-' || std::isdigit(static_cast<unsigned char>(ch))) {
      return ParseNumber(out_val, out_error);
    }
    return Fail(std::string("Unexpected character '") + ch + "'", out_error);
  }

  bool ParseString(std::string* out_str, std::string* out_error) {
    if (pos_ >= src_.size() || src_[pos_] != '"') {
      return Fail("Expected '\"'", out_error);
    }
    Advance();
    out_str->clear();

    while (pos_ < src_.size()) {
      const char ch = src_[pos_];
      if (ch == '"') {
        Advance();
        return true;
      }
      if (ch == '\\') {
        Advance();
        if (pos_ >= src_.size()) {
          return Fail("Unterminated escape sequence", out_error);
        }
        const char esc = src_[pos_];
        Advance();
        switch (esc) {
          case '"':
          case '\\':
          case '/':
            out_str->push_back(esc);
            break;
          case 'b':
            out_str->push_back('\b');
            break;
          case 'f':
            out_str->push_back('\f');
            break;
          case 'n':
            out_str->push_back('\n');
            break;
          case 'r':
            out_str->push_back('\r');
            break;
          case 't':
            out_str->push_back('\t');
            break;
          case 'u': {
            if (pos_ + 4 > src_.size()) {
              return Fail("Invalid \\u escape", out_error);
            }
            unsigned int code = 0;
            for (int i = 0; i < 4; ++i) {
              const char h = src_[pos_ + static_cast<std::size_t>(i)];
              if (!std::isxdigit(static_cast<unsigned char>(h))) {
                return Fail("Invalid hex digit in \\u escape", out_error);
              }
              code <<= 4u;
              if (h >= '0' && h <= '9') {
                code |= static_cast<unsigned int>(h - '0');
              } else if (h >= 'a' && h <= 'f') {
                code |= static_cast<unsigned int>(10 + h - 'a');
              } else {
                code |= static_cast<unsigned int>(10 + h - 'A');
              }
            }
            Advance(4);
            if (code <= 0x7Fu) {
              out_str->push_back(static_cast<char>(code));
            } else if (code <= 0x7FFu) {
              out_str->push_back(static_cast<char>(0xC0u | (code >> 6u)));
              out_str->push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
            } else {
              out_str->push_back(static_cast<char>(0xE0u | (code >> 12u)));
              out_str->push_back(static_cast<char>(0x80u | ((code >> 6u) & 0x3Fu)));
              out_str->push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
            }
            break;
          }
          default:
            return Fail("Unknown escape character", out_error);
        }
      } else {
        if (static_cast<unsigned char>(ch) < 0x20u) {
          return Fail("Unescaped control character in string", out_error);
        }
        out_str->push_back(ch);
        Advance();
      }
    }
    return Fail("Unterminated string", out_error);
  }

  bool ParseNumber(JsonValue* out_val, std::string* out_error) {
    const std::size_t start = pos_;
    if (src_[pos_] == '-') {
      Advance();
    }
    if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
      return Fail("Invalid number", out_error);
    }
    if (src_[pos_] == '0') {
      Advance();
    } else {
      while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
        Advance();
      }
    }
    if (pos_ < src_.size() && src_[pos_] == '.') {
      Advance();
      if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
        return Fail("Invalid fraction in number", out_error);
      }
      while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
        Advance();
      }
    }
    if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
      Advance();
      if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) {
        Advance();
      }
      if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
        return Fail("Invalid exponent in number", out_error);
      }
      while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
        Advance();
      }
    }

    const std::string token = src_.substr(start, pos_ - start);
    char* end_ptr = nullptr;
    const double num = std::strtod(token.c_str(), &end_ptr);
    if (end_ptr == token.c_str()) {
      return Fail("Failed to parse number", out_error);
    }
    out_val->type = JsonType::kNumber;
    out_val->number_val = num;
    return true;
  }

  bool ParseArray(JsonValue* out_val, std::string* out_error) {
    Advance();  // '['
    out_val->type = JsonType::kArray;
    out_val->array_val.clear();

    SkipWhitespace();
    if (pos_ < src_.size() && src_[pos_] == ']') {
      Advance();
      return true;
    }

    while (true) {
      JsonValue elem;
      if (!ParseValue(&elem, out_error)) {
        return false;
      }
      out_val->array_val.push_back(std::move(elem));
      SkipWhitespace();
      if (pos_ >= src_.size()) {
        return Fail("Unterminated array", out_error);
      }
      if (src_[pos_] == ']') {
        Advance();
        return true;
      }
      if (src_[pos_] != ',') {
        return Fail("Expected ',' or ']' in array", out_error);
      }
      Advance();
    }
  }

  bool ParseObject(JsonValue* out_val, std::string* out_error) {
    Advance();  // '{'
    out_val->type = JsonType::kObject;
    out_val->object_val.clear();

    SkipWhitespace();
    if (pos_ < src_.size() && src_[pos_] == '}') {
      Advance();
      return true;
    }

    while (true) {
      SkipWhitespace();
      if (pos_ >= src_.size() || src_[pos_] != '"') {
        return Fail("Expected string key in object", out_error);
      }
      std::string key;
      if (!ParseString(&key, out_error)) {
        return false;
      }
      SkipWhitespace();
      if (pos_ >= src_.size() || src_[pos_] != ':') {
        return Fail("Expected ':' after object key", out_error);
      }
      Advance();

      JsonValue val;
      if (!ParseValue(&val, out_error)) {
        return false;
      }
      out_val->object_val[std::move(key)] = std::move(val);

      SkipWhitespace();
      if (pos_ >= src_.size()) {
        return Fail("Unterminated object", out_error);
      }
      if (src_[pos_] == '}') {
        Advance();
        return true;
      }
      if (src_[pos_] != ',') {
        return Fail("Expected ',' or '}' in object", out_error);
      }
      Advance();
    }
  }

  const std::string& src_;
  std::size_t pos_ = 0;
  std::size_t line_ = 1;
  std::size_t col_ = 1;
};

}  // namespace

bool ParseJson(const std::string& text, JsonValue* out_root, std::string* out_error) {
  if (out_root == nullptr) {
    if (out_error != nullptr) {
      *out_error = "Json parser requires non-null output";
    }
    return false;
  }
  JsonParser parser(text);
  return parser.Parse(out_root, out_error);
}

}  // namespace engine::renderer::detail
