// Strict UTF-8 decoding (RFC 3629: no overlong forms, no surrogates, nothing above U+10FFFF), shared by
// name normalisation (§4.3), file reading (§4.5) and the bridge's JSON output. Allocation-free.
#pragma once

#include <cstddef>
#include <cstdint>

namespace vcx3::utf8 {

// Decodes one character at p (n > 0 bytes available). Returns its length (1..4) and sets cp, or 0 if the
// bytes at p do not start a valid sequence (the caller then counts the first byte as one character).
inline std::size_t decode(const unsigned char* p, std::size_t n, uint32_t& cp) {
  const unsigned b0 = p[0];
  if (b0 < 0x80) {
    cp = b0;
    return 1;
  }
  std::size_t len;
  unsigned lo = 0x80, hi = 0xBF;   // allowed range of the second byte
  if (b0 >= 0xC2 && b0 <= 0xDF) {
    len = 2;
  } else if (b0 >= 0xE0 && b0 <= 0xEF) {
    len = 3;
    if (b0 == 0xE0) lo = 0xA0;
    if (b0 == 0xED) hi = 0x9F;
  } else if (b0 >= 0xF0 && b0 <= 0xF4) {
    len = 4;
    if (b0 == 0xF0) lo = 0x90;
    if (b0 == 0xF4) hi = 0x8F;
  } else {
    return 0;
  }
  if (n < len) return 0;
  if (p[1] < lo || p[1] > hi) return 0;
  for (std::size_t i = 2; i < len; ++i)
    if (p[i] < 0x80 || p[i] > 0xBF) return 0;
  uint32_t c = b0 & (len == 2 ? 0x1Fu : (len == 3 ? 0x0Fu : 0x07u));
  for (std::size_t i = 1; i < len; ++i) c = (c << 6) | (p[i] & 0x3Fu);
  cp = c;
  return len;
}

// Encodes cp (<= U+10FFFF, not a surrogate) into out (4 bytes available); returns the length.
inline std::size_t encode(uint32_t cp, unsigned char* out) {
  if (cp < 0x80) {
    out[0] = static_cast<unsigned char>(cp);
    return 1;
  }
  if (cp < 0x800) {
    out[0] = static_cast<unsigned char>(0xC0 | (cp >> 6));
    out[1] = static_cast<unsigned char>(0x80 | (cp & 0x3F));
    return 2;
  }
  if (cp < 0x10000) {
    out[0] = static_cast<unsigned char>(0xE0 | (cp >> 12));
    out[1] = static_cast<unsigned char>(0x80 | ((cp >> 6) & 0x3F));
    out[2] = static_cast<unsigned char>(0x80 | (cp & 0x3F));
    return 3;
  }
  out[0] = static_cast<unsigned char>(0xF0 | (cp >> 18));
  out[1] = static_cast<unsigned char>(0x80 | ((cp >> 12) & 0x3F));
  out[2] = static_cast<unsigned char>(0x80 | ((cp >> 6) & 0x3F));
  out[3] = static_cast<unsigned char>(0x80 | (cp & 0x3F));
  return 4;
}

// True if [p, p + n) is entirely valid UTF-8.
inline bool valid(const unsigned char* p, std::size_t n) {
  std::size_t i = 0;
  while (i < n) {
    uint32_t cp = 0;
    const std::size_t used = decode(p + i, n - i, cp);
    if (used == 0) return false;
    i += used;
  }
  return true;
}

}  // namespace vcx3::utf8
