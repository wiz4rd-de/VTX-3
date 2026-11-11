// Deterministic math (R-E14), see dmath.h. Methods: Cody-Waite argument reduction with split constants,
// Taylor kernels on reduced intervals, double-double (error-free transformations) where the final
// rounding must not be amplified (log -> pow, exp of a double-double argument). Only + - * / and the
// correctly rounded sqrt/fabs/floor/ceil/trunc/fmod are used, plus exact IEEE bit manipulation.
#include "organ/dmath.h"

#include <cmath>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace vcx3::dmath {

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

inline uint64_t bits(double x) { uint64_t u; std::memcpy(&u, &x, sizeof u); return u; }
inline double fromBits(uint64_t u) { double x; std::memcpy(&x, &u, sizeof x); return x; }
inline bool isNaN(double x) { return x != x; }
inline bool isInf(double x) { return x == kInf || x == -kInf; }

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

// --- constants ---
constexpr double kLn2Hi = 0x1.62e42feep-1;             // 32 significant bits: k * kLn2Hi exact for |k| < 2^21
constexpr double kLn2Lo = 0x1.a39ef35793c76p-33;       // ln2 - kLn2Hi
constexpr double kLn2D = 0x1.62e42fefa39efp-1;         // nearest double to ln2
constexpr double kLn2DLo = 0x1.abc9e3b39803fp-56;      // ln2 - kLn2D
constexpr double kInvLn2 = 0x1.71547652b82fep+0;
constexpr double kInvLn2Lo = 0x1.777d0ffda0d24p-56;
constexpr double kInvLn10 = 0x1.bcb7b1526e50ep-2;
constexpr double kInvLn10Lo = 0x1.95355baaafad3p-57;
constexpr double kLn10D = 0x1.26bb1bbb55516p+1;
constexpr double kLn10DLo = -0x1.f48ad494ea3e9p-53;
constexpr double kSqrt2 = 0x1.6a09e667f3bcdp+0;
constexpr double kPio2Hi = 0x1.921fb54442d18p+0;
constexpr double kPio2Lo = 0x1.1a62633145c07p-54;
constexpr double kPio4Hi = 0x1.921fb54442d18p-1;
constexpr double kPio4Lo = 0x1.1a62633145c07p-55;
constexpr double kPiHi = 0x1.921fb54442d18p+1;
constexpr double kPiLo = 0x1.1a62633145c07p-53;
constexpr double kAtanHalfHi = 0x1.dac670561bb4fp-2;   // atan(0.5)
constexpr double kAtanHalfLo = 0x1.a2b7f222f65e2p-56;
constexpr double kTwoOverPi = 0x1.45f306dc9c883p-1;
// pi/2 in 33-bit chunks (each fn * chunk is exact for |fn| < 2^20) and the remainder.
constexpr double kPio2C1 = 0x1.921fb544p+0;
constexpr double kPio2C2 = 0x1.0b4611a6p-34;
constexpr double kPio2C3 = 0x1.3198a2ep-69;
constexpr double kPio2C4 = 0x1.b839a252049c1p-104;

constexpr double kExpOverflow = 709.782712893383973096;    // ln(DBL_MAX)
constexpr double kExpUnderflow = -745.1332191019412076;    // below: exp(x) rounds to 0

// --- exp kernel: q(r) = sum_{i=0..13} r^i / (i+1)!, so exp(r) = 1 + r q(r), |r| <= ln2/2 + tiny ---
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

// exp(hi + lo) for a double-double argument; handles overflow/underflow.
double expDD(double hi, double lo) {
  if (isNaN(hi)) return hi;
  if (hi > kExpOverflow) return kInf;
  if (hi < kExpUnderflow) return 0.0;
  const double kd = round(hi * kInvLn2);
  const int k = static_cast<int>(kd);
  const double rh = hi - kd * kLn2Hi;           // exact (Sterbenz)
  const DD r = twoSum(rh, lo - kd * kLn2Lo);
  const double m = 1.0 + expm1Kernel(r.hi, r.lo);
  return ldexp(m, k);
}

