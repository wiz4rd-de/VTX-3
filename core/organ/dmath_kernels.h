// Inline kernels of the deterministic math library (R-E14), shared by dmath.cpp and the hot loops that need
// a function inlined (the overdrive solver). Part of dmath: only + - * / and the correctly rounded
// primitives, plus exact IEEE bit manipulation, so every build computes the same bits. Code that inlines a
// dmath function through these kernels must give exactly the result of the dmath function (tested).
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

namespace vcx3::dmath::kernel {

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

// --- constants of the exp family ---
constexpr double kLn2Hi = 0x1.62e42feep-1;             // 32 significant bits: k * kLn2Hi exact for |k| < 2^21
constexpr double kLn2Lo = 0x1.a39ef35793c76p-33;       // ln2 - kLn2Hi
constexpr double kInvLn2 = 0x1.71547652b82fep+0;
constexpr double kExpOverflow = 709.782712893383973096;    // ln(DBL_MAX)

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

}  // namespace vcx3::dmath::kernel
