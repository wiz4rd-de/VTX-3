// R-E7 drawbars, presets, selector. Pass-through stub (M = sum of the nine (P) outputs, gains reported as 0)
// with the final interface; filled by slice S2 (Engine A).
#include "organ/mixer.h"

namespace vcx3::organ {

void ManualMixer::prepare(int voiceRate) { voiceRate_ = voiceRate; }

void ManualMixer::reset(const EngineParams&, int manual) { manual_ = manual; }

void ManualMixer::onFrame(const EngineParams&, int manual, const FrameCtx&) { manual_ = manual; }

void ManualMixer::process(const FootageBlock& p, double* m, int n, const FrameCtx&) {
  for (int i = 0; i < n; ++i) {
    double s = 0.0;
    for (int f = 0; f < kNumFootages; ++f) s += p.p[f][i];
    m[i] = s;
  }
}

double ManualMixer::drawbarGain(int) const { return 0.0; }

double ManualMixer::gate(int) const { return 0.0; }

}  // namespace vcx3::organ
