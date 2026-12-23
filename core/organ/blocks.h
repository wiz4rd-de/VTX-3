// Shared types of the signal chain: buffer blocks, the per-frame context and the EngineParams snapshot the
// organ reads at every frame boundary. See docs/ARCHITECTURE.md "Signal chain".
//
// Rules every stage follows (block-size independence, AC-E1.2):
//   * process() is called with 1..kVoiceChunk voice samples (or 1..kHostChunk host samples); a call never
//     spans a frame boundary. Results must not depend on how a frame is split into calls: everything is
//     sample-sequential, nothing is computed "per call".
//   * Parameters change only in onFrame(), which is called at every frame boundary before the frame's
//     first sample. Ramps and smoothers advance per sample.
//   * Every recursive path adds ctx.denorm (+1e-20 on even frames, -1e-20 on odd frames) to its state update.
//   * No allocation, locks, logging or exceptions outside prepare().
#pragma once

#include <cstdint>

#include "organ/constants.h"
#include "organ/harp_table.h"
#include "vtx3/params.h"

namespace vtx3::organ {

constexpr int kVoiceChunk = 128;                    // voice-path samples per internal chunk
constexpr int kHostChunk = kVoiceChunk / kOversample;  // 32 host samples
constexpr int kNumManuals = 2;                      // 0 = upper, 1 = lower
constexpr int kNumSelectors = 4;                    // DRAWBAR, I, II, III

struct alignas(64) ToneBlock {
  // t[tone][sample] for samples 0 .. n-1. Each row has kToneRowSpare more entries that the tone generator
  // uses as scratch for its band-limiting look-ahead (their values mean nothing to other stages).
  static constexpr int kToneRowSpare = 4;
  double t[kNumTones][kVoiceChunk + kToneRowSpare];
};
struct alignas(64) BusBlock {
  double b[kNumBuses][kVoiceChunk];                 // b[busIndex(footage, bus)][sample]
};
struct alignas(64) FootageBlock {
  double p[kNumFootages][kVoiceChunk];              // p[footage][sample]
};

struct FrameCtx {
  int64_t frame = 0;          // frame index j
  int64_t hostSample = 0;     // B_j
  double denorm = kAntiDenormal;  // +kAntiDenormal on even frames, -kAntiDenormal on odd frames
  bool anyKeyTrigger = false;     // R-E3 percussion trigger fired at this boundary
  bool keyDownTrigger = false;    // R-E3 click trigger fired at this boundary
};

inline double denormFor(int64_t frame) { return (frame & 1) ? -kAntiDenormal : kAntiDenormal; }

// The values the DSP reads, copied from the panel model at frame boundaries. Indexed by Param; integers as
// stored (§4.1, §4.2, §4.4).
struct EngineParams {
  int16_t v[kNumParams] = {};

  int get(Param p) const { return v[index(p)]; }
  void set(Param p, int x) { v[index(p)] = static_cast<int16_t>(x); }
  bool dual() const { return get(Param::Mode) == 1; }
  bool stereo() const { return get(Param::RotaryOutput) == 1; }
  bool gentleTop() const { return get(Param::TopFilters) == 1; }
  // Drawbar position of footage f (0..8) on manual m.
  int drawbar(int manual, int footage) const {
    return get(manual == 0 ? upperDrawbar(footage) : lowerDrawbar(footage));
  }
  int selector(int manual) const { return get(manual == 0 ? Param::US : Param::LS); }
  double drawbarLawDb() const { return get(Param::TrimDrawbarLaw) / 10.0; }
};

}  // namespace vtx3::organ
