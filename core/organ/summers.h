// R-E6 footage summers: P_f = -R_f x sum(filter_out_b / R_in,b) x s / (s + G / C_c), one per footage.
// The coupling high-pass is the bilinear transform with pre-warping at its corner G / C_c.
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"

namespace vcx3::organ {

class FootageSummers : public StageBase {
public:
  void prepare(int voiceRate);
  void reset();                     // zero state (prepare(), Single -> Dual for the lower manual)
  // p.p[f] = (P) output of footage f from the five filtered buses of f, n = 1..kVoiceChunk.
  void process(const BusBlock& filtered, FootageBlock& p, int n, const FrameCtx& ctx);

private:
  struct Footage {
    double conductance[kBusesPerFootage];   // 1 / R_in,b
    double rf;                              // R_f
    double g, a;                            // high-pass: y = g u + s; s = -g u + a y
  };
  int voiceRate_ = 192000;
  Footage foot_[kNumFootages] = {};
  double state_[kNumFootages] = {};
};

}  // namespace vcx3::organ
