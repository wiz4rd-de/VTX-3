// R-E10 tone control: first-order low shelf (250 Hz) and high shelf (3 kHz) in series, bilinear with
// pre-warping at the midpoints; the shelf gains in dB ramp (5 ms); exactly unity at 64. Voice-path rate.
// Interface final; implementation filled by slice S4 (Engine B).
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"

namespace vcx3::organ {

class ToneControl : public StageBase {
public:
  void prepare(int voiceRate);
  void reset(const EngineParams& p);                 // zero state, shelf gains at their targets
  void onFrame(const EngineParams& p, const FrameCtx& ctx);
  // t[i] = shelves(y[i]). Traces BassDb and TrebleDb.
  void process(const double* y, double* t, int n, const FrameCtx& ctx);

  double bassDb() const;      // smoothed bass shelf gain, dB
  double trebleDb() const;    // smoothed treble shelf gain, dB

private:
  int voiceRate_ = 192000;
};

}  // namespace vcx3::organ
