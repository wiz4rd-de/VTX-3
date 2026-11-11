// R-E4 bus signals (slice S1): bus = A_S x sum of the tones of the latched-down keys of one manual that the
// harp table (harp_table.h) maps to the bus. A tone selected by a folded and an unfolded key on the same bus
// is counted twice. Sums run in ascending tone order, so results are deterministic.
#pragma once

#include <cstdint>

#include "organ/blocks.h"
#include "organ/keyscan.h"

namespace vcx3::organ {

// The key -> (tone, bus) map of R-E4, computed once from harp_table.h.
struct HarpMap {
  uint8_t tone[kNumFootages][kNumKeys];   // tone of key k on footage f: tone[f][k-1]
  uint8_t bus[kNumFootages][kNumKeys];    // flat bus index (footage*5 + bus-1)
};
const HarpMap& harpMap();

class HarpBuses {
public:
  static constexpr int kMaxTermsPerBus = 24;   // the widest bus range is 20 tones

  void reset();                         // no key latched
  void setLatched(KeyMask keys);        // rebuilds the per-bus tone lists (frame boundary)
  void render(const ToneBlock& tones, BusBlock& out, int n) const;

private:
  struct Term {
    uint8_t tone;
    double count;    // 1 or 2 (folded and unfolded key on the same tone)
  };
  Term terms_[kNumBuses][kMaxTermsPerBus];
  uint8_t termCount_[kNumBuses] = {};
};

}  // namespace vcx3::organ
