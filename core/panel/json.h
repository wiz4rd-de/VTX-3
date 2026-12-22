// A small strict JSON reader (RFC 8259) and a bounded JSON writer, used by the file reader (§4.5) and the UI
// bridge (docs/ARCHITECTURE.md §12). Never used on the audio thread of the native builds.
//
// Reader: one value with optional surrounding whitespace; duplicate keys in any object are an error (§4.5);
// nesting deeper than maxDepth is an error; strings keep their raw (still escaped) span into the source,
// numbers their token, so integers can be told from fractions (§4.5) and nothing is converted unless asked.
// The node array is reused between parses (no allocation once its capacity suffices). UTF-8 is not
// validated here (the file reader validates the whole file first).
//
// Writer: appends to a caller buffer of fixed capacity and never allocates; overflowed() reports a message
// that did not fit. Strings are escaped minimally (`"`, `\`, control characters) and invalid UTF-8 bytes
// are written as U+FFFD, so the output is always valid UTF-8 JSON.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vtx3::json {

enum class Type : uint8_t { Null, False, True, Number, String, Array, Object };

struct Node {
  Type type = Type::Null;
  bool escaped = false;       // String: the raw content contains escapes
  bool keyEscaped = false;    // object member: the raw key contains escapes
  uint32_t first = 0;         // Array/Object: index of the first child (0 = none; the root is never a child)
  uint32_t next = 0;          // index of the next sibling (0 = none)
  uint32_t count = 0;         // Array/Object: number of children
  uint32_t off = 0, len = 0;  // String: raw content between the quotes; Number: the token
  uint32_t koff = 0, klen = 0;  // object member: raw key between the quotes
};

class Document {
public:
  bool parse(const char* text, std::size_t n, int maxDepth = 64);
  bool parse(std::string_view s, int maxDepth = 64) { return parse(s.data(), s.size(), maxDepth); }
  // Pre-sizes the node array (parses that need no more nodes never allocate).
  void reserve(std::size_t nodes) { nodes_.reserve(nodes); }

  const Node& root() const { return nodes_[0]; }
  const Node& node(uint32_t i) const { return nodes_[i]; }
  // Children of an array or object, in order (index 0 ends the iteration).
  uint32_t firstChild(const Node& n) const { return n.first; }
  uint32_t nextSibling(uint32_t i) const { return nodes_[i].next; }

  // The member `key` of an object (keys compared after unescaping), or nullptr.
  const Node* member(const Node& obj, std::string_view key) const;
  bool keyEquals(const Node& member, std::string_view key) const;

  std::string_view raw(const Node& n) const { return std::string_view(src_ + n.off, n.len); }
  // Number token without '.', 'e' or 'E' (§4.5 "integer"). toInt saturates at +-2^62.
  bool isInteger(const Node& n) const;
  bool toInt(const Node& n, int64_t& out) const;
  // Decoded string content as UTF-8 (lone surrogate escapes become U+FFFD).
  void decodeString(const Node& n, std::string& out) const;
  // Same into a caller buffer: writes at most cap bytes (whole characters) and returns the length.
  std::size_t decodeStringTo(const Node& n, char* out, std::size_t cap) const;

private:
  bool parseValue(int depth, uint32_t& outIndex);
  bool parseString(uint32_t& off, uint32_t& len, bool& escaped);
  bool parseNumber(uint32_t& off, uint32_t& len);
  bool parseLiteral(const char* word);
  void skipWs();
  bool duplicateKeys(const Node& obj) const;
  uint32_t push();

  const char* src_ = nullptr;
  std::size_t n_ = 0;
  std::size_t pos_ = 0;
  int maxDepth_ = 64;
  std::vector<Node> nodes_;
};

// Decodes a JSON string body (raw, between the quotes, already validated by Document) to UTF-8.
void unescape(std::string_view raw, std::string& out);

class Writer {
public:
  Writer(char* buf, std::size_t cap) : buf_(buf), cap_(cap) {}
  void raw(std::string_view s);
  void raw(char c);
  void integer(int64_t v);
  void boolean(bool b) { raw(b ? "true" : "false"); }
  // A quoted, escaped string.
  void string(std::string_view utf8);
  // `"key":`
  void key(std::string_view k) {
    string(k);
    raw(':');
  }
  std::size_t size() const { return n_; }
  const char* data() const { return buf_; }
  std::string_view view() const { return std::string_view(buf_, n_); }
  bool overflowed() const { return overflow_; }
  void clear() {
    n_ = 0;
    overflow_ = false;
  }
  void truncate(std::size_t n) {
    if (n < n_) n_ = n;
    overflow_ = false;
  }

private:
  char* buf_;
  std::size_t cap_;
  std::size_t n_ = 0;
  bool overflow_ = false;
};

}  // namespace vtx3::json
