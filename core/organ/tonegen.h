// R-E2 tone generator (slice S1): one master clock, twelve top-octave dividers, ÷2 chains, 97 tones that run
// continuously, band-limited at the voice-path rate.
//
// Method (DECISIONS.md "Engine"): every top-octave divider is an exact integer counter of master-clock
// cycles in 32.32 fixed point, advanced by delta = round(f_clk / f_voice x 2^32) per voice sample. Edge times
// follow exactly from the integer counters (sub-sample position = remainder / delta). Divided tones toggle at
// the falling edges of their parent, at the same instant (ripple counter). Each edge is band-limited by a
// cubic B-spline BLEP: the step is convolved with the centred cubic B-spline (support 4 voice samples, a
// sinc^4 response), which needs a look-ahead of 2 samples, so tone outputs are delayed by kDelaySamples.
#pragma once

#include <cstdint>

#include "organ/blocks.h"
#include "organ/probe.h"
#include "organ/state_visitor.h"

namespace vcx3::organ {

class ToneGenerator : public StageBase {
public:
  static constexpr int kDelaySamples = 2;   // band-limiting look-ahead, voice samples

  void prepare(int voiceRate);              // sets the start state (R-E2) at the current tune
  void reset();                             // start state: top counters at the start of the high phase,
                                            // every divider stage high
  void setTune(int tune);                   // 0..127 (§4.2); takes effect from the next sample, phases kept
  void render(ToneBlock& out, int n);       // n = 1..kVoiceChunk voice samples

  int tune() const { return tune_; }
  double clockHz() const { return clockHz_; }
  double frequency(int tone) const;         // nominal frequency of tone t at the current tune
  uint64_t delta() const { return delta_; } // clock cycles per voice sample, 32.32 fixed point
#if VCX3_TEST_BUILD
  // AC-E14.1: the floating-point state (band-limiting history and spill, zero-mean offsets, clock).
  void forEachState(StateVisitor& v) const {
    v.visit("tonegen.clock", clockHz_);
    for (int t = 0; t < kNumTones; ++t) {
      v.visitAll("tonegen.hist", hist_[t], 2);
      v.visitAll("tonegen.spill", spill_[t], 2);
      v.visit("tonegen.dc", dc_[t]);
    }
  }
#endif

private:
  struct Edge {
    int sample;       // first chunk sample (0..n-1) carrying the new level
    double delta;     // new level - old level (+2 or -2)
    double r[4];      // BLEP residual at the 4 samples around the edge (a function of the edge time only)
  };
  static constexpr int kMaxEdges = 24;      // per tone per chunk (top tones: <= 13 at the highest rate)

  void addEdge(int tone, int sample, const double (&r)[4], double delta);

  int voiceRate_ = 192000;
  int tune_ = 64;
  double clockHz_ = kMasterClockHz;
  uint64_t delta_ = 0;

  struct Top {
    int64_t count = 0;      // counter at the last processed sample (32.32 clock cycles), in [-delta, wrap)
    int64_t fall = 0;       // falling threshold N x TOS_DUTY x 2^32
    int64_t wrap = 0;       // N x 2^32
    bool high = true;
    uint16_t chain = 0;     // bit s-1 = level of divider stage s (1 = high)
    int stages = 7;
    int tone = 0;
  };
  Top top_[12];

  int8_t level_[kNumTones] = {};        // naive level (+1 / -1) of the last processed sample
  double dc_[kNumTones] = {};           // zero-mean offset (non-zero only for top tones if TOS_DUTY != 0.5)
  double hist_[kNumTones][2] = {};      // internal samples s0-2, s0-1 (naive level + corrections)
  double spill_[kNumTones][2] = {};     // corrections already due for internal samples s0, s0+1
  Edge edges_[kNumTones][kMaxEdges];
  int edgeCount_[kNumTones] = {};
};

}  // namespace vcx3::organ
