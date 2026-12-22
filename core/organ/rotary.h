// R-E11 rotary effect (host rate): two rotors (rate 1-pole, triangle LFO, BBD delay), low and high paths,
// mix, the Stereo right channel (second delay-line pair with -tri), ROTARY ON mix r (1 ms 1-pole). Runs at
// all times.
//
// BBD model (§14 latitude): a fractional delay line read with 4-point Lagrange interpolation at
// d x f_s samples, d = 256 / f_bbd evaluated per sample. The left and right delay lines of a rotor carry the
// same input (both are fed from the shared input filters), so they share one buffer with two read taps.
// Filters: bilinear transform pre-warped at each section's characteristic frequency.
#pragma once

#include "organ/b_filters.h"
#include "organ/blocks.h"
#include "organ/probe.h"
#include "organ/smoothers.h"

namespace vtx3::organ {

struct RotaryIo {
  double* out[2];       // `out` of R-E11 (the volume input), channel 0 = L, 1 = R
  double* wetLow[2];    // wet_low of the left path (0) and the right path (1)
  double* wetHigh[2];   // wet_high of the left path (0) and the right path (1)
};

class Rotary : public StageBase {
public:
  void prepare(int hostRate);       // allocates the delay lines for f_s
  // Rotor rates at their targets, phases 0, delay lines and filters cleared, r at its target.
  void reset(const EngineParams& p);
  // Frame boundary: RO, RF, RotaryOutput, the five rotary trims.
  void onFrame(const EngineParams& p, const FrameCtx& ctx);
  // in[0..n-1] (the rotary input) -> io, n = 1..kHostChunk. With the Mono setting both out channels carry
  // the left-channel signal. Traces RotorRate, RotorPhase, BbdDelay, RotaryMix.
  void process(const double* in, const RotaryIo& io, int n, const FrameCtx& ctx);

  double rate(int rotor) const;               // v in Hz, rotor 0 low / 1 high
  double phase(int rotor) const;              // phi in [0, 1)
  double delay(int rotor, int channel) const; // BBD delay in seconds
  double mix() const;                         // r
#if VTX3_TEST_BUILD
  // AC-E14.1: rates, phases, mix, delays, every filter section and both delay lines.
  void forEachState(StateVisitor& v) const {
    for (int r = 0; r < 2; ++r) {
      rate_[r].forEachState(v, "rotary.rate");
      v.visit("rotary.phase", phase_[r]);
      v.visit("rotary.depth", depth_[r]);
      v.visitAll("rotary.delay", delay_[r], 2);
      line_[r].forEachState(v, "rotary.line");
    }
    v.visit("rotary.am", am_);
    mix_.forEachState(v, "rotary.mix");
    lowPre_.forEachState(v, "rotary.lowPre");
    highHp_.forEachState(v, "rotary.highHp");
    highPre_.forEachState(v, "rotary.highPre");
    for (int c = 0; c < 2; ++c) {
      lowPost_[c].forEachState(v, "rotary.lowPost");
      highPostA_[c].forEachState(v, "rotary.highPostA");
      highPostB_[c].forEachState(v, "rotary.highPostB");
    }
  }
#endif

private:
  void applyParams(const EngineParams& p);
  double bbdDelay(int rotor, double tri) const;   // d = 256 / (f_c (1 + m depth tri)), seconds

  int hostRate_ = 48000;
  double fs_ = 48000.0;
  double invFs_ = 1.0 / 48000.0;
  double maxDelaySamples_ = 0.0;

  OnePole rate_[2];         // v of the low (0) and high (1) rotor
  double phase_[2] = {0.0, 0.0};
  double depth_[2] = {1.0, 1.0};   // depth trims / 100
  double am_ = kRotAmDepth;        // AM-depth trim / 100
  bool stereo_ = false;
  OnePole mix_;             // r
  double delay_[2][2] = {{0.0, 0.0}, {0.0, 0.0}};   // [rotor][channel], seconds

  b::Biquad lowPre_;                     // 2-pole LP 4867 Hz, Q 0.91
  b::FirstOrder highHp_;                 // 1-pole HP 800 Hz
  b::Biquad highPre_;                    // 2-pole LP 4867 Hz, Q 0.91
  b::Biquad lowPost_[2];                 // 2-pole LP 658 Hz, Q 0.81, per channel
  b::Biquad highPostA_[2], highPostB_[2];   // two 2-pole LP 4522 Hz, Q 0.88, per channel
  b::DelayLine line_[2];                 // BBD input of the low (0) and high (1) rotor
};

}  // namespace vtx3::organ
