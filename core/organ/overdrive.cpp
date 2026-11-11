// R-E10 overdrive. Pass-through stub with the final interface; filled by slice S4 (Engine B).
#include "organ/overdrive.h"

namespace vcx3::organ {

void Overdrive::prepare(int voiceRate) { voiceRate_ = voiceRate; }

void Overdrive::reset(const EngineParams&) {}

void Overdrive::onFrame(const EngineParams&, const FrameCtx&) {}

void Overdrive::process(const double* x, double* y, int n, const FrameCtx&) {
  for (int i = 0; i < n; ++i) y[i] = x[i];
}

double Overdrive::potResistance() const { return 0.0; }

}  // namespace vcx3::organ
