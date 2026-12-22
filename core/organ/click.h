// R-E9 key click: a key-down trigger opens a 4 ms gate (not retriggerable while open); CLICK = CLICK_AMP_V x
// (KC/127) x n, n = xorshift32 white noise (R-E14): x ^= x << 13; x ^= x >> 17; x ^= x << 5, then
// n = (x >> 8) / 2^23 - 1, one value per voice sample while the gate is open (the generator advances only
// then). The gate opens at the trigger frame's first voice sample for round(0.004 x 4 f_s) samples.
#pragma once

#include <cstdint>

#include "organ/blocks.h"
#include "organ/probe.h"
#include "organ/smoothers.h"

namespace vtx3::organ {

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

  int gateSamples() const { return gateSamples_; }
#if VTX3_TEST_BUILD
  // AC-E14.1: the KC ramp (the gate and the noise generator are integers).
  void forEachState(StateVisitor& v) const { kc_.forEachState(v, "click.kc"); }
#endif

private:
  int voiceRate_ = 192000;
  int rampLen_ = 960;
  int gateSamples_ = 768;       // round(0.004 x voice rate)
  int remaining_ = 0;           // voice samples left in the open gate (0 = closed)
  uint32_t x_ = kClickSeed;
  LinearRamp kc_;
};

}  // namespace vtx3::organ
