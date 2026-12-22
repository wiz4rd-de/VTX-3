// The gentle top filters (R-E4a, setting "Top filters", v1.8): on the hardware the keyer chip joins the last two
// tone groups of 5 1/3' and of 2 2/3' into one output (S21', S10'), so bus 5 of these footages spans 20 tones
// and its filter (F9, F10) has to be wide. With the setting on Gentle each joined bus is split again into its
// two groups, each with a filter and an input resistor of its own (kSplitBands in harp_table.h).
//
// One per manual. It runs between the fixed filters and the footage summers and replaces the filtered bus 5 of
// the two footages: out = o + g (s - o), where o is the filtered bus 5, s the sum of the two split bands
// referred to R_in of bus 5, and g a 5 ms linear ramp (R-E1) between 0 (Original) and 1 (Gentle). While g is
// settled at 0 nothing is computed and nothing is written, so Original is bit-identical to a chain without
// this stage.
#pragma once

#include <initializer_list>

#include "organ/blocks.h"
#include "organ/keyscan.h"
#include "organ/smoothers.h"
#include "organ/state_visitor.h"

namespace vtx3::organ {

class TopSplit {
public:
  void prepare(int voiceRate);              // coefficients of the split-band filters
  void reset(const EngineParams& p);        // zero state, no key latched, g at its target
  void setLatched(KeyMask keys);            // rebuilds the per-band tone lists (frame boundary)
  void onFrame(const EngineParams& p);      // target of g
  // Replaces filtered bus 5 of the split footages in `filtered`, n = 1..kVoiceChunk.
  void process(const ToneBlock& tones, BusBlock& filtered, int n, const FrameCtx& ctx);

#if VTX3_TEST_BUILD
  // AC-E14.1: the ramp and every recursive state value and coefficient.
  void forEachState(StateVisitor& v) const {
    gain_.forEachState(v, "topSplit.gain");
    for (const Band& b : bands_) {
      for (double x : {b.q0, b.c0, b.n0, b.n1, b.d1, b.d2, b.weight}) v.visit("topSplit.coef", x);
      for (double x : {b.y0, b.z1, b.z2}) v.visit("topSplit.state", x);
    }
  }
#endif

private:
  static constexpr int kMaxTones = 13;      // the widest split band
  struct Band {
    double q0, c0, n0, n1, d1, d2;          // filter A, as in filters.h
    double weight;                          // R_in of bus 5 / R_in of the band
    double y0, z1, z2;
    uint8_t tone[kMaxTones];                // keyed tones, ascending
    int toneCount;
  };
  void clearFilters();

  int rampLen_ = 0;
  LinearRamp gain_;
  Band bands_[kNumSplitBands] = {};
};

}  // namespace vtx3::organ
