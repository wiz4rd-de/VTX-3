// R-E8 percussion, see percussion.h.
#include "organ/percussion.h"

#include "organ/dmath.h"

namespace vtx3::organ {

namespace {
int clampPd(int pd) { return pd < 0 ? 0 : (pd > 127 ? 127 : pd); }
}  // namespace

double Percussion::decayTau(int pd) {
  const double x = static_cast<double>(clampPd(pd)) / 127.0;
  const double a = (dmath::pow10(kPercPotLawDecades * x) - 1.0) / (dmath::pow10(kPercPotLawDecades) - 1.0);
  return kPercCapF * (kPercFixedOhm + kPercPotOhm * a);
}

void Percussion::prepare(int voiceRate) {
  voiceRate_ = voiceRate;
  rampLen_ = rampSamples(static_cast<double>(voiceRate));
  for (int pd = 0; pd < kPdSteps; ++pd)
    decay_[pd] = dmath::exp(-1.0 / (decayTau(pd) * static_cast<double>(voiceRate)));
}

void Percussion::reset(const EngineParams& p) {
  e_ = 0.0;
  k_ = decay_[clampPd(p.get(Param::PD))];
  sw4_ = p.get(Param::P4) != 0 ? 1.0 : 0.0;
  sw3_ = p.get(Param::P3) != 0 ? 1.0 : 0.0;
  pv_.reset(static_cast<double>(p.get(Param::PV)) / 127.0);
}

void Percussion::onFrame(const EngineParams& p, const FrameCtx& ctx) {
  k_ = decay_[clampPd(p.get(Param::PD))];
  sw4_ = p.get(Param::P4) != 0 ? 1.0 : 0.0;
  sw3_ = p.get(Param::P3) != 0 ? 1.0 : 0.0;
  pv_.retarget(static_cast<double>(p.get(Param::PV)) / 127.0, rampLen_);
  if (ctx.anyKeyTrigger) e_ = 1.0;
}

void Percussion::process(const double* p4, const double* p223, double* perc, int n, const FrameCtx& ctx) {
  const double level = -kMixerGain * kPercLevelGain;
  double e = e_;
  for (int i = 0; i < n; ++i) {
    const double pv = pv_.next();
    const double sp = sw4_ * p4[i] + sw3_ * p223[i];
    perc[i] = level * pv * e * sp;
    VTX3_TRACE(probe_, test::Point::PercEnvelope, 0, e);
    VTX3_TRACE(probe_, test::Point::PercVolumeGain, 0, pv);
    e = e * k_ + ctx.denorm;
  }
  e_ = e;
}

double Percussion::envelope() const { return e_; }

double Percussion::volumeGain() const { return pv_.value(); }

}  // namespace vtx3::organ
