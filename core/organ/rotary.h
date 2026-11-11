// R-E11 rotary effect (host rate): two rotors (rate 1-pole, triangle LFO, BBD delay), low and high paths,
// mix, the Stereo right channel (second delay-line pair with -tri), ROTARY ON mix r (1 ms 1-pole). Runs at
// all times. Interface final; implementation filled by slice S5 (Engine B).
#pragma once

#include "organ/blocks.h"
#include "organ/probe.h"

namespace vcx3::organ {

struct RotaryIo {
  double* out[2];       // `out` of R-E11 (the volume input), channel 0 = L, 1 = R
  double* wetLow[2];    // wet_low of the left path (0) and the right path (1)
  double* wetHigh[2];   // wet_high of the left path (0) and the right path (1)
};

class Rotary : public StageBase {
public:
  void prepare(int hostRate);       // allocates the delay lines for f_s
  // Rotor rates at their targets, phases 0, delay lines and filters cleared, r at its target.
  void reset(const EngineParams& p);
  // Frame boundary: RO, RF, RotaryOutput, the five rotary trims.
  void onFrame(const EngineParams& p, const FrameCtx& ctx);
  // in[0..n-1] (the rotary input) -> io, n = 1..kHostChunk. With the Mono setting both out channels carry
  // the left-channel signal. Traces RotorRate, RotorPhase, BbdDelay, RotaryMix.
  void process(const double* in, const RotaryIo& io, int n, const FrameCtx& ctx);

  double rate(int rotor) const;               // v in Hz, rotor 0 low / 1 high
  double phase(int rotor) const;              // phi in [0, 1)
  double delay(int rotor, int channel) const; // BBD delay in seconds
  double mix() const;                         // r

private:
  int hostRate_ = 48000;
};

}  // namespace vcx3::organ
