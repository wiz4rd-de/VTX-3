// Coefficient design for R-E5 / R-E6, see a_design.h. Only + - * / and dmath (R-E14).
#include "organ/a_design.h"

#include "organ/dmath.h"

namespace vtx3::organ::adesign {

namespace {

// Minimal complex arithmetic with explicit formulas (no library calls, identical in every build).
struct Cx {
  double re, im;
};
Cx operator+(Cx a, Cx b) { return {a.re + b.re, a.im + b.im}; }
Cx operator-(Cx a, Cx b) { return {a.re - b.re, a.im - b.im}; }
Cx operator*(Cx a, Cx b) { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
Cx operator*(double k, Cx a) { return {k * a.re, k * a.im}; }
Cx inverse(Cx a) {
  const double d = a.re * a.re + a.im * a.im;
  return {a.re / d, -a.im / d};
}
// e^{a} for complex a.
Cx cexp(Cx a) {
  double s = 0.0, c = 0.0;
  dmath::sincos(a.im, s, c);
  const double m = dmath::exp(a.re);
  return {m * c, m * s};
}

double cubicAt(const CubicDen& d, double s) { return ((d.b3 * s + d.b2) * s + d.b1) * s + 1.0; }
double cubicSlope(const CubicDen& d, double s) { return (3.0 * d.b3 * s + 2.0 * d.b2) * s + d.b1; }

}  // namespace

CubicDen filterADenominator(const FilterParts& parts, double r2Ohm) {
  const double r0 = kFilterRInOhm, r1 = kFilterR1Ohm, r2 = r2Ohm;
  const double c1 = parts.c1, c2 = parts.c2, c3 = parts.c3;
  CubicDen d;
  d.b1 = (r1 + r2) * c3 + r0 * c3 + r0 * c1;
  d.b2 = r1 * r2 * c2 * c3 * (1.0 + r0 / r1) + r0 * c1 * (r1 + r2) * c3;
  d.b3 = r0 * c1 * r1 * r2 * c2 * c3;
  return d;
}

CubicPoles cubicPoles(const CubicDen& d) {
  // The cubic has positive coefficients, f(0) = 1 > 0 and f(-inf) = -inf: bracket its real root in
  // [lo, 0) and refine with safeguarded Newton steps (bisection whenever a step leaves the bracket).
  double hi = 0.0;
  double lo = -1.0 / d.b1;
  for (int i = 0; i < 2000 && cubicAt(d, lo) > 0.0; ++i) {
    hi = lo;
    lo *= 2.0;
  }
  double x = 0.5 * (lo + hi);
  for (int i = 0; i < 400; ++i) {
    const double f = cubicAt(d, x);
    if (f == 0.0) break;
    if (f > 0.0) hi = x; else lo = x;
    const double slope = cubicSlope(d, x);
    double nx = slope != 0.0 ? x - f / slope : 0.5 * (lo + hi);
    if (!(nx > lo && nx < hi)) nx = 0.5 * (lo + hi);
    if (nx == x) break;
    x = nx;
  }
  // Deflate: b3 s^3 + b2 s^2 + b1 s + 1 = (s - x)(q2 s^2 + q1 s + q0).
  const double q2 = d.b3;
  const double q1 = d.b2 + q2 * x;
  const double q0 = d.b1 + q1 * x;
  CubicPoles p;
  p.p0 = x;
  const double disc = q1 * q1 - 4.0 * q2 * q0;
  const double re = -q1 / (2.0 * q2);
  if (disc < 0.0) {
    const double im = dmath::sqrt(-disc) / (2.0 * q2);
    p.re1 = re;
    p.im1 = im;
    p.re2 = re;
    p.im2 = -im;
  } else {
    // Two real roots; the larger-magnitude one first by the stable formula, the other from the product.
    const double sq = dmath::sqrt(disc);
    const double big = q1 >= 0.0 ? (-q1 - sq) / (2.0 * q2) : (-q1 + sq) / (2.0 * q2);
    p.re1 = big;
    p.im1 = 0.0;
    p.re2 = (q0 / q2) / big;
    p.im2 = 0.0;
  }
  return p;
}

ParallelThird impulseInvariant(const CubicDen& den, double fs) {
  const CubicPoles poles = cubicPoles(den);
  const double t = 1.0 / fs;
  const Cx p0{poles.p0, 0.0}, p1{poles.re1, poles.im1}, p2{poles.re2, poles.im2};
  // Residues of (1/b3) / ((s - p0)(s - p1)(s - p2)).
  const double k = 1.0 / den.b3;
  const Cx r0 = k * inverse((p0 - p1) * (p0 - p2));
  const Cx r1 = k * inverse((p1 - p0) * (p1 - p2));
  const Cx r2 = k * inverse((p2 - p0) * (p2 - p1));
  const Cx z0 = cexp(t * p0), z1 = cexp(t * p1), z2 = cexp(t * p2);
  ParallelThird c;
  c.q0 = z0.re;
  c.c0 = t * r0.re;
  // T [r1 / (1 - z1 w) + r2 / (1 - z2 w)] = T [(r1 + r2) - (r1 z2 + r2 z1) w] / (1 - (z1 + z2) w + z1 z2 w^2).
  c.n0 = t * (r1 + r2).re;
  c.n1 = -t * (r1 * z2 + r2 * z1).re;
  c.d1 = -(z1 + z2).re;
  c.d2 = (z1 * z2).re;
  return c;
}

FirstOrderLp filterB(double rOhm, double cFarad, double fs) {
  const double tau = rOhm * cFarad;
  const double a = dmath::exp(-1.0 / (tau * fs));
  const double wn = dmath::kPi * fs * tau;                      // omega_Nyquist x RC
  const double hn = 1.0 / dmath::sqrt(1.0 + wn * wn);          // analog |H| at Nyquist
  const double r = hn * (1.0 + a) / (1.0 - a);                  // (1 - beta) / (1 + beta)
  const double beta = (1.0 - r) / (1.0 + r);
  FirstOrderLp f;
  f.g = (1.0 - a) / (1.0 + beta);                               // DC gain 1
  f.gBeta = f.g * beta;
  f.a = a;
  return f;
}

FirstOrderHp highPass(double wc, double fs) {
  const double k = dmath::tan(0.5 * wc / fs);
  FirstOrderHp h;
  h.g = 1.0 / (1.0 + k);
  h.a = (1.0 - k) / (1.0 + k);
  return h;
}

}  // namespace vtx3::organ::adesign
