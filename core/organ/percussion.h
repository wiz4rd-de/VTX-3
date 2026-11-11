// R-E8 percussion (upper manual only): source S_p = P4 x P_4' + P3 x P_2 2/3', envelope e (any-key trigger),
// PERC = -0.33 x 5 x (PV/127) x e x S_p.
//   e = 1 at each any-key trigger (from the trigger frame's first sample), otherwise e' = -e / tau with
//   tau = 22 uF x (4.7 kOhm + 500 kOhm x a), a = (10^(2x) - 1) / 99, x = PD/127, discretised exactly
//   (e <- e x exp(-1 / (tau f_voice))). The envelope runs whether or not a switch is on. PD and the switches
//   step at the frame boundary; PV/127 ramps linearly over 5 ms.
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"
#include "organ/smoothers.h"

namespace vcx3::organ {

class Percussion : public StageBase {
public:
  void prepare(int voiceRate);
  void reset(const EngineParams& p);                 // e = 0, PV gain at its target
  // Frame boundary: ctx.anyKeyTrigger sets e = 1; PD steps, PV ramps (5 ms).
  void onFrame(const EngineParams& p, const FrameCtx& ctx);
  // perc[i] from the upper 4' and 2 2/3' (P) outputs. Traces PercEnvelope and PercVolumeGain.
  void process(const double* p4, const double* p223, double* perc, int n, const FrameCtx& ctx);

  double envelope() const;
  double volumeGain() const;   // smoothed PV/127
#if VCX3_TEST_BUILD
  // AC-E14.1: envelope, decay factors, switches, PV ramp.
  void forEachState(StateVisitor& v) const {
    v.visit("perc.e", e_);
    v.visit("perc.k", k_);
    v.visit("perc.sw4", sw4_);
    v.visit("perc.sw3", sw3_);
    v.visitAll("perc.decay", decay_, kPdSteps);
    pv_.forEachState(v, "perc.pv");
  }
#endif

  // tau of R-E8 for PD 0..127, in seconds.
  static double decayTau(int pd);

private:
  static constexpr int kPdSteps = 128;
  int voiceRate_ = 192000;
  int rampLen_ = 960;
  double decay_[kPdSteps] = {};   // per-sample factor exp(-1 / (tau(PD) f_voice))
  double e_ = 0.0;
  double k_ = 1.0;                // current decay factor
  double sw4_ = 0.0, sw3_ = 0.0;  // P4, P3 switch fields
  LinearRamp pv_;
};

}  // namespace vcx3::organ
