// R-E10 tone control, see tone.h.
//
// Bilinear transform with pre-warping at the midpoint w_m: s = (w_m / t) (1 - z^-1) / (1 + z^-1), t = tan(w_m T / 2).
// With r = sqrt(k):
//   bass   (s + w_b r) / (s + w_b / r)      -> (1 + t r) + (t r - 1) z^-1  over  (1 + t / r) + (t / r - 1) z^-1
//   treble k (s + w_t / r) / (s + w_t r)    -> (k + t r) + (t r - k) z^-1  over  (1 + t r) + (t r - 1) z^-1
#include "organ/tone.h"

#include "organ/dmath.h"
#include "organ/rail.h"

namespace vtx3::organ {

namespace {
constexpr double kSettledV = 1e-12;   // a 0 dB shelf is bypassed once |x1 - y1| is below this
}

double ToneControl::knobDb(int v) {
  double r = static_cast<double>(v - 64) / 63.0;
  if (r > 1.0) r = 1.0;
  if (r < -1.0) r = -1.0;
  return kToneRangeDb * r;
}

void ToneControl::Shelf::design(double gainDb) {
  coeffDb = gainDb;
  const double r = dmath::pow10(gainDb / 40.0);   // sqrt(k), k = 10^(gain / 20)
  double nb0, nb1, d0, d1;
  if (treble) {
    const double k = r * r;
    nb0 = k + t * r;
    nb1 = t * r - k;
    d0 = 1.0 + t * r;
    d1 = t * r - 1.0;
  } else {
    nb0 = 1.0 + t * r;
    nb1 = t * r - 1.0;
    d0 = 1.0 + t / r;
    d1 = t / r - 1.0;
  }
  b0 = nb0 / d0;
  b1 = nb1 / d0;
  a1 = d1 / d0;
}

double ToneControl::Shelf::process(double x, double denorm) {
  const double g = db.next();
  const bool unity = g == 0.0 && !db.ramping();
  if (unity && bypass) {
    x1 = y1 = x;
    return x;
  }
  bypass = false;
  if (g != coeffDb) design(g);
  const double y = b0 * x + b1 * x1 - a1 * y1 + denorm;
  x1 = x;
  y1 = y;
  if (unity && dmath::fabs(y - x) <= kSettledV) bypass = true;
  return y;
}

void ToneControl::prepare(int voiceRate) {
  voiceRate_ = voiceRate;
  rampLen_ = rampSamples(static_cast<double>(voiceRate));
  bass_.treble = false;
  bass_.t = dmath::tan(dmath::kPi * kToneBassHz / static_cast<double>(voiceRate));
  treble_.treble = true;
  treble_.t = dmath::tan(dmath::kPi * kToneTrebleHz / static_cast<double>(voiceRate));
}

void ToneControl::reset(const EngineParams& p) {
  Shelf* shelves[2] = {&bass_, &treble_};
  const double targets[2] = {knobDb(p.get(Param::BA)), knobDb(p.get(Param::TR))};
  for (int i = 0; i < 2; ++i) {
    Shelf& s = *shelves[i];
    s.db.reset(targets[i]);
    s.x1 = s.y1 = 0.0;
    s.design(targets[i]);
    s.bypass = targets[i] == 0.0;
  }
}

void ToneControl::onFrame(const EngineParams& p, const FrameCtx&) {
  bass_.db.retarget(knobDb(p.get(Param::BA)), rampLen_);
  treble_.db.retarget(knobDb(p.get(Param::TR)), rampLen_);
}

void ToneControl::process(const double* y, double* t, int n, const FrameCtx& ctx) {
  for (int i = 0; i < n; ++i) {
    const double b = bass_.process(y[i], ctx.denorm);
    VTX3_TRACE(probe_, test::Point::BassDb, 0, bass_.db.value());
    t[i] = opAmpRail(treble_.process(b, ctx.denorm));   // the stage's op-amp output (v1.4)
    VTX3_TRACE(probe_, test::Point::TrebleDb, 0, treble_.db.value());
  }
}

double ToneControl::bassDb() const { return bass_.db.value(); }

double ToneControl::trebleDb() const { return treble_.db.value(); }

}  // namespace vtx3::organ
