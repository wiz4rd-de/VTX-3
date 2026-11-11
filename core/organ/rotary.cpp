// R-E11 rotary effect. Pass-through stub (out = input on both channels, wet signals 0) with the final
// interface; filled by slice S5 (Engine B).
#include "organ/rotary.h"

namespace vcx3::organ {

void Rotary::prepare(int hostRate) { hostRate_ = hostRate; }

void Rotary::reset(const EngineParams&) {}

void Rotary::onFrame(const EngineParams&, const FrameCtx&) {}

void Rotary::process(const double* in, const RotaryIo& io, int n, const FrameCtx&) {
  for (int i = 0; i < n; ++i) {
    io.out[0][i] = in[i];
    io.out[1][i] = in[i];
    io.wetLow[0][i] = io.wetLow[1][i] = 0.0;
    io.wetHigh[0][i] = io.wetHigh[1][i] = 0.0;
  }
}

double Rotary::rate(int) const { return 0.0; }

double Rotary::phase(int) const { return 0.0; }

double Rotary::delay(int, int) const { return 0.0; }

double Rotary::mix() const { return 0.0; }

}  // namespace vcx3::organ
