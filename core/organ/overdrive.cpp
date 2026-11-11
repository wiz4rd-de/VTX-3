// R-E10 overdrive, see overdrive.h.
#include "organ/overdrive.h"

#include "organ/dmath.h"

namespace vcx3::organ {

namespace {

constexpr double kNVt = kOdDiodeN * kOdThermalV;               // n V_T
constexpr double kInputRatio = kOdFeedbackOhm / kOdInputOhm;   // 1 MOhm / R_i

double targetRp(int od) { return kOdPotOhm * (1.0 - static_cast<double>(od) / 127.0); }

// Solves g(u) = n V_T u + a sinh(u) - s = 0 for u >= 0, given s > 0 and a > 0. g is increasing and convex
// for u >= 0, so every Newton step taken from above the root stays above it and decreases monotonically.
// Starting points (both upper bounds): L = asinh(s / a) (g(L) = n V_T L >= 0), improved by one Newton step
// that needs no exponential because sinh(L) = s / a and cosh(L) = sqrt(1 + (s / a)^2); and s / (n V_T + a)
// (sinh(u) >= u). The smaller one is used. Convergence is quadratic, so after a step below 1e-8 u the
// remaining error is at rounding level.
double solveDiode(double s, double a) {
  const double z = s / a;
  const double l = dmath::asinh(z);
  double u = l - kNVt * l / (kNVt + a * dmath::sqrt(1.0 + z * z));
  const double ulin = s / (kNVt + a);
  if (ulin < u) u = ulin;
  for (int it = 0; it < 64; ++it) {
    const double em = dmath::expm1(u);
    const double e = em + 1.0;
    const double sh = 0.5 * em * (em + 2.0) / e;   // sinh(u), accurate for small u
    const double ch = sh + 1.0 / e;                // cosh(u)
    const double g = kNVt * u + a * sh - s;
    const double du = g / (kNVt + a * ch);
    u -= du;
    if (du <= 1e-8 * u) break;
  }
  return u;
}

// Y for input x with a = 2 I_s (R_p + R_f) and rho = R_p / (R_p + R_f). From
// X / R_i = -(Y / R_f + i_d) and Y = i_d R_p + v_d: v_d + i_d (R_p + R_f) = -(R_f / R_i) X, so
// |Y| = rho s + (1 - rho) n V_T u with s = (R_f / R_i) |X|, and Y has the opposite sign of X.
double shape(double x, double a, double rho) {
  if (x == 0.0) return 0.0;
  const double s = kInputRatio * dmath::fabs(x);
  const double u = solveDiode(s, a);
  const double mag = rho * s + (1.0 - rho) * (kNVt * u);
  double y = x > 0.0 ? -mag : mag;
  if (y > kOdClipV) y = kOdClipV;
  if (y < -kOdClipV) y = -kOdClipV;
  return y;
}

}  // namespace

double Overdrive::transfer(double x, double rp) {
  return shape(x, 2.0 * kOdDiodeIs * (rp + kOdFeedbackOhm), rp / (rp + kOdFeedbackOhm));
}

void Overdrive::prepare(int voiceRate) {
  voiceRate_ = voiceRate;
  rampLen_ = rampSamples(static_cast<double>(voiceRate));
}

void Overdrive::setPot(double rp) {
  curRp_ = rp;
  a_ = 2.0 * kOdDiodeIs * (rp + kOdFeedbackOhm);
  rho_ = rp / (rp + kOdFeedbackOhm);
}

void Overdrive::reset(const EngineParams& p) {
  rp_.reset(targetRp(p.get(Param::OD)));
  setPot(rp_.value());
}

void Overdrive::onFrame(const EngineParams& p, const FrameCtx&) { rp_.retarget(targetRp(p.get(Param::OD)), rampLen_); }

void Overdrive::process(const double* x, double* y, int n, const FrameCtx&) {
  for (int i = 0; i < n; ++i) {
    const double rp = rp_.next();
    VCX3_TRACE(probe_, test::Point::OverdriveRp, 0, rp);
    if (rp != curRp_) setPot(rp);
    y[i] = shape(x[i], a_, rho_);
  }
}

double Overdrive::potResistance() const { return rp_.value(); }

}  // namespace vcx3::organ
