// R-E8 percussion. Zero stub (PERC = 0, e = 0) with the final interface; filled by slice S3 (Engine A).
#include "organ/percussion.h"

namespace vcx3::organ {

void Percussion::prepare(int voiceRate) { voiceRate_ = voiceRate; }

void Percussion::reset(const EngineParams&) {}

void Percussion::onFrame(const EngineParams&, const FrameCtx&) {}

void Percussion::process(const double*, const double*, double* perc, int n, const FrameCtx&) {
  for (int i = 0; i < n; ++i) perc[i] = 0.0;
}

double Percussion::envelope() const { return 0.0; }

double Percussion::volumeGain() const { return 0.0; }

}  // namespace vcx3::organ
