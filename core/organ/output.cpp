// R-E12 volume and output. Pass-through stub (node = out, output = node) with the final interface; filled
// by slice S4 (Engine B).
#include "organ/output.h"

namespace vcx3::organ {

void OutputStage::prepare(int hostRate) { hostRate_ = hostRate; }

void OutputStage::reset(const EngineParams&) {}

void OutputStage::onFrame(const EngineParams&, const FrameCtx&) {}

void OutputStage::process(const double* const out[2], double* const node[2], float* L, float* R, int n,
                          const FrameCtx&) {
  for (int i = 0; i < n; ++i) {
    node[0][i] = out[0][i];
    node[1][i] = out[1][i];
    L[i] = static_cast<float>(node[0][i]);
    R[i] = static_cast<float>(node[1][i]);
  }
}

double OutputStage::volumeGain() const { return 0.0; }

double OutputStage::expressionGain() const { return 0.0; }

}  // namespace vcx3::organ
