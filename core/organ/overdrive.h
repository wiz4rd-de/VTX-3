// R-E10 overdrive stage: inverting stage R_i = 500 kOhm, feedback 1 MOhm || (R_p + anti-parallel diodes),
// memoryless, hard clip +-4.5 V; R_p = 1 MOhm x (1 - OD/127) ramps (5 ms). Voice-path rate. Interface final;
// implementation filled by slice S4 (Engine B).
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"

namespace vcx3::organ {

class Overdrive : public StageBase {
public:
  void prepare(int voiceRate);
  void reset(const EngineParams& p);                 // R_p at its target
  void onFrame(const EngineParams& p, const FrameCtx& ctx);
  // y[i] = stage output for input x[i] (the mixer output X). Traces OverdriveRp.
  void process(const double* x, double* y, int n, const FrameCtx& ctx);

  double potResistance() const;   // smoothed R_p in ohms

private:
  int voiceRate_ = 192000;
};

}  // namespace vcx3::organ