// log(x) as a double-double, x > 0 finite.
DD logDD(double x) {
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

// --- trigonometric kernels on |r| <= pi/4 (+ tiny), argument rh + rl ---
inline double sinKernel(double r, double rl) {
  const double z = r * r;
  double p = -1.0 / 121645100408832000.0;   // -1/19!
  p = p * z + 1.0 / 355687428096000.0;      // 1/17!
  p = p * z - 1.0 / 1307674368000.0;        // -1/15!
  p = p * z + 1.0 / 6227020800.0;           // 1/13!
  p = p * z - 1.0 / 39916800.0;             // -1/11!
  p = p * z + 1.0 / 362880.0;               // 1/9!
  p = p * z - 1.0 / 5040.0;                 // -1/7!
  p = p * z + 1.0 / 120.0;                  // 1/5!
  p = p * z - 1.0 / 6.0;                    // -1/3!
  return r + (r * z * p + rl * (1.0 - 0.5 * z));
}
inline double cosKernel(double r, double rl) {
  const double z = r * r;
  double q = 1.0 / 2432902008176640000.0;   // 1/20!
  q = q * z - 1.0 / 6402373705728000.0;     // -1/18!
  q = q * z + 1.0 / 20922789888000.0;       // 1/16!
  q = q * z - 1.0 / 87178291200.0;          // -1/14!
  q = q * z + 1.0 / 479001600.0;            // 1/12!
  q = q * z - 1.0 / 3628800.0;              // -1/10!
  q = q * z + 1.0 / 40320.0;                // 1/8!
  q = q * z - 1.0 / 720.0;                  // -1/6!
  q = q * z + 1.0 / 24.0;                   // 1/4!
  const double hz = 0.5 * z;
  const double w = 1.0 - hz;
  return w + (((1.0 - w) - hz) + (z * z * q - r * rl));
}

// Reduces x to r = x - n pi/2 (double-double), returns n mod 4.
int reducePio2(double x, double& rh, double& rl) {
  const double ax = std::fabs(x);
  if (ax <= kPio4Hi) {
    rh = x;
    rl = 0.0;
    return 0;
  }
  const double fn = round(x * kTwoOverPi);
  if (std::fabs(fn) < 0x1p20) {
    const double r1 = x - fn * kPio2C1;                      // exact
    const DD s = twoSum(r1, -(fn * kPio2C2));                // fn * C2 exact
    const DD s2 = twoSum(s.hi, -(fn * kPio2C3));             // fn * C3 exact
    const double e = (s.lo + s2.lo) - fn * kPio2C4;
    const DD r = fastTwoSum(s2.hi, e);
    rh = r.hi;
    rl = r.lo;
  } else {
    // Large arguments (outside the stated accuracy domain): reduce in two steps.
    const double fnHi = trunc(fn * 0x1p-20) * 0x1p20;
    const double fnLo = fn - fnHi;
    double y = x;
    for (double part : {fnHi, fnLo}) {
      const double r1 = y - part * kPio2C1;
      const double r2 = r1 - part * kPio2C2;
      y = r2 - part * kPio2C3;
    }
    rh = y;
    rl = 0.0;
  }
  const double n4 = fn - 4.0 * floor(fn * 0.25);
  return static_cast<int>(n4) & 3;
}

// atan on [0, 1] via breakpoints 0, 1/2, 1 and a Taylor series on |t| <= 0.19 or a <= 7/16.
double atanSeries(double t) {
  const double z = t * t;
  double p = -1.0 / 47.0;
  for (int n = 45; n >= 3; n -= 2) {
    const double c = ((n / 2) % 2 == 0) ? 1.0 / n : -1.0 / n;
    p = p * z + c;
  }
  return t + t * z * p;
}
double atanUnit(double a) {  // a in [0, 1]
  if (a <= 0.4375) return atanSeries(a);
  if (a <= 0.6875) {
    const double t = (a - 0.5) / (1.0 + 0.5 * a);
    return kAtanHalfHi + (atanSeries(t) + kAtanHalfLo);
  }
  const double t = (a - 1.0) / (a + 1.0);
  return kPio4Hi + (atanSeries(t) + kPio4Lo);
}

}  // namespace

