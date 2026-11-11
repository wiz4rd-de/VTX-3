// R-E9 key click. Zero stub (CLICK = 0, gate closed) with the final interface; filled by slice S3 (Engine A).
#include "organ/click.h"

namespace vcx3::organ {

void KeyClick::prepare(int voiceRate) { voiceRate_ = voiceRate; }

void KeyClick::reset(const EngineParams&) {}

void KeyClick::onFrame(const EngineParams&, const FrameCtx&) {}

void KeyClick::process(double* click, int n, const FrameCtx&) {
  for (int i = 0; i < n; ++i) click[i] = 0.0;
}

bool KeyClick::gateOpen() const { return false; }

double KeyClick::gain() const { return 0.0; }

uint32_t KeyClick::noiseState() const { return kClickSeed; }

}  // namespace vcx3::organ
