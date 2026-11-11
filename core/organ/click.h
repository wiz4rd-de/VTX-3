// R-E9 key click: a key-down trigger opens a 4 ms gate (not retriggerable while open); CLICK = CLICK_AMP_V x
// (KC/127) x n, n = xorshift32 white noise (R-E14). Interface final; implementation filled by slice S3
// (Engine A).
#pragma once

#include <cstdint>

#include "organ/blocks.h"
#include "organ/probe.h"

namespace vcx3::organ {

class KeyClick : public StageBase {
public:
  void prepare(int voiceRate);
  void reset(const EngineParams& p);                 // gate closed, noise seeded 0x56435833, KC gain at target
  // Frame boundary: ctx.keyDownTrigger opens the gate for round(0.004 x 4 f_s) voice samples unless open;
  // KC ramps (5 ms).
  void onFrame(const EngineParams& p, const FrameCtx& ctx);
  // click[i]. Traces ClickGain and ClickGate.
  void process(double* click, int n, const FrameCtx& ctx);

  bool gateOpen() const;
  double gain() const;          // smoothed KC/127
  uint32_t noiseState() const;  // xorshift32 state

private:
  int voiceRate_ = 192000;
};

}  // namespace vcx3::organ
