// R-E10 tone control: first-order low shelf (250 Hz) and high shelf (3 kHz) in series, bilinear with
// pre-warping at the midpoints; the shelf gains in dB ramp (5 ms); exactly unity at 64. The stage output passes
// the op-amp soft rail (rail.h, v1.4). Voice-path rate.
//
// Coefficients are recomputed on every sample of a ramp (§14: coefficient-update granularity). A shelf
// whose gain is 0 dB and not ramping is bypassed (output = input exactly) as soon as its state has
// settled (|x1 - y1| <= 1e-12 V, immediately after reset()); while bypassed its state tracks the input,
// so leaving the bypass starts from the state of a unity filter.
#pragma once

#include <initializer_list>

#include "organ/blocks.h"
#include "organ/probe.h"
#include "organ/smoothers.h"

namespace vtx3::organ {

class ToneControl : public StageBase {
public:
  void prepare(int voiceRate);
  void reset(const EngineParams& p);                 // zero state, shelf gains at their targets
  void onFrame(const EngineParams& p, const FrameCtx& ctx);
  // t[i] = shelves(y[i]). Traces BassDb and TrebleDb.
  void process(const double* y, double* t, int n, const FrameCtx& ctx);

  double bassDb() const;      // smoothed bass shelf gain, dB
  double trebleDb() const;    // smoothed treble shelf gain, dB
#if VTX3_TEST_BUILD
  // AC-E14.1: both shelves' states, coefficients and dB ramps.
  void forEachState(StateVisitor& v) const {
    for (const Shelf* s : {&bass_, &treble_}) {
      for (double x : {s->t, s->b0, s->b1, s->a1, s->x1, s->y1, s->coeffDb}) v.visit("tone.shelf", x);
      s->db.forEachState(v, "tone.db");
    }
  }
#endif

  // Shelf gain in dB for a knob value: 12 dB x clamp((v - 64) / 63, -1, 1).
  static double knobDb(int v);

private:
  struct Shelf {
    bool treble = false;
    double t = 0.0;                 // tan(pi f_m / f_v), the pre-warping term at the midpoint
    double b0 = 1.0, b1 = 0.0, a1 = 0.0;
    double x1 = 0.0, y1 = 0.0;
    double coeffDb = 0.0;           // gain the coefficients belong to
    bool bypass = true;
    LinearRamp db;

    void design(double gainDb);
    double process(double x, double denorm);
  };

  int voiceRate_ = 192000;
  int rampLen_ = 960;
  Shelf bass_, treble_;
};

}  // namespace vtx3::organ
