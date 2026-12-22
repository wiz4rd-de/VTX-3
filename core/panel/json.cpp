// Strict JSON reader and bounded writer, see json.h.
#include "panel/json.h"

#include <algorithm>
#include <cstring>

#include "panel/utf8.h"

namespace vtx3::json {

namespace {

int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

uint32_t hex4(const char* p) {
  uint32_t v = 0;
  for (int i = 0; i < 4; ++i) v = (v << 4) | static_cast<uint32_t>(hexValue(p[i]));
  return v;
}

// Calls put(bytes, n) once per decoded character (or raw byte) of a validated string body.
template <typename Put>
void unescapeImpl(std::string_view raw, Put&& put) {
  std::size_t i = 0;
  while (i < raw.size()) {
    const char c = raw[i];
    if (c != '\\') {
      put(&raw[i], 1);
      ++i;
      continue;
    }
    const char e = raw[i + 1];
    char one = 0;
    switch (e) {
      case '"': one = '"'; break;
      case '\\': one = '\\'; break;
      case '/': one = '/'; break;
      case 'b': one = '\b'; break;
      case 'f': one = '\f'; break;
      case 'n': one = '\n'; break;
      case 'r': one = '\r'; break;
      case 't': one = '\t'; break;
      default: break;
    }
    if (e != 'u') {
      put(&one, 1);
      i += 2;
      continue;
    }
    uint32_t cp = hex4(&raw[i + 2]);
    i += 6;
    if (cp >= 0xD800 && cp <= 0xDBFF) {
      if (i + 6 <= raw.size() && raw[i] == '\\' && raw[i + 1] == 'u') {
        const uint32_t lo = hex4(&raw[i + 2]);
        if (lo >= 0xDC00 && lo <= 0xDFFF) {
          cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
          i += 6;
        } else {
          cp = 0xFFFD;
        }
      } else {
        cp = 0xFFFD;
      }
    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
      cp = 0xFFFD;   // lone low surrogate
    }
    unsigned char buf[4];
    const std::size_t n = utf8::encode(cp, buf);
    put(reinterpret_cast<const char*>(buf), n);
  }
}

}  // namespace

uint32_t Document::push() {
  nodes_.emplace_back();
  return static_cast<uint32_t>(nodes_.size() - 1);
}

void Document::skipWs() {
  while (pos_ < n_) {
    const char c = src_[pos_];
    if (c != ' ' && c != '\t' && c != '\n' && c != '\r') return;
    ++pos_;
  }
}

bool Document::parseLiteral(const char* word) {
  const std::size_t k = std::strlen(word);
  if (n_ - pos_ < k || std::memcmp(src_ + pos_, word, k) != 0) return false;
  pos_ += k;
  return true;
}

bool Document::parseString(uint32_t& off, uint32_t& len, bool& escaped) {
  ++pos_;   // opening quote
  const std::size_t start = pos_;
  escaped = false;
  while (pos_ < n_) {
    const unsigned char c = static_cast<unsigned char>(src_[pos_]);
    if (c == '"') {
      off = static_cast<uint32_t>(start);
      len = static_cast<uint32_t>(pos_ - start);
      ++pos_;
      return true;
    }
    if (c < 0x20) return false;
    if (c == '\\') {
      escaped = true;
      if (pos_ + 1 >= n_) return false;
      const char e = src_[pos_ + 1];
      if (e == 'u') {
        if (pos_ + 6 > n_) return false;
        for (int i = 2; i < 6; ++i)
          if (hexValue(src_[pos_ + i]) < 0) return false;
        pos_ += 6;
        continue;
      }
      if (std::strchr("\"\\/bfnrt", e) == nullptr || e == '\0') return false;
      pos_ += 2;
      continue;
    }
    ++pos_;
  }
  return false;
}

bool Document::parseNumber(uint32_t& off, uint32_t& len) {
  const std::size_t start = pos_;
  auto digit = [&](std::size_t i) { return i < n_ && src_[i] >= '0' && src_[i] <= '9'; };
  if (pos_ < n_ && src_[pos_] == '-') ++pos_;
  if (!digit(pos_)) return false;
  if (src_[pos_] == '0') {
    ++pos_;
  } else {
    while (digit(pos_)) ++pos_;
  }
  if (pos_ < n_ && src_[pos_] == '.') {
    ++pos_;
    if (!digit(pos_)) return false;
    while (digit(pos_)) ++pos_;
  }
  if (pos_ < n_ && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
    ++pos_;
    if (pos_ < n_ && (src_[pos_] == '+' || src_[pos_] == '-')) ++pos_;
    if (!digit(pos_)) return false;
    while (digit(pos_)) ++pos_;
  }
  off = static_cast<uint32_t>(start);
  len = static_cast<uint32_t>(pos_ - start);
  return true;
}

bool Document::parseValue(int depth, uint32_t& out) {
  skipWs();
  if (pos_ >= n_) return false;
  const char c = src_[pos_];
  if (c == '{' || c == '[') {
    if (depth + 1 > maxDepth_) return false;
    const bool isObject = c == '{';
    const uint32_t idx = push();
    nodes_[idx].type = isObject ? Type::Object : Type::Array;
    ++pos_;
    skipWs();
    const char close = isObject ? '}' : ']';
    if (pos_ < n_ && src_[pos_] == close) {
      ++pos_;
      out = idx;
      return true;
    }
    uint32_t last = 0;
    for (;;) {
      uint32_t koff = 0, klen = 0;
      bool kesc = false;
      if (isObject) {
        skipWs();
        if (pos_ >= n_ || src_[pos_] != '"') return false;
        if (!parseString(koff, klen, kesc)) return false;
        skipWs();
        if (pos_ >= n_ || src_[pos_] != ':') return false;
        ++pos_;
      }
      uint32_t child = 0;
      if (!parseValue(depth + 1, child)) return false;
      if (isObject) {
        nodes_[child].koff = koff;
        nodes_[child].klen = klen;
        nodes_[child].keyEscaped = kesc;
      }
      if (last == 0) nodes_[idx].first = child;
      else nodes_[last].next = child;
      last = child;
      ++nodes_[idx].count;
      skipWs();
      if (pos_ >= n_) return false;
      if (src_[pos_] == ',') {
        ++pos_;
        continue;
      }
      if (src_[pos_] == close) {
        ++pos_;
        break;
      }
      return false;
    }
    if (isObject && duplicateKeys(nodes_[idx])) return false;
    out = idx;
    return true;
  }
  const uint32_t idx = push();
  Node n;
  if (c == '"') {
    n.type = Type::String;
    if (!parseString(n.off, n.len, n.escaped)) return false;
  } else if (c == '-' || (c >= '0' && c <= '9')) {
    n.type = Type::Number;
    if (!parseNumber(n.off, n.len)) return false;
  } else if (c == 't') {
    n.type = Type::True;
    if (!parseLiteral("true")) return false;
  } else if (c == 'f') {
    n.type = Type::False;
    if (!parseLiteral("false")) return false;
  } else if (c == 'n') {
    n.type = Type::Null;
    if (!parseLiteral("null")) return false;
  } else {
    return false;
  }
  nodes_[idx] = n;
  out = idx;
  return true;
}

bool Document::parse(const char* text, std::size_t n, int maxDepth) {
  src_ = text;
  n_ = text == nullptr ? 0 : n;
  pos_ = 0;
  maxDepth_ = maxDepth;
  nodes_.clear();
  uint32_t root = 0;
  if (!parseValue(0, root)) {
    nodes_.clear();
    nodes_.emplace_back();
    return false;
  }
  skipWs();
  if (pos_ != n_) {
    nodes_.clear();
    nodes_.emplace_back();
    return false;
  }
  return true;
}

bool Document::keyEquals(const Node& m, std::string_view key) const {
  if (!m.keyEscaped) return m.klen == key.size() && std::memcmp(src_ + m.koff, key.data(), key.size()) == 0;
  std::string k;
  unescape(std::string_view(src_ + m.koff, m.klen), k);
  return k == key;
}

const Node* Document::member(const Node& obj, std::string_view key) const {
  if (obj.type != Type::Object) return nullptr;
  for (uint32_t i = obj.first; i != 0; i = nodes_[i].next)
    if (keyEquals(nodes_[i], key)) return &nodes_[i];
  return nullptr;
}

bool Document::duplicateKeys(const Node& obj) const {
  if (obj.count < 2) return false;
  if (obj.count <= 32) {
    for (uint32_t a = obj.first; a != 0; a = nodes_[a].next) {
      const Node& na = nodes_[a];
      for (uint32_t b = na.next; b != 0; b = nodes_[b].next) {
        const Node& nb = nodes_[b];
        if (!na.keyEscaped && !nb.keyEscaped) {
          if (na.klen == nb.klen && std::memcmp(src_ + na.koff, src_ + nb.koff, na.klen) == 0) return true;
        } else {
          std::string ka;
          unescape(std::string_view(src_ + na.koff, na.klen), ka);
          if (keyEquals(nb, ka)) return true;
        }
      }
    }
    return false;
  }
  std::vector<std::string> keys;
  keys.reserve(obj.count);
  for (uint32_t i = obj.first; i != 0; i = nodes_[i].next) {
    keys.emplace_back();
    unescape(std::string_view(src_ + nodes_[i].koff, nodes_[i].klen), keys.back());
  }
  std::sort(keys.begin(), keys.end());
  return std::adjacent_find(keys.begin(), keys.end()) != keys.end();
}

bool Document::isInteger(const Node& n) const {
  if (n.type != Type::Number) return false;
  for (uint32_t i = 0; i < n.len; ++i) {
    const char c = src_[n.off + i];
    if (c == '.' || c == 'e' || c == 'E') return false;
  }
  return true;
}

bool Document::toInt(const Node& n, int64_t& out) const {
  if (!isInteger(n)) return false;
  constexpr int64_t kSat = int64_t{1} << 62;
  uint32_t i = 0;
  bool neg = false;
  if (n.len > 0 && src_[n.off] == '-') {
    neg = true;
    ++i;
  }
  int64_t v = 0;
  for (; i < n.len; ++i) {
    v = v * 10 + (src_[n.off + i] - '0');
    if (v > kSat) v = kSat;
  }
  out = neg ? -v : v;
  return true;
}

void unescape(std::string_view raw, std::string& out) {
  out.clear();
  out.reserve(raw.size());
  unescapeImpl(raw, [&](const char* p, std::size_t k) { out.append(p, k); });
}

void Document::decodeString(const Node& n, std::string& out) const {
  if (!n.escaped) {
    out.assign(src_ + n.off, n.len);
    return;
  }
  unescape(raw(n), out);
}

std::size_t Document::decodeStringTo(const Node& n, char* out, std::size_t cap) const {
  std::size_t w = 0;
  bool full = false;
  unescapeImpl(raw(n), [&](const char* p, std::size_t k) {
    if (full) return;
    if (w + k > cap) {
      full = true;
      return;
    }
    std::memcpy(out + w, p, k);
    w += k;
  });
  return w;
}

// ---------------------------------------------------------------------------------------------------------

void Writer::raw(std::string_view s) {
  if (overflow_ || n_ + s.size() > cap_) {
    overflow_ = true;
    return;
  }
  std::memcpy(buf_ + n_, s.data(), s.size());
  n_ += s.size();
}

void Writer::raw(char c) {
  if (overflow_ || n_ + 1 > cap_) {
    overflow_ = true;
    return;
  }
  buf_[n_++] = c;
}

void Writer::integer(int64_t v) {
  char d[24];
  int k = 0;
  const bool neg = v < 0;
  uint64_t u = neg ? static_cast<uint64_t>(-(v + 1)) + 1 : static_cast<uint64_t>(v);
  do {
    d[k++] = static_cast<char>('0' + u % 10);
    u /= 10;
  } while (u > 0);
  if (neg) raw('-');
  while (k > 0) raw(d[--k]);
}

void Writer::string(std::string_view s) {
  raw('"');
  const auto* u = reinterpret_cast<const unsigned char*>(s.data());
  std::size_t i = 0;
  while (i < s.size()) {
    uint32_t cp = 0;
    const std::size_t used = utf8::decode(u + i, s.size() - i, cp);
    if (used == 0) {
      raw("\xEF\xBF\xBD");   // invalid byte -> U+FFFD
      ++i;
      continue;
    }
    if (cp == '"') {
      raw("\\\"");
    } else if (cp == '\\') {
      raw("\\\\");
    } else if (cp == '\n') {
      raw("\\n");
    } else if (cp == '\r') {
      raw("\\r");
    } else if (cp == '\t') {
      raw("\\t");
    } else if (cp < 0x20) {
      static const char kHex[] = "0123456789abcdef";
      char e[6] = {'\\', 'u', '0', '0', kHex[cp >> 4], kHex[cp & 15]};
      raw(std::string_view(e, 6));
    } else {
      raw(std::string_view(s.data() + i, used));
    }
    i += used;
  }
  raw('"');
}

}  // namespace vtx3::json
