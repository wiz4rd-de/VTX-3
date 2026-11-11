// R-E1 decimator: voice path (4 f_s) -> host rate, flat +-0.1 dB to f_pass = min(20 kHz, 0.4535 f_s),
// >= 90 dB attenuation from f_s - f_pass. latencySamples() = group delay in host samples, rounded (the
// plugin reports it). Interface final; implementation filled by slice S4 (Engine B).
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"

namespace vcx3::organ {

class Decimator : public StageBase {
public:
  void prepare(int hostRate);       // filter design for f_s (may allocate)
  void reset();                     // zero history
  int latencySamples() const;
  // host[i] for i = 0..nHost-1 from voice[0 .. 4*nHost-1]; nHost = 1..kHostChunk.
  void process(const double* voice, double* host, int nHost, const FrameCtx& ctx);

private:
  int hostRate_ = 48000;
};

}  // namespace vcx3::organ
