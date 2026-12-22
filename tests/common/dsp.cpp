#include "common/dsp.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace vtx3test {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

void fft(std::vector<std::complex<double>>& a, bool inverse) {
  const std::size_t n = a.size();
  for (std::size_t i = 1, j = 0; i < n; ++i) {
    std::size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(a[i], a[j]);
  }
  for (std::size_t len = 2; len <= n; len <<= 1) {
    const double ang = 2.0 * kPi / static_cast<double>(len) * (inverse ? 1.0 : -1.0);
    const std::size_t half = len / 2;
    std::vector<std::complex<double>> tw(half);
    for (std::size_t k = 0; k < half; ++k) tw[k] = std::polar(1.0, ang * static_cast<double>(k));
    for (std::size_t i = 0; i < n; i += len) {
      for (std::size_t k = 0; k < half; ++k) {
        const std::complex<double> u = a[i + k];
        const std::complex<double> v = a[i + k + half] * tw[k];
        a[i + k] = u + v;
        a[i + k + half] = u - v;
      }
    }
  }
}

std::vector<double> window(Window w, std::size_t n) {
  std::vector<double> out(n, 1.0);
  for (std::size_t i = 0; i < n; ++i) {
    const double x = 2.0 * kPi * static_cast<double>(i) / static_cast<double>(n);
    switch (w) {
      case Window::Rectangular: out[i] = 1.0; break;
      case Window::Hann: out[i] = 0.5 - 0.5 * std::cos(x); break;
      case Window::BlackmanHarris4:
        out[i] = 0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2.0 * x) - 0.01168 * std::cos(3.0 * x);
        break;
    }
  }
  return out;
}

double coherentGain(const std::vector<double>& w) {
  double s = 0.0;
  for (double v : w) s += v;
  return s / static_cast<double>(w.size());
}

std::vector<double> amplitudeSpectrum(const std::vector<double>& x, std::size_t start, std::size_t n, Window wk) {
  const std::vector<double> w = window(wk, n);
  std::vector<std::complex<double>> a(n);
  for (std::size_t i = 0; i < n; ++i) a[i] = std::complex<double>(x[start + i] * w[i], 0.0);
  fft(a);
  const double scale = 2.0 / (static_cast<double>(n) * coherentGain(w));
  std::vector<double> mag(n / 2 + 1);
  for (std::size_t k = 0; k <= n / 2; ++k) mag[k] = std::abs(a[k]) * scale;
  return mag;
}

double binFrequency(std::size_t bin, double fs, std::size_t n) {
  return static_cast<double>(bin) * fs / static_cast<double>(n);
}

namespace {
std::complex<double> dftAt(const std::vector<double>& x, double fs, double f, std::size_t start, std::size_t len) {
  if (start + len > x.size()) len = x.size() - start;
  const double periods = std::floor(static_cast<double>(len) * f / fs);
  const std::size_t n = periods >= 1.0 ? static_cast<std::size_t>(std::llround(periods * fs / f)) : len;
  const std::size_t m = std::min(n, len);
  std::complex<double> acc(0.0, 0.0);
  const double w = 2.0 * kPi * f / fs;
  for (std::size_t i = 0; i < m; ++i) acc += x[start + i] * std::polar(1.0, -w * static_cast<double>(i));
  return acc * (2.0 / static_cast<double>(m));
}
}  // namespace

double amplitudeAt(const std::vector<double>& x, double fs, double f, std::size_t start, std::size_t len) {
  return std::abs(dftAt(x, fs, f, start, len));
}

double phaseAt(const std::vector<double>& x, double fs, double f, std::size_t start, std::size_t len) {
  return std::arg(dftAt(x, fs, f, start, len));
}

double db(double r) { return 20.0 * std::log10(r); }
double fromDb(double d) { return std::pow(10.0, d / 20.0); }

namespace {
void clampRange(const std::vector<double>& x, std::size_t& start, std::size_t& len) {
  if (start > x.size()) start = x.size();
  if (len > x.size() - start) len = x.size() - start;
}
}  // namespace

double peak(const std::vector<double>& x, std::size_t start, std::size_t len) {
  clampRange(x, start, len);
  double p = 0.0;
  for (std::size_t i = start; i < start + len; ++i) p = std::max(p, std::fabs(x[i]));
  return p;
}

double peakToPeak(const std::vector<double>& x, std::size_t start, std::size_t len) {
  clampRange(x, start, len);
  if (len == 0) return 0.0;
  double lo = x[start], hi = x[start];
  for (std::size_t i = start; i < start + len; ++i) {
    lo = std::min(lo, x[i]);
    hi = std::max(hi, x[i]);
  }
  return hi - lo;
}

double rms(const std::vector<double>& x, std::size_t start, std::size_t len) {
  clampRange(x, start, len);
  if (len == 0) return 0.0;
  double s = 0.0;
  for (std::size_t i = start; i < start + len; ++i) s += x[i] * x[i];
  return std::sqrt(s / static_cast<double>(len));
}

double mean(const std::vector<double>& x, std::size_t start, std::size_t len) {
  clampRange(x, start, len);
  if (len == 0) return 0.0;
  double s = 0.0;
  for (std::size_t i = start; i < start + len; ++i) s += x[i];
  return s / static_cast<double>(len);
}

