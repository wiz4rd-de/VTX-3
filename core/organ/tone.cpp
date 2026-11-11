// R-E10 tone control. Pass-through stub with the final interface; filled by slice S4 (Engine B).
#include "organ/tone.h"

namespace vcx3::organ {

void ToneControl::prepare(int voiceRate) { voiceRate_ = voiceRate; }

void ToneControl::reset(const EngineParams&) {}

void ToneControl::onFrame(const EngineParams&, const FrameCtx&) {}

void ToneControl::process(const double* y, double* t, int n, const FrameCtx&) {
  for (int i = 0; i < n; ++i) t[i] = y[i];
}

double ToneControl::bassDb() const { return 0.0; }

double ToneControl::trebleDb() const { return 0.0; }

}  // namespace vcx3::organ
