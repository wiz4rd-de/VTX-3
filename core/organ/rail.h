// Soft limits (SPEC v1.4): the op-amp rail of R-E10 (overdrive and tone-control outputs) and the output knee of
// R-E12. One shape for both: exactly linear up to the knee start a, then the quadratic
//   y = v - (v - a)^2 / (4 w)        for a < |v| < a + 2 w,
// whose slope falls linearly from 1 to 0, so y reaches the ceiling a + w with zero slope at |v| = a + 2 w
// and stays there. Continuous with a continuous first derivative; odd; monotone; never above the ceiling.
// Only +, -, *, / and comparisons, so it is bit-identical on every platform (R-E14).
#pragma once

#include "organ/constants.h"

namespace vcx3::organ {

// a: start of the knee (> 0), w: knee width (> 0); the ceiling is a + w.
inline double softLimit(double v, double a, double w) {
  const double m = v < 0.0 ? -v : v;
  if (m <= a) return v;
  double y;
  if (m >= a + 2.0 * w) {
    y = a + w;
  } else {
    const double d = m - a;
    y = m - d * d / (4.0 * w);
  }
  return v < 0.0 ? -y : y;
}

// R-E10 op-amp output: linear up to kRailV - kRailKneeV, ceiling kRailV.
inline double opAmpRail(double v) { return softLimit(v, kRailV - kRailKneeV, kRailKneeV); }

// R-E12 engine output: linear up to kOutputKnee, ceiling kOutputClip.
inline double outputKnee(double v) { return softLimit(v, kOutputKnee, kOutputClip - kOutputKnee); }

}  // namespace vcx3::organ
