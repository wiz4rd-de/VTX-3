// R-E10 overdrive, see overdrive.h.
#include "organ/overdrive.h"

#include "organ/dmath.h"
#include "organ/dmath_kernels.h"
#include "organ/simd.h"

namespace vcx3::organ {

namespace {

constexpr double kNVt = kOdDiodeN * kOdThermalV;               // n V_T
constexpr double kInputRatio = kOdFeedbackOhm / kOdInputOhm;   // 1 MOhm / R_i

double targetRp(int od) { return kOdPotOhm * (1.0 - static_cast<double>(od) / 127.0); }

// The terms of the pot setting R_p (ohms). The pot is a divider from Y to ground; R_p lies between Y and the
// wiper, so the wiper is a source alpha Y behind alpha R_p with alpha = 1 - R_p / R_pot (= OD / 127 when
// settled). a = 2 I_s (R_p + R_f), rho = R_p / (R_p + R_f), c = n V_T / alpha; alpha <= 0 (the wiper at
// ground) leaves the diodes without current: the stage is linear. At R_p = 0, alpha is exactly 1 and c is
// exactly n V_T.
struct PotTerms {
  double a, rho, c;
  bool linear;
};

PotTerms potTerms(double rp) {
  PotTerms t;
  t.a = 2.0 * kOdDiodeIs * (rp + kOdFeedbackOhm);
  t.rho = rp / (rp + kOdFeedbackOhm);
  const double alpha = (kOdPotOhm - rp) / kOdPotOhm;
  t.linear = !(alpha > 0.0);
  t.c = t.linear ? 0.0 : kNVt / alpha;
  return t;
}

// Solves g(u) = c u + a sinh(u) - s = 0 for u >= 0, given s > 0, a > 0 and c = n V_T / alpha >= n V_T. g is
// increasing and convex for u >= 0, so every Newton step taken from above the root stays above it and
// decreases monotonically. Starting points (both upper bounds): L = asinh(s / a) (g(L) = c L >= 0), improved
// by one Newton step that needs no exponential because sinh(L) = s / a and cosh(L) = sqrt(1 + (s / a)^2); and
// s / (c + a) (sinh(u) >= u). The smaller one is used. Convergence is quadratic, so after a step below 1e-8 u
// the remaining error is at rounding level.
double solveDiode(double s, double a, double c) {
  const double z = s / a;
  const double l = dmath::asinh(z);
  double u = l - c * l / (c + a * dmath::sqrt(1.0 + z * z));
  const double ulin = s / (c + a);
  if (ulin < u) u = ulin;
  for (int it = 0; it < 64; ++it) {
    const double em = dmath::expm1(u);
    const double e = em + 1.0;
    const double sh = 0.5 * em * (em + 2.0) / e;   // sinh(u), accurate for small u
    const double ch = sh + 1.0 / e;                // cosh(u)
    const double g = c * u + a * sh - s;
    const double du = g / (c + a * ch);
    u -= du;
    if (du <= 1e-8 * u) break;
  }
  return u;
}

// Y for input x with a = 2 I_s (R_p + R_f), rho = R_p / (R_p + R_f) and c = n V_T / alpha (alpha > 0). From
// X / R_i = -(Y / R_f + i_d) and alpha Y = i_d alpha R_p + v_d: v_d + alpha i_d (R_p + R_f) = -alpha (R_f / R_i) X,
// i.e. (dividing by alpha) c u + a sinh(u) = s with s = (R_f / R_i) |X|, and |Y| = s - R_f i_d =
// rho s + (1 - rho) c u. Y has the opposite sign of X. alpha = 0 (OD 0, no diode current): |Y| = s.
double shape(double x, double a, double rho, double c, bool linear) {
  if (x == 0.0) return 0.0;
  const double s = kInputRatio * dmath::fabs(x);
  double mag = s;
  if (!linear) {
    const double u = solveDiode(s, a, c);
    mag = rho * s + (1.0 - rho) * (c * u);
  }
  double y = x > 0.0 ? -mag : mag;
  if (y > kOdClipV) y = kOdClipV;
  if (y < -kOdClipV) y = -kOdClipV;
  return y;
}

// The solver of solveDiode() for kLanes samples at once (solveDiodeLanes): the same start and the same Newton
// steps per lane, run in lockstep so the lanes' long dependency chains overlap in the CPU (two lanes per
// vector register where available). A lane that has converged (or made 64 steps) keeps its u while the
// others continue, so every lane ends with exactly the u of solveDiode(). expm1 is dmath::expm1 through its
// branch-free inline kernel on [0, 40] (the domain of u in practice), dmath::expm1 itself outside it.
constexpr int kLanes = 8;

#if VCX3_VEC2
using simd::f64x2;
typedef uint64_t u64x2 __attribute__((vector_size(16)));
typedef int64_t i64x2 __attribute__((vector_size(16)));

// mask ? a : b per lane (mask lanes are all ones or all zeros); vector casts reinterpret the bits.
inline f64x2 select(i64x2 mask, f64x2 a, f64x2 b) {
  const u64x2 m = (u64x2)mask;
  return (f64x2)(((u64x2)a & m) | ((u64x2)b & ~m));
}

// dmath::kernel::expm1Small on both lanes (0 <= x <= 40), element for element the same operations:
// roundHalfAway(v) for 0 <= v < 2^51 is the round-to-nearest-even integer (v + 2^52) - 2^52 moved up by one
// where v lies exactly halfway above it, and 2^k comes from the exponent field built from k + 1023 (exact).
inline f64x2 expm1Small2(f64x2 x) {
  using namespace dmath::kernel;
  const f64x2 v = x * simd::splat(kInvLn2);
  const f64x2 big = simd::splat(0x1p52);
  const f64x2 rn = (v + big) - big;
  const f64x2 kd = select((i64x2)((v - rn) == simd::splat(0.5)), rn + simd::splat(1.0), rn);
  const f64x2 rh = x - kd * simd::splat(kLn2Hi);
  const f64x2 b = -kd * simd::splat(kLn2Lo);
  // twoSum(rh, b)
  const f64x2 sum = rh + b;
  const f64x2 bb = sum - rh;
  const f64x2 err = (rh - (sum - bb)) + (b - bb);
  // expm1Kernel(sum, err): e = sum * expQ(sum); e + err * (1 + e)
  const f64x2 r = sum;
  f64x2 q = simd::splat(1.0 / 87178291200.0);
  q = q * r + simd::splat(1.0 / 6227020800.0);
  q = q * r + simd::splat(1.0 / 479001600.0);
  q = q * r + simd::splat(1.0 / 39916800.0);
  q = q * r + simd::splat(1.0 / 3628800.0);
  q = q * r + simd::splat(1.0 / 362880.0);
  q = q * r + simd::splat(1.0 / 40320.0);
  q = q * r + simd::splat(1.0 / 5040.0);
  q = q * r + simd::splat(1.0 / 720.0);
  q = q * r + simd::splat(1.0 / 120.0);
  q = q * r + simd::splat(1.0 / 24.0);
  q = q * r + simd::splat(1.0 / 6.0);
  q = q * r + simd::splat(0.5);
  q = q * r + simd::splat(1.0);
  const f64x2 e0 = r * q;
  const f64x2 e = e0 + err * (simd::splat(1.0) + e0);
  // t = 2^k: k + 1023 + 2^52 is exact, its low mantissa bits are k + 1023.
  const f64x2 kb = kd + simd::splat(0x1p52 + 1023.0);
  const f64x2 t = (f64x2)((u64x2)kb << 52);
  return (t - simd::splat(1.0)) + t * e;
}

// The Newton loop of solveDiodeLanes, lanes in pairs.
void newtonLanes(const double (&s)[kLanes], const double (&a)[kLanes], const double (&c)[kLanes],
                 const bool (&active)[kLanes], double (&u)[kLanes]) {
  constexpr int P = kLanes / 2;
  f64x2 sv[P], av[P], cv[P], uv[P];
  i64x2 act[P];
  for (int k = 0; k < P; ++k) {
    sv[k] = simd::make(s[2 * k], s[2 * k + 1]);
    av[k] = simd::make(a[2 * k], a[2 * k + 1]);
    cv[k] = simd::make(c[2 * k], c[2 * k + 1]);
    uv[k] = simd::make(u[2 * k], u[2 * k + 1]);
    act[k] = i64x2{active[2 * k] ? -1 : 0, active[2 * k + 1] ? -1 : 0};
  }
  for (int it = 0; it < 64; ++it) {
    i64x2 any = i64x2{0, 0};
    for (int k = 0; k < P; ++k) {
      const f64x2 ul = uv[k];
      f64x2 em;
      if (ul[0] >= 0.0 && ul[0] <= 40.0 && ul[1] >= 0.0 && ul[1] <= 40.0) {
        em = expm1Small2(ul);
      } else {
        em = simd::make(dmath::expm1(ul[0]), dmath::expm1(ul[1]));
      }
      const f64x2 e = em + simd::splat(1.0);
      const f64x2 sh = simd::splat(0.5) * em * (em + simd::splat(2.0)) / e;
      const f64x2 ch = sh + simd::splat(1.0) / e;
      const f64x2 g = cv[k] * ul + av[k] * sh - sv[k];
      const f64x2 du = g / (cv[k] + av[k] * ch);
      const f64x2 un = ul - du;
      uv[k] = select(act[k], un, ul);
      act[k] = act[k] & ~(i64x2)(du <= simd::splat(1e-8) * un);
      any = any | act[k];
    }
    if ((any[0] | any[1]) == 0) break;
  }
  for (int k = 0; k < P; ++k) {
    u[2 * k] = uv[k][0];
    u[2 * k + 1] = uv[k][1];
  }
}
#else
inline double expm1Exact(double u) {
  if (u >= 0.0 && u <= 40.0) return dmath::kernel::expm1Small(u);
  return dmath::expm1(u);
}

// The Newton loop of solveDiodeLanes, scalar lanes.
void newtonLanes(const double (&s)[kLanes], const double (&a)[kLanes], const double (&c)[kLanes],
                 const bool (&activeIn)[kLanes], double (&u)[kLanes]) {
  bool active[kLanes];
  for (int l = 0; l < kLanes; ++l) active[l] = activeIn[l];
  for (int it = 0; it < 64; ++it) {
    bool any = false;
    for (int l = 0; l < kLanes; ++l) {
      const double ul = u[l];
      const double em = expm1Exact(ul);
      const double e = em + 1.0;
      const double sh = 0.5 * em * (em + 2.0) / e;
      const double ch = sh + 1.0 / e;
      const double g = c[l] * ul + a[l] * sh - s[l];
      const double du = g / (c[l] + a[l] * ch);
      const double un = ul - du;
      u[l] = active[l] ? un : ul;
      active[l] = active[l] && !(du <= 1e-8 * un);
      any = any || active[l];
    }
    if (!any) break;
  }
}
#endif

void solveDiodeLanes(const double (&s)[kLanes], const double (&a)[kLanes], const double (&c)[kLanes],
                     const bool (&solve)[kLanes], double (&u)[kLanes]) {
  bool active[kLanes];
  for (int l = 0; l < kLanes; ++l) {
    active[l] = solve[l];
    if (!solve[l]) {
      u[l] = 1.0;   // unused lane: harmless values
      continue;
    }
    const double z = s[l] / a[l];
    // dmath::asinh, inlined on its usual range (equal bit for bit, dmath_kernels.h).
    const double lz = (z > 2.0 && z <= 0x1p28) ? dmath::kernel::asinhLarge(z) : dmath::asinh(z);
    u[l] = lz - c[l] * lz / (c[l] + a[l] * dmath::sqrt(1.0 + z * z));
    const double ulin = s[l] / (c[l] + a[l]);
    if (ulin < u[l]) u[l] = ulin;
  }
  double sl[kLanes], al[kLanes], cl[kLanes];
  for (int l = 0; l < kLanes; ++l) {
    sl[l] = solve[l] ? s[l] : 1.0;
    al[l] = solve[l] ? a[l] : 1.0;
    cl[l] = solve[l] ? c[l] : 1.0;
  }
  newtonLanes(sl, al, cl, active, u);
}

}  // namespace

double Overdrive::transfer(double x, double rp) {
  const PotTerms t = potTerms(rp);
  return shape(x, t.a, t.rho, t.c, t.linear);
}

void Overdrive::prepare(int voiceRate) {
  voiceRate_ = voiceRate;
  rampLen_ = rampSamples(static_cast<double>(voiceRate));
}

void Overdrive::setPot(double rp) {
  curRp_ = rp;
  const PotTerms t = potTerms(rp);
  a_ = t.a;
  rho_ = t.rho;
  c_ = t.c;
  linear_ = t.linear;
}

void Overdrive::reset(const EngineParams& p) {
  rp_.reset(targetRp(p.get(Param::OD)));
  setPot(rp_.value());
}

void Overdrive::onFrame(const EngineParams& p, const FrameCtx&) { rp_.retarget(targetRp(p.get(Param::OD)), rampLen_); }

// y[i] = shape(x[i], a, rho) for the R_p of sample i, kLanes samples per solver call (see solveDiodeLanes).
void Overdrive::process(const double* x, double* y, int n, const FrameCtx&) {
  for (int i = 0; i < n; i += kLanes) {
    const int m = n - i < kLanes ? n - i : kLanes;
    double s[kLanes], a[kLanes], rho[kLanes], c[kLanes], u[kLanes];
    bool solve[kLanes], linear[kLanes];
    for (int l = 0; l < kLanes; ++l) {
      solve[l] = linear[l] = false;
      s[l] = a[l] = rho[l] = c[l] = 0.0;
      if (l >= m) continue;
      const double rp = rp_.next();
      VCX3_TRACE(probe_, test::Point::OverdriveRp, 0, rp);
      if (rp != curRp_) setPot(rp);
      a[l] = a_;
      rho[l] = rho_;
      c[l] = c_;
      linear[l] = linear_;
      const double xl = x[i + l];
      solve[l] = xl != 0.0 && !linear_;
      s[l] = kInputRatio * dmath::fabs(xl);
    }
    solveDiodeLanes(s, a, c, solve, u);
    for (int l = 0; l < m; ++l) {
      const double xl = x[i + l];
      if (xl == 0.0) {
        y[i + l] = 0.0;   // shape(): X = 0 gives 0 without solving
        continue;
      }
      // shape(): no diode current at alpha = 0, so |Y| = s.
      const double mag = linear[l] ? s[l] : rho[l] * s[l] + (1.0 - rho[l]) * (c[l] * u[l]);
      double yl = xl > 0.0 ? -mag : mag;
      if (yl > kOdClipV) yl = kOdClipV;
      if (yl < -kOdClipV) yl = -kOdClipV;
      y[i + l] = yl;
    }
  }
}

double Overdrive::potResistance() const { return rp_.value(); }

}  // namespace vcx3::organ
