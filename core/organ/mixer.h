// R-E7 drawbars, presets, selector and manual output M = -0.33 x sum(gate_i x mix_i), one per manual.
// The mixer output X = M_upper + M_lower + PERC + CLICK is summed by the organ glue (organ.cpp) in exactly
// that order.
//
//   D   = sum g(p_f) x P_f in panel order (g ramps linearly over 5 ms, R-E1)
//   I   = P16 + P5 1/3 + P8;  II = P16 + P8 + P4 + P2 + P1;  III = all nine; each in panel order, so a preset
//         is bit-identical to D with its footages at 8 and the others at 0 (AC-E7.2)
//   gate_i: 1-pole, tau = 1 ms, snapping within 1e-6 (R-E1)
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"
#include "organ/smoothers.h"

namespace vcx3::organ {

class ManualMixer : public StageBase {
public:
  void prepare(int voiceRate);
  // Smoothers at their targets (prepare(), Single -> Dual for the lower manual).
  void reset(const EngineParams& p, int manual);
  // Frame boundary: new drawbar targets (5 ms ramps, drawbar-law trim), selector gate targets (1 ms 1-pole).
  void onFrame(const EngineParams& p, int manual, const FrameCtx& ctx);
  // m[i] = M of this manual from its nine (P) outputs, n = 1..kVoiceChunk. Traces DrawbarGain and
  // SelectorGate (index manual*9+f, manual*4+i).
  void process(const FootageBlock& p, double* m, int n, const FrameCtx& ctx);

  double drawbarGain(int footage) const;   // current smoothed g(p)
  double gate(int selector) const;         // current gate 0 DRAWBAR, 1 I, 2 II, 3 III
#if VCX3_TEST_BUILD
  // AC-E14.1: drawbar ramps and selector gates.
  void forEachState(StateVisitor& v) const {
    for (const LinearRamp& r : drawbar_) r.forEachState(v, "mixer.drawbar");
    for (const OnePole& g : gates_) g.forEachState(v, "mixer.gate");
  }
#endif

  // g(p) of R-E7 for drawbar position p (0..8) and law L dB per step: g(0) = 0, g(8) = 1 exactly.
  static double drawbarLaw(int position, double dbPerStep);

private:
  int voiceRate_ = 192000;
  int manual_ = 0;
  int rampLen_ = 960;
  LinearRamp drawbar_[kNumFootages];
  OnePole gates_[kNumSelectors];
};

}  // namespace vcx3::organ
