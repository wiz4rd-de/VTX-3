#include "test_a_reference.h"

#include <cmath>

#include "common/harness.h"
#include "vcx3/test_access.h"

namespace atest {

namespace {

using C = std::complex<double>;

struct PartsRef {
  double c1, c2, c3;
};
// R-E5 table (S), indexed by Flt; F8 is filter B (39 kOhm, 560 pF).
const PartsRef kParts[11] = {
    {0.16e-6, 0.033e-6, 1200e-12},  // F1
    {0.082e-6, 0.022e-6, 680e-12},  // F2
    {0.047e-6, 0.012e-6, 330e-12},  // F3
    {0.022e-6, 6800e-12, 150e-12},  // F4
    {0.01e-6, 3300e-12, 82e-12},    // F5
    {4700e-12, 1500e-12, 39e-12},   // F6
    {2700e-12, 680e-12, 22e-12},    // F7
    {0.0, 0.0, 0.0},                // F8 (filter B)
    {1200e-12, 390e-12, 10e-12},    // F8'
    {0.01e-6, 1200e-12, 27e-12},    // F9
    {1500e-12, 680e-12, 12e-12},    // F10
};
constexpr double kR0 = 39e3, kR1 = 390e3, kR2 = 390e3, kR2Star = 270e3;
constexpr double kRb = 39e3, kCb = 560e-12;

const int kOffset[9] = {-12, 7, 0, 12, 19, 24, 28, 31, 36};
const int kDivisor[12] = {451, 426, 402, 379, 358, 338, 319, 301, 284, 268, 253, 239};   // C# .. C
constexpr double kClock = 2000240.0;

// Solves the 3x3 complex system a x = b by Gaussian elimination with partial pivoting.
void solve3(C a[3][3], C b[3], C x[3]) {
  for (int col = 0; col < 3; ++col) {
    int piv = col;
    for (int r = col + 1; r < 3; ++r)
      if (std::abs(a[r][col]) > std::abs(a[piv][col])) piv = r;
    if (piv != col) {
      for (int k = 0; k < 3; ++k) std::swap(a[col][k], a[piv][k]);
      std::swap(b[col], b[piv]);
    }
    for (int r = col + 1; r < 3; ++r) {
      const C f = a[r][col] / a[col][col];
      for (int k = col; k < 3; ++k) a[r][k] -= f * a[col][k];
      b[r] -= f * b[col];
    }
  }
  for (int r = 2; r >= 0; --r) {
    C s = b[r];
    for (int k = r + 1; k < 3; ++k) s -= a[r][k] * x[k];
    x[r] = s / a[r][r];
  }
}

}  // namespace

const BusRef kBusRef[9][5] = {
    // 16'
    {{0, 11, Flt::F1, false, 220e3}, {12, 23, Flt::F2, true, 220e3}, {24, 35, Flt::F3, true, 220e3},
     {36, 47, Flt::F4, true, 180e3}, {48, 60, Flt::F5, true, 150e3}},
    // 5 1/3'
    {{19, 23, Flt::F2, true, 220e3}, {24, 35, Flt::F3, true, 220e3}, {36, 47, Flt::F4, true, 220e3},
     {48, 59, Flt::F5, true, 220e3}, {60, 79, Flt::F9, true, 100e3}},
    // 8'
    {{12, 23, Flt::F2, true, 220e3}, {24, 35, Flt::F3, true, 220e3}, {36, 47, Flt::F4, true, 220e3},
     {48, 59, Flt::F5, true, 180e3}, {60, 72, Flt::F6, true, 150e3}},
    // 4'
    {{24, 35, Flt::F3, false, 220e3}, {36, 47, Flt::F4, false, 220e3}, {48, 59, Flt::F5, false, 220e3},
     {60, 71, Flt::F6, false, 220e3}, {72, 84, Flt::F7, false, 220e3}},
    // 2 2/3'
    {{31, 35, Flt::F3, false, 220e3}, {36, 47, Flt::F4, false, 220e3}, {48, 59, Flt::F5, false, 220e3},
     {60, 71, Flt::F6, false, 180e3}, {72, 91, Flt::F10, false, 200e3}},
    // 2'
    {{36, 47, Flt::F4, false, 220e3}, {48, 59, Flt::F5, false, 220e3}, {60, 71, Flt::F6, false, 220e3},
     {72, 84, Flt::F7, false, 220e3}, {85, 96, Flt::F8p, false, 220e3}},
    // 1 3/5'
    {{40, 47, Flt::F4, false, 220e3}, {48, 59, Flt::F5, false, 270e3}, {60, 71, Flt::F6, false, 220e3},
     {72, 84, Flt::F7, false, 220e3}, {85, 96, Flt::F8, false, 180e3}},
    // 1 1/3'
    {{43, 47, Flt::F4, false, 220e3}, {48, 59, Flt::F5, false, 220e3}, {60, 71, Flt::F6, false, 220e3},
     {72, 84, Flt::F7, false, 220e3}, {85, 96, Flt::F8, false, 220e3}},
    // 1'  (bus 4 from keys 38..49, bus 5 from keys 50..61)
    {{48, 59, Flt::F5, false, 220e3}, {60, 71, Flt::F6, false, 220e3}, {72, 84, Flt::F7, false, 220e3},
     {85, 96, Flt::F8, false, 220e3}, {85, 96, Flt::F8, false, 200e3}},
};

const SummerRef kSummerRef[9] = {
    {180e3, 0.15e-6, 27.4},  {160e3, 0.056e-6, 80.1}, {120e3, 0.082e-6, 50.2},
    {120e3, 0.039e-6, 92.7}, {100e3, 0.033e-6, 117.0}, {120e3, 0.022e-6, 164.0},
    {82e3, 0.015e-6, 243.0}, {120e3, 0.015e-6, 241.0}, {91e3, 0.01e-6, 369.0},
};

int harpTone(int footage, int key) {
  const int t = key + 11 + kOffset[footage];
  return t > 96 ? t - 12 : t;
}

int harpBus(int footage, int key) {
  const int t = harpTone(footage, key);
  if (footage == 8 && t >= 85) return key >= 50 ? 4 : 3;
  for (int b = 0; b < 5; ++b)
    if (t >= kBusRef[footage][b].toneLo && t <= kBusRef[footage][b].toneHi) return b;
  return -1;
}

double toneHz(int tone) {
  int m = 0;
  int top = tone;
  while (top < 85) {
    top += 12;
    ++m;
  }
  return kClock / kDivisor[top - 85] / std::pow(2.0, m);
}

std::complex<double> filterResponse(Flt filter, bool star, double hz) {
  const C s(0.0, 2.0 * kPi * hz);
  if (filter == Flt::F8) return 1.0 / (1.0 + s * (kRb * kCb));
  const PartsRef& p = kParts[static_cast<int>(filter)];
  const double r2 = star ? kR2Star : kR2;
  // Node equations (currents leaving each node) for a, b, c; the output is a unity follower of c, so C2
  // runs from b to v_c. Input: the bus is an ideal 1 V source behind 39 kOhm.
  C a[3][3] = {
      {1.0 / kR0 + s * p.c1 + 1.0 / kR1, -1.0 / kR1, 0.0},
      {-1.0 / kR1, 1.0 / kR1 + 1.0 / r2 + s * p.c2, -1.0 / r2 - s * p.c2},
      {0.0, -1.0 / r2, 1.0 / r2 + s * p.c3},
  };
  C b[3] = {1.0 / kR0, 0.0, 0.0};
  C x[3];
  solve3(a, b, x);
  return x[2];
}

std::complex<double> filterResponse(int footage, int bus, double hz) {
  const BusRef& r = kBusRef[footage][bus];
  return filterResponse(r.filter, r.star, hz);
}

std::complex<double> summerResponse(int footage, int bus, double hz) {
  double g = 0.0;
  for (int b = 0; b < 5; ++b) g += 1.0 / kBusRef[footage][b].rIn;
  const C s(0.0, 2.0 * kPi * hz);
  const SummerRef& sr = kSummerRef[footage];
  return -sr.rf / kBusRef[footage][bus].rIn * s / (s + g / sr.cc);
}

std::complex<double> windowedDft(const std::vector<double>& x, double fs, double f, std::size_t start,
                                 std::size_t n) {
  C acc(0.0, 0.0);
  double wsum = 0.0;
  const double w = 2.0 * kPi * f / fs;
  for (std::size_t i = 0; i < n; ++i) {
    const double ph = 2.0 * kPi * static_cast<double>(i) / static_cast<double>(n);
    const double win = 0.35875 - 0.48829 * std::cos(ph) + 0.14128 * std::cos(2.0 * ph) - 0.01168 * std::cos(3.0 * ph);
    wsum += win;
    acc += x[start + i] * win * std::polar(1.0, -w * static_cast<double>(i));
  }
  return acc * (2.0 / wsum);
}

void alignToFrame(vcx3::Instrument& inst) {
  vcx3::test::TestAccess ta(inst);
  const int64_t next = ta.frameBoundary(ta.framesApplied());
  if (next > ta.hostPosition()) vcx3test::render(inst, next - ta.hostPosition(), 512);
}

int risingEdges(const std::vector<double>& gate) {
  int n = 0;
  double prev = 0.0;
  for (double g : gate) {
    if (g > 0.5 && prev <= 0.5) ++n;
    prev = g;
  }
  return n;
}

}  // namespace atest
