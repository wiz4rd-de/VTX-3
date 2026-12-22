// Coefficient design for the Engine A stages (R-E5 fixed filters, R-E6 footage summers), computed in
// prepare() with dmath only (R-E14). See DECISIONS.md "Engine (core/organ)" for the discretisation choices.
//
//   Filter A (R-E5): the network bus -39k- a, C1 a-gnd, R1 a-b, R2 b-c, C2 b-out, C3 c-gnd, out = c, has
//     H(s) = 1 / (1 + b1 s + b2 s^2 + b3 s^3) with
//       b1 = (R1 + R2) C3 + R0 C3 + R0 C1
//       b2 = R1 R2 C2 C3 (1 + R0/R1) + R0 C1 (R1 + R2) C3
//       b3 = R0 C1 R1 R2 C2 C3                      (R0 = 39k; the R0/R1 terms are the loading of node a)
//     discretised by impulse invariance: H(z) = T sum_k r_k / (1 - e^{p_k T} z^-1), realised in parallel
//     form as one real-pole section plus one second-order section (the other two poles).
//   Filter B (R-E5, F8): 1 / (1 + s R C): pole matched (z = e^{-T/RC}), one zero placed so that the DC gain
//     is 1 and |H| at Nyquist equals the analog |H(j pi f_s)|.
//   Summer (R-E6): s / (s + G/C_c) by the bilinear transform with pre-warping at the corner G/C_c.
#pragma once

#include "organ/constants.h"

namespace vtx3::organ::adesign {

// Analog denominator 1 + b1 s + b2 s^2 + b3 s^3 of filter A.
struct CubicDen {
  double b1, b2, b3;
};
CubicDen filterADenominator(const FilterParts& parts, double r2Ohm);

// Impulse-invariant parallel form of filter A at sample rate fs:
//   real pole:  y0 = q0 y0 + c0 x
//   biquad:     yb = n0 x + z1;  z1 = n1 x - d1 yb + z2;  z2 = -d2 yb      (transposed direct form II)
//   output:     y0 + yb
struct ParallelThird {
  double q0, c0;
  double n0, n1, d1, d2;
};
ParallelThird impulseInvariant(const CubicDen& den, double fs);

// Poles of 1 + b1 s + b2 s^2 + b3 s^3 (rad/s): p0 real, p1/p2 a conjugate pair (im1 = -im2) or two reals.
struct CubicPoles {
  double p0;
  double re1, im1, re2, im2;
};
CubicPoles cubicPoles(const CubicDen& den);

// Filter B at fs: y = g x + s;  s = g beta x + a y.
struct FirstOrderLp {
  double g, gBeta, a;
};
FirstOrderLp filterB(double rOhm, double cFarad, double fs);

// First-order high-pass s / (s + wc) at fs, bilinear with pre-warping at wc: y = g u + s; s = -g u + a y.
struct FirstOrderHp {
  double g, a;
};
FirstOrderHp highPass(double wcRadPerS, double fs);

}  // namespace vtx3::organ::adesign
