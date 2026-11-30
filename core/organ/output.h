// R-E12 volume and output: output node = out x (volume/127) x (expression/127)^2 (volume and expression
// ramp 5 ms at the host rate); engine output = node x 0.25 per volt through the soft output knee (rail.h: linear
// to 0.85, ceiling +-1.0).
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"
#include "organ/smoothers.h"

namespace vcx3::organ {

class OutputStage : public StageBase {
public:
  void prepare(int hostRate);
  void reset(const EngineParams& p);                 // gains at their targets
  void onFrame(const EngineParams& p, const FrameCtx& ctx);
  // node[c][i] (volts) and the float engine output L[i], R[i] from out[c][i], n = 1..kHostChunk. L and R
  // are always valid. Traces VolumeGain and ExpressionGain.
  void process(const double* const out[2], double* const node[2], float* L, float* R, int n,
               const FrameCtx& ctx);

  double volumeGain() const;       // smoothed volume/127
  double expressionGain() const;   // smoothed expression/127 (before squaring)
#if VCX3_TEST_BUILD
  // AC-E14.1: volume and expression ramps.
  void forEachState(StateVisitor& v) const {
    volume_.forEachState(v, "output.volume");
    expression_.forEachState(v, "output.expression");
  }
#endif

private:
  int hostRate_ = 48000;
  int rampLen_ = 240;
  LinearRamp volume_, expression_;
};

}  // namespace vcx3::organ
