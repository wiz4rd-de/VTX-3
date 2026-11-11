// R-E8 percussion (upper manual only): source S_p = P4 x P_4' + P3 x P_2 2/3', envelope e (any-key trigger),
// PERC = -0.33 x 5 x (PV/127) x e x S_p. Interface final; implementation filled by slice S3 (Engine A).
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"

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

private:
  int voiceRate_ = 192000;
};

}  // namespace vcx3::organ