double centsBetween(double f, double ref) { return 1200.0 * std::log2(f / ref); }

std::vector<double> sine(double amplitude, double f, double fs, std::size_t n, double phase) {
  std::vector<double> out(n);
  for (std::size_t i = 0; i < n; ++i) out[i] = amplitude * std::sin(2.0 * kPi * f * static_cast<double>(i) / fs + phase);
  return out;
}

std::vector<double> whiteNoise(double amplitude, std::size_t n, uint32_t seed) {
  std::vector<double> out(n);
  uint32_t x = seed ? seed : 1u;
  for (std::size_t i = 0; i < n; ++i) {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    out[i] = amplitude * (static_cast<double>(x >> 8) / 8388608.0 - 1.0);
  }
  return out;
}

std::vector<double> impulse(double amplitude, std::size_t n, std::size_t at) {
  std::vector<double> out(n, 0.0);
  if (at < n) out[at] = amplitude;
  return out;
}

std::vector<double> crossings(const std::vector<double>& x, bool rising, double level, std::size_t start,
                              std::size_t len) {
  clampRange(x, start, len);
  std::vector<double> out;
  for (std::size_t i = start + 1; i < start + len; ++i) {
    const double a = x[i - 1] - level, b = x[i] - level;
    const bool hit = rising ? (a < 0.0 && b >= 0.0) : (a >= 0.0 && b < 0.0);
    if (hit) out.push_back(static_cast<double>(i - 1) + a / (a - b));
  }
  return out;
}

double frequencyByCrossings(const std::vector<double>& x, double fs, std::size_t start, std::size_t len) {
  const std::vector<double> c = crossings(x, true, 0.0, start, len);
  if (c.size() < 2) return 0.0;
  return static_cast<double>(c.size() - 1) * fs / (c.back() - c.front());
}

double dutyCycle(const std::vector<double>& x, double level, std::size_t start, std::size_t len) {
  const std::vector<double> up = crossings(x, true, level, start, len);
  const std::vector<double> down = crossings(x, false, level, start, len);
  if (up.size() < 2) return 0.0;
  double high = 0.0;
  std::size_t d = 0;
  for (std::size_t i = 0; i + 1 < up.size(); ++i) {
    while (d < down.size() && down[d] <= up[i]) ++d;
    if (d >= down.size()) return 0.0;
    high += down[d] - up[i];
  }
  return high / (up.back() - up.front());
}

long firstAbove(const std::vector<double>& x, double threshold, std::size_t start) {
  for (std::size_t i = start; i < x.size(); ++i)
    if (std::fabs(x[i]) > threshold) return static_cast<long>(i);
  return -1;
}

long lastAbove(const std::vector<double>& x, double threshold) {
  for (std::size_t i = x.size(); i-- > 0;)
    if (std::fabs(x[i]) > threshold) return static_cast<long>(i);
  return -1;
}

// ---- SHA-256 (FIPS 180-4) -------------------------------------------------------------------------------
namespace {
constexpr uint32_t kK[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

void block(uint32_t h[8], const uint8_t* p) {
  uint32_t w[64];
  for (int i = 0; i < 16; ++i)
    w[i] = (uint32_t(p[4 * i]) << 24) | (uint32_t(p[4 * i + 1]) << 16) | (uint32_t(p[4 * i + 2]) << 8) | p[4 * i + 3];
  for (int i = 16; i < 64; ++i) {
    const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
    const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }
  uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
  for (int i = 0; i < 64; ++i) {
    const uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
    const uint32_t ch = (e & f) ^ (~e & g);
    const uint32_t t1 = hh + S1 + ch + kK[i] + w[i];
    const uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
    const uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
    const uint32_t t2 = S0 + mj;
    hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}
}  // namespace

std::string sha256Hex(const void* data, std::size_t len) {
  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  const uint8_t* p = static_cast<const uint8_t*>(data);
  std::size_t full = len / 64;
  for (std::size_t i = 0; i < full; ++i) block(h, p + 64 * i);
  uint8_t tail[128] = {0};
  const std::size_t rem = len - full * 64;
  std::memcpy(tail, p + full * 64, rem);
  tail[rem] = 0x80;
  const std::size_t tl = rem < 56 ? 64 : 128;
  const uint64_t bits = static_cast<uint64_t>(len) * 8u;
  for (int i = 0; i < 8; ++i) tail[tl - 1 - i] = static_cast<uint8_t>(bits >> (8 * i));
  block(h, tail);
  if (tl == 128) block(h, tail + 64);
  static const char* hex = "0123456789abcdef";
  std::string out;
  for (uint32_t v : h)
    for (int s = 28; s >= 0; s -= 4) out.push_back(hex[(v >> s) & 0xF]);
  return out;
}

std::string sha256Interleaved(const std::vector<float>& L, const std::vector<float>& R) {
  std::vector<uint8_t> bytes;
  bytes.reserve(L.size() * 8);
  for (std::size_t i = 0; i < L.size(); ++i) {
    for (float v : {L[i], R[i]}) {
      uint32_t u;
      std::memcpy(&u, &v, 4);
      for (int b = 0; b < 4; ++b) bytes.push_back(static_cast<uint8_t>(u >> (8 * b)));
    }
  }
  return sha256Hex(bytes.data(), bytes.size());
}

}  // namespace vtx3test
