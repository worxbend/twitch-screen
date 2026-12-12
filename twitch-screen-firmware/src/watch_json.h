#pragma once

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace watch {

inline bool appendStr(char *dst, size_t cap, size_t &pos, const char *s) {
  if (!dst || cap == 0 || pos >= cap) return false;
  if (!s) s = "";
  const size_t n = strlen(s);
  if (pos + n >= cap) return false;
  memcpy(dst + pos, s, n);
  pos += n;
  dst[pos] = '\0';
  return true;
}

inline bool appendChar(char *dst, size_t cap, size_t &pos, char ch) {
  if (!dst || pos + 1 >= cap) return false;
  dst[pos++] = ch;
  dst[pos] = '\0';
  return true;
}

__attribute__((format(printf, 4, 5)))
inline bool appendf(char *dst, size_t cap, size_t &pos, const char *fmt, ...) {
  if (!dst || pos >= cap) return false;
  va_list ap;
  va_start(ap, fmt);
  const int n = vsnprintf(dst + pos, cap - pos, fmt, ap);
  va_end(ap);
  if (n < 0 || static_cast<size_t>(n) >= cap - pos) return false;
  pos += static_cast<size_t>(n);
  return true;
}

inline bool jsonEscapeAppend(char *dst, size_t cap, size_t &pos, const char *src) {
  if (!appendChar(dst, cap, pos, '"')) return false;
  if (src) {
    for (size_t i = 0; src[i] != '\0'; ++i) {
      const unsigned char c = static_cast<unsigned char>(src[i]);
      if (c == '"') {
        if (!appendStr(dst, cap, pos, "\\\"")) return false;
      } else if (c == '\\') {
        if (!appendStr(dst, cap, pos, "\\\\")) return false;
      } else if (c == '\b') {
        if (!appendStr(dst, cap, pos, "\\b")) return false;
      } else if (c == '\f') {
        if (!appendStr(dst, cap, pos, "\\f")) return false;
      } else if (c == '\n') {
        if (!appendStr(dst, cap, pos, "\\n")) return false;
      } else if (c == '\r') {
        if (!appendStr(dst, cap, pos, "\\r")) return false;
      } else if (c == '\t') {
        if (!appendStr(dst, cap, pos, "\\t")) return false;
      } else if (c < 0x20) {
        if (!appendf(dst, cap, pos, "\\u%04x", static_cast<unsigned>(c))) return false;
      } else {
        if (!appendChar(dst, cap, pos, static_cast<char>(c))) return false;
      }
    }
  }
  return appendChar(dst, cap, pos, '"');
}

class JsonDoc {
 public:
  static constexpr size_t MAX_INPUT = 4096;
  static constexpr size_t MAX_TOKENS = 96;
  static constexpr size_t MAX_DEPTH = 12;

  enum class TokType : uint8_t {
    None = 0,
    Object,
    Array,
    String,
    Number,
    Bool,
    Null
  };

  struct Token {
    TokType type = TokType::None;
    uint16_t start = 0;
    uint16_t len = 0;
    int16_t size = 0;       // for Object: pair count; for Array: elem count; for Bool: 0/1
    int16_t nextSibling = -1; // next element/key-val peer inside parent
    int16_t firstChild = -1;  // first key (Object) or element (Array)
  };

  bool parse(const char *src, size_t len) {
    reset();
    if (!src || len == 0 || len > MAX_INPUT) return false;
    src_ = src;
    len_ = len;
    pos_ = 0;
    skipWs();
    if (parseValue(0) < 0) {
      reset();
      return false;
    }
    skipWs();
    if (pos_ != len_) {
      reset();
      return false;
    }
    return count_ > 0;
  }

  void reset() {
    src_ = nullptr;
    len_ = 0;
    pos_ = 0;
    count_ = 0;
  }

  int root() const { return count_ > 0 ? 0 : -1; }
  bool isObject(int tok = 0) const { return valid(tok) && tokens_[tok].type == TokType::Object; }
  bool isArray(int tok) const { return valid(tok) && tokens_[tok].type == TokType::Array; }
  bool isString(int tok) const { return valid(tok) && tokens_[tok].type == TokType::String; }
  bool isNumber(int tok) const { return valid(tok) && tokens_[tok].type == TokType::Number; }
  bool isBool(int tok) const { return valid(tok) && tokens_[tok].type == TokType::Bool; }
  bool isNull(int tok) const { return valid(tok) && tokens_[tok].type == TokType::Null; }

  int objectCount(int obj = 0) const {
    return isObject(obj) ? tokens_[obj].size : 0;
  }

  // Note: for Object, child tokens alternate key, value linked via nextSibling.
  // Specifically, object pairs are stored with keyToken.nextSibling = valToken?
  // Let's keep direct linear navigation: keyTok -> valTok is keyTok + 1 is NOT guaranteed if nested!
  // Instead, store pair value index in a dedicated field or make pair linking explicit.
  int objectKey(int obj, int index) const {
    if (!isObject(obj) || index < 0 || index >= tokens_[obj].size) return -1;
    int k = tokens_[obj].firstChild;
    for (int i = 0; i < index && k >= 0; ++i) {
      const int v = pairValues_[k];
      k = valid(v) ? tokens_[v].nextSibling : -1;
    }
    return k;
  }

  int objectVal(int obj, int index) const {
    const int k = objectKey(obj, index);
    return valid(k) ? pairValues_[k] : -1;
  }

  int find(const char *key, int obj = 0) const {
    if (!key || !isObject(obj)) return -1;
    int k = tokens_[obj].firstChild;
    for (int i = 0; i < tokens_[obj].size && valid(k); ++i) {
      if (tokenEquals(k, key)) return pairValues_[k];
      const int v = pairValues_[k];
      k = valid(v) ? tokens_[v].nextSibling : -1;
    }
    return -1;
  }

  int arraySize(int arr) const {
    return isArray(arr) ? tokens_[arr].size : 0;
  }

  int arrayElem(int arr, int index) const {
    if (!isArray(arr) || index < 0 || index >= tokens_[arr].size) return -1;
    int c = tokens_[arr].firstChild;
    for (int i = 0; i < index && valid(c); ++i) {
      c = tokens_[c].nextSibling;
    }
    return c;
  }

  bool tokenEquals(int tok, const char *lit) const {
    if (!valid(tok) || !lit) return false;
    char buf[128];
    if (!asString(tok, buf, sizeof(buf))) return false;
    return strcmp(buf, lit) == 0;
  }

  bool asString(int tok, char *out, size_t cap) const {
    if (!isString(tok) || !out || cap == 0) return false;
    const size_t start = tokens_[tok].start;
    const size_t end = start + tokens_[tok].len;
    size_t w = 0;
    for (size_t i = start; i < end; ++i) {
      char c = src_[i];
      if (c == '\\') {
        if (++i >= end) return false;
        const char esc = src_[i];
        switch (esc) {
          case '"': case '\\': case '/': c = esc; break;
          case 'b': c = '\b'; break;
          case 'f': c = '\f'; break;
          case 'n': c = '\n'; break;
          case 'r': c = '\r'; break;
          case 't': c = '\t'; break;
          case 'u': {
            if (i + 4 >= end) return false;
            uint32_t cp = 0;
            for (int k = 1; k <= 4; ++k) {
              const int hex = hexVal(src_[i + k]);
              if (hex < 0) return false;
              cp = (cp << 4) | static_cast<uint32_t>(hex);
            }
            i += 4;
            if (cp >= 0xD800 && cp <= 0xDFFF) return false;
            if (cp < 0x80) {
              c = static_cast<char>(cp);
            } else if (cp < 0x800) {
              if (w + 2 >= cap) return false;
              out[w++] = static_cast<char>(0xC0 | (cp >> 6));
              out[w++] = static_cast<char>(0x80 | (cp & 0x3F));
              continue;
            } else {
              if (w + 3 >= cap) return false;
              out[w++] = static_cast<char>(0xE0 | (cp >> 12));
              out[w++] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
              out[w++] = static_cast<char>(0x80 | (cp & 0x3F));
              continue;
            }
            break;
          }
          default: return false;
        }
      }
      if (w + 1 >= cap) return false;
      out[w++] = c;
    }
    out[w] = '\0';
    return true;
  }

  bool asBool(int tok, bool &out) const {
    if (!isBool(tok)) return false;
    out = tokens_[tok].size != 0;
    return true;
  }

  bool asInt(int tok, int32_t &out) const {
    if (!isNumber(tok) || tokens_[tok].len == 0 || tokens_[tok].len >= 32) return false;
    char buf[32];
    memcpy(buf, src_ + tokens_[tok].start, tokens_[tok].len);
    buf[tokens_[tok].len] = '\0';
    for (size_t i = 0; buf[i] != '\0'; ++i) {
      if (buf[i] == '.' || buf[i] == 'e' || buf[i] == 'E') return false;
    }
    char *endp = nullptr;
    const long v = strtol(buf, &endp, 10);
    if (!endp || *endp != '\0' || v < INT32_MIN || v > INT32_MAX) return false;
    out = static_cast<int32_t>(v);
    return true;
  }

  bool asDouble(int tok, double &out) const {
    if (!isNumber(tok) || tokens_[tok].len == 0 || tokens_[tok].len >= 48) return false;
    char buf[48];
    memcpy(buf, src_ + tokens_[tok].start, tokens_[tok].len);
    buf[tokens_[tok].len] = '\0';
    char *endp = nullptr;
    const double v = strtod(buf, &endp);
    if (!endp || *endp != '\0' || !isfinite(v)) return false;
    out = v;
    return true;
  }

  bool rawKeyEquals(int keyTokA, int keyTokB) const {
    char a[96], b[96];
    if (!asString(keyTokA, a, sizeof(a)) || !asString(keyTokB, b, sizeof(b))) return false;
    return strcmp(a, b) == 0;
  }

 private:
  bool valid(int idx) const { return idx >= 0 && static_cast<size_t>(idx) < count_; }

  static int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
  }

  void skipWs() {
    while (pos_ < len_) {
      const char c = src_[pos_];
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n') ++pos_;
      else break;
    }
  }

  int allocTok(TokType type) {
    if (count_ >= MAX_TOKENS) return -1;
    const int idx = static_cast<int>(count_++);
    tokens_[idx] = Token{};
    tokens_[idx].type = type;
    pairValues_[idx] = -1;
    return idx;
  }

  int parseValue(size_t depth) {
    if (depth >= MAX_DEPTH) return -1;
    skipWs();
    if (pos_ >= len_) return -1;
    const char c = src_[pos_];
    if (c == '{') return parseObject(depth);
    if (c == '[') return parseArray(depth);
    if (c == '"') return parseString();
    if (c == 't' || c == 'f') return parseBool();
    if (c == 'n') return parseNull();
    if (c == '-' || (c >= '0' && c <= '9')) return parseNumber();
    return -1;
  }

  int parseObject(size_t depth) {
    const int obj = allocTok(TokType::Object);
    if (obj < 0) return -1;
    tokens_[obj].start = static_cast<uint16_t>(pos_);
    ++pos_; // '{'
    skipWs();
    if (pos_ < len_ && src_[pos_] == '}') {
      ++pos_;
      tokens_[obj].len = static_cast<uint16_t>(pos_ - tokens_[obj].start);
      return obj;
    }
    int prevVal = -1;
    for (;;) {
      skipWs();
      if (pos_ >= len_ || src_[pos_] != '"') return -1;
      const int keyTok = parseString();
      if (keyTok < 0) return -1;
      // Reject duplicate keys within this object
      int existing = tokens_[obj].firstChild;
      for (int i = 0; i < tokens_[obj].size && valid(existing); ++i) {
        if (rawKeyEquals(existing, keyTok)) return -1;
        const int v = pairValues_[existing];
        existing = valid(v) ? tokens_[v].nextSibling : -1;
      }
      skipWs();
      if (pos_ >= len_ || src_[pos_] != ':') return -1;
      ++pos_;
      const int valTok = parseValue(depth + 1);
      if (valTok < 0) return -1;
      pairValues_[keyTok] = valTok;
      if (tokens_[obj].size == 0) {
        tokens_[obj].firstChild = keyTok;
      } else {
        tokens_[prevVal].nextSibling = keyTok;
      }
      prevVal = valTok;
      ++tokens_[obj].size;
      skipWs();
      if (pos_ >= len_) return -1;
      if (src_[pos_] == '}') {
        ++pos_;
        tokens_[obj].len = static_cast<uint16_t>(pos_ - tokens_[obj].start);
        return obj;
      }
      if (src_[pos_] != ',') return -1;
      ++pos_;
    }
  }

  int parseArray(size_t depth) {
    const int arr = allocTok(TokType::Array);
    if (arr < 0) return -1;
    tokens_[arr].start = static_cast<uint16_t>(pos_);
    ++pos_; // '['
    skipWs();
    if (pos_ < len_ && src_[pos_] == ']') {
      ++pos_;
      tokens_[arr].len = static_cast<uint16_t>(pos_ - tokens_[arr].start);
      return arr;
    }
    int prev = -1;
    for (;;) {
      const int elem = parseValue(depth + 1);
      if (elem < 0) return -1;
      if (tokens_[arr].size == 0) {
        tokens_[arr].firstChild = elem;
      } else {
        tokens_[prev].nextSibling = elem;
      }
      prev = elem;
      ++tokens_[arr].size;
      skipWs();
      if (pos_ >= len_) return -1;
      if (src_[pos_] == ']') {
        ++pos_;
        tokens_[arr].len = static_cast<uint16_t>(pos_ - tokens_[arr].start);
        return arr;
      }
      if (src_[pos_] != ',') return -1;
      ++pos_;
    }
  }

  int parseString() {
    if (pos_ >= len_ || src_[pos_] != '"') return -1;
    ++pos_;
    const size_t start = pos_;
    while (pos_ < len_) {
      const unsigned char c = static_cast<unsigned char>(src_[pos_]);
      if (c < 0x20) return -1;
      if (c == '"') {
        const size_t end = pos_++;
        const int tok = allocTok(TokType::String);
        if (tok < 0) return -1;
        tokens_[tok].start = static_cast<uint16_t>(start);
        tokens_[tok].len = static_cast<uint16_t>(end - start);
        // Validate escapes immediately
        char tmp[256];
        if (tokens_[tok].len < sizeof(tmp) && !asString(tok, tmp, sizeof(tmp))) return -1;
        return tok;
      }
      if (c == '\\') {
        ++pos_;
        if (pos_ >= len_) return -1;
        if (src_[pos_] == 'u') {
          if (pos_ + 4 >= len_) return -1;
          for (int k = 1; k <= 4; ++k) {
            if (hexVal(src_[pos_ + k]) < 0) return -1;
          }
          pos_ += 4;
        } else if (src_[pos_] != '"' && src_[pos_] != '\\' && src_[pos_] != '/' &&
                   src_[pos_] != 'b' && src_[pos_] != 'f' && src_[pos_] != 'n' &&
                   src_[pos_] != 'r' && src_[pos_] != 't') {
          return -1;
        }
      }
      ++pos_;
    }
    return -1;
  }

  int parseBool() {
    if (pos_ + 4 <= len_ && memcmp(src_ + pos_, "true", 4) == 0) {
      const int tok = allocTok(TokType::Bool);
      if (tok < 0) return -1;
      tokens_[tok].start = static_cast<uint16_t>(pos_);
      tokens_[tok].len = 4;
      tokens_[tok].size = 1;
      pos_ += 4;
      return tok;
    }
    if (pos_ + 5 <= len_ && memcmp(src_ + pos_, "false", 5) == 0) {
      const int tok = allocTok(TokType::Bool);
      if (tok < 0) return -1;
      tokens_[tok].start = static_cast<uint16_t>(pos_);
      tokens_[tok].len = 5;
      tokens_[tok].size = 0;
      pos_ += 5;
      return tok;
    }
    return -1;
  }

  int parseNull() {
    if (pos_ + 4 <= len_ && memcmp(src_ + pos_, "null", 4) == 0) {
      const int tok = allocTok(TokType::Null);
      if (tok < 0) return -1;
      tokens_[tok].start = static_cast<uint16_t>(pos_);
      tokens_[tok].len = 4;
      pos_ += 4;
      return tok;
    }
    return -1;
  }

  int parseNumber() {
    const size_t start = pos_;
    if (src_[pos_] == '-') ++pos_;
    if (pos_ >= len_) return -1;
    if (src_[pos_] == '0') {
      ++pos_;
      if (pos_ < len_ && isdigit(static_cast<unsigned char>(src_[pos_]))) return -1;
    } else if (isdigit(static_cast<unsigned char>(src_[pos_]))) {
      while (pos_ < len_ && isdigit(static_cast<unsigned char>(src_[pos_]))) ++pos_;
    } else {
      return -1;
    }
    if (pos_ < len_ && src_[pos_] == '.') {
      ++pos_;
      if (pos_ >= len_ || !isdigit(static_cast<unsigned char>(src_[pos_]))) return -1;
      while (pos_ < len_ && isdigit(static_cast<unsigned char>(src_[pos_]))) ++pos_;
    }
    if (pos_ < len_ && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
      ++pos_;
      if (pos_ < len_ && (src_[pos_] == '+' || src_[pos_] == '-')) ++pos_;
      if (pos_ >= len_ || !isdigit(static_cast<unsigned char>(src_[pos_]))) return -1;
      while (pos_ < len_ && isdigit(static_cast<unsigned char>(src_[pos_]))) ++pos_;
    }
    const int tok = allocTok(TokType::Number);
    if (tok < 0) return -1;
    tokens_[tok].start = static_cast<uint16_t>(start);
    tokens_[tok].len = static_cast<uint16_t>(pos_ - start);
    return tok;
  }

  const char *src_ = nullptr;
  size_t len_ = 0;
  size_t pos_ = 0;
  size_t count_ = 0;
  Token tokens_[MAX_TOKENS] = {};
  int16_t pairValues_[MAX_TOKENS] = {};
};

}  // namespace watch
