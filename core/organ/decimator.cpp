// R-E1 decimator. Pass-through stub (every 4th voice sample, latency 0) with the final interface; filled
// by slice S4 (Engine B).
#include "organ/decimator.h"

namespace vcx3::organ {

void Decimator::prepare(int hostRate) { hostRate_ = hostRate; }

void Decimator::reset() {}

int Decimator::latencySamples() const { return 0; }

void Decimator::process(const double* voice, double* host, int nHost, const FrameCtx&) {
  for (int i = 0; i < nHost; ++i) host[i] = voice[kOversample * i];
}

}  // namespace vcx3::organ
