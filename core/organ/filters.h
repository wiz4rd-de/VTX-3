// R-E5 fixed filters: one per bus, 45 per manual (filter A: exact third-order network; filter B: F8 one
// pole). Filter A is the impulse-invariant discretisation of the network's transfer function (parallel
// form: one real pole + one second-order section); filter B has its pole matched and one zero placed for
// the analog magnitude at Nyquist (organ/a_design.h, DECISIONS.md).
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"

namespace vcx3::organ {

class FixedFilterBank : public StageBase {
public:
  void prepare(int voiceRate);      // coefficients of the 45 filters at the voice-path rate
  void reset();                     // zero state (prepare(), Single -> Dual for the lower manual)
  // out.b[i] = filter_i(in.b[i]) for the 45 buses, n = 1..kVoiceChunk.
  void process(const BusBlock& in, BusBlock& out, int n, const FrameCtx& ctx);

private:
  struct Coeffs {
    bool filterB;                   // F8: first order; otherwise filter A
    // filter A: y0 = q0 y0 + c0 x; yb = n0 x + z1; z1 = n1 x - d1 yb + z2; z2 = -d2 yb; out = y0 + yb
    double q0, c0, n0, n1, d1, d2;
    // filter B: y = g x + s; s = gBeta x + a y
    double g, gBeta, a;
  };
  struct State {
    double y0, z1, z2;              // filter B uses z1 only
  };

  int voiceRate_ = 192000;
  Coeffs coef_[kNumBuses] = {};
  State state_[kNumBuses] = {};
};

}  // namespace vcx3::organ