// --- primitives ---
double sqrt(double x) { return std::sqrt(x); }
double fabs(double x) { return std::fabs(x); }
double floor(double x) { return std::floor(x); }
double ceil(double x) { return std::ceil(x); }
double trunc(double x) { return std::trunc(x); }
double fmod(double x, double y) { return std::fmod(x, y); }

double round(double x) {
  const double t = std::trunc(x);
  const double d = x - t;  // exact
  if (d >= 0.5) return t + 1.0;
  if (d <= -0.5) return t - 1.0;
  return t;
}

int64_t lround(double x) {
  const double r = round(x);
  if (r >= 9.2233720368547758e18) return std::numeric_limits<int64_t>::max();
  if (r <= -9.2233720368547758e18) return std::numeric_limits<int64_t>::min();
  return static_cast<int64_t>(r);
}

double pow2i(int k) {
  if (k > 1023) return kInf;
  if (k >= -1022) return fromBits(static_cast<uint64_t>(k + 1023) << 52);
  if (k >= -1074) return fromBits(1ULL << (k + 1074));
  return 0.0;
}

double ldexp(double x, int k) {
  // Scale in steps that keep intermediates normal so that only the last multiplication rounds.
  if (k > 1023) {
    x *= 0x1p1023;
    k -= 1023;
    if (k > 1023) {
      x *= 0x1p1023;
      k -= 1023;
      if (k > 1023) k = 1023;
    }
  } else if (k < -1022) {
    x *= 0x1p-969;  // 2^-1022 * 2^53
    k += 969;
    if (k < -1022) {
      x *= 0x1p-969;
      k += 969;
      if (k < -1022) k = -1022;
    }
  }
  return x * pow2i(k);
}

// --- exponentials and logarithms ---
double exp(double x) { return expDD(x, 0.0); }

double exp2(double x) {
  if (isNaN(x)) return x;
  if (x >= 1024.0) return kInf;
  if (x < -1080.0) return 0.0;
  const double kd = round(x);
  const double r = x - kd;  // exact, |r| <= 0.5
  const DD p = twoProd(r, kLn2D);
  const double lo = p.lo + r * kLn2DLo;
  const DD a = fastTwoSum(p.hi, lo);
  const double m = 1.0 + expm1Kernel(a.hi, a.lo);
  return ldexp(m, static_cast<int>(kd));
}

double pow10(double x) {
  if (isNaN(x)) return x;
  if (x > 309.0) return kInf;
  if (x < -324.0) return 0.0;
  if (x == 0.0) return 1.0;
  const DD p = twoProd(x, kLn10D);
  return expDD(p.hi, p.lo + x * kLn10DLo);
}

double expm1(double x) {
  if (isNaN(x)) return x;
  if (x > kExpOverflow) return kInf;
  if (x < -40.0) return -1.0;
  const double ax = std::fabs(x);
  if (ax < 0x1p-54) return x;
  if (ax <= 0.3465) return x * expQ(x);
  const double kd = round(x * kInvLn2);
  const int k = static_cast<int>(kd);
  const double rh = x - kd * kLn2Hi;
  const DD r = twoSum(rh, -kd * kLn2Lo);
  const double e = expm1Kernel(r.hi, r.lo);
  if (k > 60) return ldexp(1.0 + e, k);
  const double t = pow2i(k);
  return (t - 1.0) + t * e;
}

double log(double x) {
  if (isNaN(x)) return x;
  if (x < 0.0) return kNaN;
  if (x == 0.0) return -kInf;
  if (isInf(x)) return x;
  return logDD(x).hi;
}

double log2(double x) {
  if (isNaN(x)) return x;
  if (x < 0.0) return kNaN;
  if (x == 0.0) return -kInf;
  if (isInf(x)) return x;
  const DD l = logDD(x);
  const DD p = twoProd(l.hi, kInvLn2);
  return p.hi + (p.lo + (l.hi * kInvLn2Lo + l.lo * kInvLn2));
}

