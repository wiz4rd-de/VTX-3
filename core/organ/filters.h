// R-E5 fixed filters: one per bus, 45 per manual (filter A: exact third-order network; filter B: F8 one
// pole). Interface final; implementation filled by slice S2 (Engine A).
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"

namespace vcx3::organ {

class FixedFilterBank : public StageBase {
public:
  void prepare(int voiceRate);      // coefficients of the 45 filters at the voice-path rate
  void reset();                     // zero state (prepare(), Single -> Dual for the lower manual)
  // out.b[i] = filter_i(in.b[i]) for the 45 buses, n = 1..kVoiceChunk.
  void process(const BusBlock& in, BusBlock& out, int n, const FrameCtx& ctx);

private:
  int voiceRate_ = 192000;
};

}  // namespace vcx3::organ
