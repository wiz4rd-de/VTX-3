// R-E7 drawbars, presets, selector and manual output M = -0.33 x sum(gate_i x mix_i), one per manual.
// Interface final; implementation filled by slice S2 (Engine A). The mixer output X = M_upper + M_lower +
// PERC + CLICK is summed by the organ glue (organ.cpp) in exactly that order.
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"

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

private:
  int voiceRate_ = 192000;
  int manual_ = 0;
};

}  // namespace vcx3::organ
