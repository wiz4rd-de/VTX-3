// R-E3 key scan (slice S1): 61 key states per manual held by 17 sources, latched once per frame.
//
// Holds: each source holds a given key at most once, on one manual (a repeated note-on from the same source
// is ignored even if routing has changed meanwhile, DECISIONS.md); a source's note-off releases its hold on
// whichever manual holds it. A key is down while at least one source holds it. latch() copies the down
// states into the latched states at a frame boundary and computes the two triggers.
#pragma once

#include <cstdint>

#include "organ/constants.h"

namespace vtx3::organ {

using KeyMask = uint64_t;   // bit k-1 = key k (1..61)
constexpr KeyMask kAllKeys = (KeyMask{1} << kNumKeys) - 1;

struct LatchResult {
  KeyMask latched[2] = {0, 0};
  KeyMask newlyDown[2] = {0, 0};
  bool anyKeyTrigger = false;    // upper manual: no key latched -> at least one (percussion, R-E3)
  bool keyDownTrigger = false;   // at least one key of either manual newly latched (click, R-E3)
  bool changed[2] = {false, false};
};

class KeyScan {
public:
  static constexpr int kMidiSourceMask = 0xFFFF;              // sources 0..15
  static constexpr int kKeyboardSourceMask = 1 << kKeyboardSource;

  void reset();                                   // releases every hold and clears the latched states

  // key 1..61, manual 0 upper / 1 lower, source 0..16. Returns false if ignored.
  bool press(int source, int manual, int key);
  bool release(int source, int key);              // on whichever manual the source holds the key
  void releaseSources(uint32_t sourceMask, unsigned manualMask);   // manualMask bit 0 upper, bit 1 lower
  void releaseManual(int manual);                 // every source (Dual -> Single)

  bool down(int manual, int key) const { return (down_[manual] >> (key - 1)) & 1u; }
  KeyMask downMask(int manual) const { return down_[manual]; }
  KeyMask latchedMask(int manual) const { return latched_[manual]; }
  bool latched(int manual, int key) const { return (latched_[manual] >> (key - 1)) & 1u; }

  // Frame boundary: latched = down (or the forced mask where force[m] is set), triggers.
  void latch(LatchResult& out, const bool force[2], const KeyMask forced[2]);

private:
  void recompute(int manual, int key);

  int8_t holder_[kNumSources][kNumKeys];   // -1 none, else the manual the source holds the key on
  uint8_t count_[2][kNumKeys];             // number of sources holding the key on the manual
  KeyMask down_[2] = {0, 0};
  KeyMask latched_[2] = {0, 0};
};

}  // namespace vtx3::organ