double log10(double x) {
  if (isNaN(x)) return x;
  if (x < 0.0) return kNaN;
  if (x == 0.0) return -kInf;
  if (isInf(x)) return x;
  const DD l = logDD(x);
  const DD p = twoProd(l.hi, kInvLn10);
  return p.hi + (p.lo + (l.hi * kInvLn10Lo + l.lo * kInvLn10));
}

double log1p(double x) {
  if (isNaN(x)) return x;
  if (x < -1.0) return kNaN;
  if (x == -1.0) return -kInf;
  if (isInf(x)) return x;
  const double u = 1.0 + x;
  if (u == 1.0) return x;
  const DD l = logDD(u);
  const double c = (x - (u - 1.0)) / u;  // rounding error of 1 + x
  return l.hi + (l.lo + c);
}

double pow(double x, double y) {
  if (y == 0.0) return 1.0;
  if (x == 1.0) return 1.0;
  if (isNaN(x) || isNaN(y)) return kNaN;
  const bool yIsInt = trunc(y) == y;
  const bool yIsOdd = yIsInt && std::fabs(y) < 0x1p53 && fmod(y, 2.0) != 0.0;
  if (isInf(y)) {
    const double ax = std::fabs(x);
    if (ax == 1.0) return 1.0;
    return ((ax > 1.0) == (y > 0.0)) ? kInf : 0.0;
  }
  if (x == 0.0) {
    const bool neg = yIsOdd && bits(x) >> 63;
    const double r = y > 0.0 ? 0.0 : kInf;
    return neg ? -r : r;
  }
  if (isInf(x)) {
    if (x > 0.0) return y > 0.0 ? kInf : 0.0;
    const double r = y > 0.0 ? kInf : 0.0;
    return yIsOdd ? -r : r;
  }
  double sign = 1.0;
  if (x < 0.0) {
    if (!yIsInt) return kNaN;
    if (yIsOdd) sign = -1.0;
    x = -x;
  }
  const DD l = logDD(x);
  const double approx = y * l.hi;
  if (approx > kExpOverflow + 1.0) return sign * kInf;
  if (approx < kExpUnderflow - 1.0) return sign * 0.0;
  double ys = y, ls = l.hi, lls = l.lo;
  if (std::fabs(ys) > 0x1p900) {  // keep the Veltkamp split in range; the product is unchanged
    ys *= 0x1p-100;
    ls *= 0x1p100;
    lls *= 0x1p100;
  }
  const DD p = twoProd(ys, ls);
  return sign * expDD(p.hi, p.lo + ys * lls);
}

// --- trigonometric ---
double sin(double x) {
  if (isNaN(x) || isInf(x)) return kNaN;
  double rh, rl;
  switch (reducePio2(x, rh, rl)) {
    case 0: return sinKernel(rh, rl);
    case 1: return cosKernel(rh, rl);
    case 2: return -sinKernel(rh, rl);
    default: return -cosKernel(rh, rl);
  }
}

double cos(double x) {
  if (isNaN(x) || isInf(x)) return kNaN;
  double rh, rl;
  switch (reducePio2(x, rh, rl)) {
    case 0: return cosKernel(rh, rl);
    case 1: return -sinKernel(rh, rl);
    case 2: return -cosKernel(rh, rl);
    default: return sinKernel(rh, rl);
  }
}

void sincos(double x, double& s, double& c) {
  if (isNaN(x) || isInf(x)) {
    s = c = kNaN;
    return;
  }
  double rh, rl;
  const int n = reducePio2(x, rh, rl);
  const double sk = sinKernel(rh, rl), ck = cosKernel(rh, rl);
  switch (n) {
    case 0: s = sk; c = ck; break;
    case 1: s = ck; c = -sk; break;
    case 2: s = -sk; c = -ck; break;
    default: s = -ck; c = sk; break;
  }
}

double tan(double x) {
  if (isNaN(x) || isInf(x)) return kNaN;
  double rh, rl;
  const int n = reducePio2(x, rh, rl);
  const double sk = sinKernel(rh, rl), ck = cosKernel(rh, rl);
  return (n & 1) ? -ck / sk : sk / ck;
}

