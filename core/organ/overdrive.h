// R-E10 overdrive stage: inverting stage R_i = 500 kOhm, feedback 1 MOhm in parallel with anti-parallel
// diodes fed from the wiper of the 1 MOhm pot, which divides Y to ground; R_p (Y to wiper) =
// 1 MOhm x (1 - OD/127) ramps (5 ms), alpha = 1 - R_p / 1 MOhm. Memoryless; the op-amp's soft rail (rail.h, +-4.5 V). Voice-path
// rate. OD 0 (alpha 0): no diode current, Y = -2 X exactly.
//
// Solver (§14 latitude): Newton's method per sample on the diode voltage, started from an upper bound
// that depends on X and R_p only, so the output is a pure function of (X, R_p): with u = v_d / (n V_T),
// the R-E10 equations reduce to  (n V_T / alpha) u + 2 I_s (R_p + 1 MOhm) sinh(u) = -(1 MOhm / R_i) X.
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"
#include "organ/smoothers.h"

namespace vtx3::organ {

class Overdrive : public StageBase {
public:
  void prepare(int voiceRate);
  void reset(const EngineParams& p);                 // R_p at its target
  void onFrame(const EngineParams& p, const FrameCtx& ctx);
  // y[i] = stage output for input x[i] (the mixer output X). Traces OverdriveRp.
  void process(const double* x, double* y, int n, const FrameCtx& ctx);

  double potResistance() const;   // smoothed R_p in ohms
#if VTX3_TEST_BUILD
  // AC-E14.1: the R_p ramp and the terms cached from it (the stage itself is memoryless).
  void forEachState(StateVisitor& v) const {
    rp_.forEachState(v, "overdrive.rp");
    v.visit("overdrive.curRp", curRp_);
    v.visit("overdrive.a", a_);
    v.visit("overdrive.rho", rho_);
    v.visit("overdrive.c", c_);
    v.visit("overdrive.linear", linear_ ? 1.0 : 0.0);
  }
#endif

  // The static transfer curve Y(X) at pot resistance rp (ohms), hard clip included.
  static double transfer(double x, double rp);

private:
  void setPot(double rp);

  int voiceRate_ = 192000;
  int rampLen_ = 960;
  LinearRamp rp_;
  double curRp_ = -1.0;   // R_p the cached terms below belong to
  double a_ = 0.0;        // 2 I_s (R_p + R_f)
  double rho_ = 0.0;      // R_p / (R_p + R_f)
  double c_ = 0.0;        // n V_T / alpha (alpha > 0)
  bool linear_ = true;    // alpha <= 0: no diode current
};

}  // namespace vtx3::organ
