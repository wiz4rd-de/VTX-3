// Inline kernels of the deterministic math library (R-E14), shared by dmath.cpp and the hot loops that need
// a function inlined (the overdrive solver). Part of dmath: only + - * / and the correctly rounded
// primitives, plus exact IEEE bit manipulation, so every build computes the same bits. Code that inlines a
// dmath function through these kernels must give exactly the result of the dmath function (tested).
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

namespace vtx3::dmath::kernel {

inline uint64_t bits(double x) { uint64_t u; std::memcpy(&u, &x, sizeof u); return u; }
inline double fromBits(uint64_t u) { double x; std::memcpy(&x, &u, sizeof x); return x; }

// --- error-free transformations (valid without FMA; -ffp-contract=off) ---
struct DD { double hi, lo; };

inline DD twoSum(double a, double b) {
  const double s = a + b;
  const double bb = s - a;
  const double err = (a - (s - bb)) + (b - bb);
  return {s, err};
}
inline DD fastTwoSum(double a, double b) {  // requires |a| >= |b| or a == 0
  const double s = a + b;
  return {s, b - (s - a)};
}
inline DD split(double a) {  // Veltkamp split, |a| < 2^995
  const double c = 134217729.0 * a;  // 2^27 + 1
  const double hi = c - (c - a);
  return {hi, a - hi};
}
inline DD twoProd(double a, double b) {
  const double p = a * b;
  const DD as = split(a), bs = split(b);
  const double err = ((as.hi * bs.hi - p) + as.hi * bs.lo + as.lo * bs.hi) + as.lo * bs.lo;
  return {p, err};
}


// --- constants of the exp family ---
constexpr double kLn2Hi = 0x1.62e42feep-1;             // 32 significant bits: k * kLn2Hi exact for |k| < 2^21
constexpr double kLn2Lo = 0x1.a39ef35793c76p-33;       // ln2 - kLn2Hi
constexpr double kInvLn2 = 0x1.71547652b82fep+0;
constexpr double kExpOverflow = 709.782712893383973096;    // ln(DBL_MAX)
constexpr double kSqrt2 = 0x1.6a09e667f3bcdp+0;

// round(x) of SPEC §2: nearest integer, halves away from zero (exact).
inline double roundHalfAway(double x) {
  const double t = std::trunc(x);
  const double d = x - t;  // exact
  if (d >= 0.5) return t + 1.0;
  if (d <= -0.5) return t - 1.0;
  return t;
}

// 2^k for -1022 <= k <= 1023 (exact).
inline double pow2Normal(int k) { return fromBits(static_cast<uint64_t>(k + 1023) << 52); }

// exp kernel: q(r) = sum_{i=0..13} r^i / (i+1)!, so exp(r) = 1 + r q(r), |r| <= ln2/2 + tiny.
inline double expQ(double r) {
  double q = 1.0 / 87178291200.0;   // 1/14!
  q = q * r + 1.0 / 6227020800.0;   // 1/13!
  q = q * r + 1.0 / 479001600.0;    // 1/12!
  q = q * r + 1.0 / 39916800.0;     // 1/11!
  q = q * r + 1.0 / 3628800.0;      // 1/10!
  q = q * r + 1.0 / 362880.0;       // 1/9!
  q = q * r + 1.0 / 40320.0;        // 1/8!
  q = q * r + 1.0 / 5040.0;         // 1/7!
  q = q * r + 1.0 / 720.0;          // 1/6!
  q = q * r + 1.0 / 120.0;          // 1/5!
  q = q * r + 1.0 / 24.0;           // 1/4!
  q = q * r + 1.0 / 6.0;            // 1/3!
  q = q * r + 0.5;                  // 1/2!
  q = q * r + 1.0;                  // 1/1!
  return q;
}

// exp(rh + rl) - 1 for |rh| <= ~0.35, |rl| << |rh|.
inline double expm1Kernel(double rh, double rl) {
  const double e = rh * expQ(rh);
  return e + rl * (1.0 + e);
}

// expm1(x) for 0 <= x <= 40 through the reduction path of dmath::expm1 only (k <= 58, so dmath::expm1 takes
// its (t - 1) + t e branch). For x in [0, 0.3465] that path (k = 0, r = (x, +0), result (1 - 1) + 1 * e)
// gives exactly dmath::expm1's x * expQ(x), and for x < 2^-54 it gives x (expQ rounds to 1), so the result
// equals dmath::expm1(x) bit for bit on the whole domain while avoiding its data-dependent branches.
inline double expm1Small(double x) {
  const double kd = roundHalfAway(x * kInvLn2);
  const int k = static_cast<int>(kd);
  const double rh = x - kd * kLn2Hi;
  const DD r = twoSum(rh, -kd * kLn2Lo);
  const double e = expm1Kernel(r.hi, r.lo);
  const double t = pow2Normal(k);
  return (t - 1.0) + t * e;
}

// log(x) as a double-double, x > 0 finite.
inline DD logDD(double x) {
  int e = 0;
  if (x < 0x1p-1022) {  // subnormal: scale up exactly
    x *= 0x1p54;
    e = -54;
  }
  uint64_t u = bits(x);
  e += static_cast<int>((u >> 52) & 0x7ff) - 1023;
  double m = fromBits((u & 0x000fffffffffffffULL) | 0x3ff0000000000000ULL);  // [1, 2)
  if (m > kSqrt2) {
    m *= 0.5;
    e += 1;
  }
  const double f = m - 1.0;                     // exact
  const DD d = twoSum(2.0, f);                  // 2 + f exactly
  const double sHi = f / d.hi;
  const DD p = twoProd(sHi, d.hi);
  const double res = ((f - p.hi) - p.lo) - sHi * d.lo;
  const double sLo = res / d.hi;                // s = f / (2 + f) = sHi + sLo
  // log(m) = 2 atanh(s) = 2s + 2 s^3 T(s^2), T(z) = 1/3 + z/5 + z^2/7 + ...  (|s| <= 0.1716)
  const double z = sHi * sHi;
  double t = 1.0 / 27.0;
  t = t * z + 1.0 / 25.0;
  t = t * z + 1.0 / 23.0;
  t = t * z + 1.0 / 21.0;
  t = t * z + 1.0 / 19.0;
  t = t * z + 1.0 / 17.0;
  t = t * z + 1.0 / 15.0;
  t = t * z + 1.0 / 13.0;
  t = t * z + 1.0 / 11.0;
  t = t * z + 1.0 / 9.0;
  t = t * z + 1.0 / 7.0;
  t = t * z + 1.0 / 5.0;
  t = t * z + 1.0 / 3.0;
  const double ed = static_cast<double>(e);
  const DD a = twoSum(ed * kLn2Hi, 2.0 * sHi);
  const double lo = a.lo + (ed * kLn2Lo + (2.0 * sLo + (2.0 * sHi) * z * t));
  return fastTwoSum(a.hi, lo);
}

// asinh(a) for 2 < a <= 2^28: the branch of dmath::asinh for that range, log(2a + 1 / (sqrt(a^2 + 1) + a)),
// where the logarithm's argument is a positive normal number, so dmath::log returns logDD(.).hi. Equal to
// dmath::asinh(a) bit for bit on that range.
inline double asinhLarge(double a) { return logDD(2.0 * a + 1.0 / (std::sqrt(a * a + 1.0) + a)).hi; }

}  // namespace vtx3::dmath::kernel