double atan(double x) {
  if (isNaN(x)) return x;
  const double a = std::fabs(x);
  double r;
  if (a <= 1.0) {
    r = atanUnit(a);
  } else if (isInf(a)) {
    r = kPio2Hi;
  } else {
    r = kPio2Hi - (atanUnit(1.0 / a) - kPio2Lo);
  }
  return x < 0.0 ? -r : r;
}

double atan2(double y, double x) {
  if (isNaN(x) || isNaN(y)) return kNaN;
  const bool yNeg = (bits(y) >> 63) != 0;
  const bool xNeg = (bits(x) >> 63) != 0;
  const double ay = std::fabs(y), ax = std::fabs(x);
  double r;
  if (ay == 0.0) {
    r = xNeg ? kPiHi : 0.0;
  } else if (ax == 0.0) {
    r = kPio2Hi;
  } else if (isInf(ax) && isInf(ay)) {
    r = xNeg ? 3.0 * kPio4Hi : kPio4Hi;
  } else if (isInf(ax)) {
    r = xNeg ? kPiHi : 0.0;
  } else if (isInf(ay)) {
    r = kPio2Hi;
  } else {
    double t;
    if (ay <= ax) {
      t = atanUnit(ay / ax);
      r = xNeg ? kPiHi - (t - kPiLo) : t;
    } else {
      t = atanUnit(ax / ay);
      r = xNeg ? kPio2Hi + (t + kPio2Lo) : kPio2Hi - (t - kPio2Lo);
    }
  }
  return yNeg ? -r : r;
}

double asin(double x) {
  if (isNaN(x) || x > 1.0 || x < -1.0) return kNaN;
  return atan2(x, std::sqrt((1.0 - x) * (1.0 + x)));
}

double acos(double x) {
  if (isNaN(x) || x > 1.0 || x < -1.0) return kNaN;
  return atan2(std::sqrt((1.0 - x) * (1.0 + x)), x);
}

// --- hyperbolic ---
double sinh(double x) {
  if (isNaN(x) || isInf(x)) return x;
  const double a = std::fabs(x);
  double r;
  if (a < 0x1p-28) {
    return x;
  } else if (a < 22.0) {
    const double t = expm1(a);
    r = 0.5 * (t + t / (t + 1.0));
  } else if (a < kExpOverflow) {
    r = 0.5 * exp(a);
  } else {
    const double w = exp(0.5 * a);
    r = (0.5 * w) * w;
  }
  return x < 0.0 ? -r : r;
}

double cosh(double x) {
  if (isNaN(x)) return x;
  const double a = std::fabs(x);
  if (isInf(a)) return kInf;
  if (a < 0x1p-28) return 1.0;
  if (a < 22.0) {
    const double e = exp(a);
    return 0.5 * (e + 1.0 / e);
  }
  if (a < kExpOverflow) return 0.5 * exp(a);
  const double w = exp(0.5 * a);
  return (0.5 * w) * w;
}

double tanh(double x) {
  if (isNaN(x)) return x;
  const double a = std::fabs(x);
  double r;
  if (a < 0x1p-28) {
    return x;
  } else if (a < 1.0) {
    const double t = expm1(-2.0 * a);
    r = -t / (t + 2.0);
  } else if (a < 22.0) {
    const double t = expm1(2.0 * a);
    r = 1.0 - 2.0 / (t + 2.0);
  } else {
    r = 1.0;
  }
  return x < 0.0 ? -r : r;
}

double asinh(double x) {
  if (isNaN(x) || isInf(x)) return x;
  const double a = std::fabs(x);
  double r;
  if (a < 0x1p-28) {
    return x;
  } else if (a > 0x1p28) {
    r = log(a) + kLn2D;
  } else if (a > 2.0) {
    r = log(2.0 * a + 1.0 / (std::sqrt(a * a + 1.0) + a));
  } else {
    const double a2 = a * a;
    r = log1p(a + a2 / (1.0 + std::sqrt(1.0 + a2)));
  }
  return x < 0.0 ? -r : r;
}

double dbToGain(double db) { return pow10(db / 20.0); }
double gainToDb(double g) { return 20.0 * log10(g); }

}  // namespace vcx3::dmath
