// R-E5 fixed filters. Pass-through stub with the final interface; filled by slice S2 (Engine A).
#include "organ/filters.h"

#include <cstring>

namespace vcx3::organ {

void FixedFilterBank::prepare(int voiceRate) { voiceRate_ = voiceRate; }

void FixedFilterBank::reset() {}

void FixedFilterBank::process(const BusBlock& in, BusBlock& out, int n, const FrameCtx&) {
  for (int b = 0; b < kNumBuses; ++b) std::memcpy(out.b[b], in.b[b], sizeof(double) * static_cast<std::size_t>(n));
}

}  // namespace vcx3::organ
