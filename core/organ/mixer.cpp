// R-E7 drawbars, presets, selector, see mixer.h.
#include "organ/mixer.h"

#include "organ/dmath.h"

namespace vtx3::organ {

namespace {

// Sum of the (P) outputs selected by `mask` (bit f = footage f), in panel order.
inline double presetSum(uint16_t mask, const double (&pf)[kNumFootages]) {
  double s = 0.0;
  bool first = true;
  for (int f = 0; f < kNumFootages; ++f) {
    if (((mask >> f) & 1u) == 0u) continue;
    s = first ? pf[f] : s + pf[f];
    first = false;
  }
  return s;
}

}  // namespace

double ManualMixer::drawbarLaw(int position, double dbPerStep) {
  if (position <= 0) return 0.0;
  if (position >= 8) return 1.0;
  return dmath::pow10(-dbPerStep * static_cast<double>(8 - position) / 20.0);
}

void ManualMixer::prepare(int voiceRate) {
  voiceRate_ = voiceRate;
  rampLen_ = rampSamples(static_cast<double>(voiceRate));
  for (OnePole& g : gates_) g.setTimeConstant(kSelectorTauS, static_cast<double>(voiceRate));
}

void ManualMixer::reset(const EngineParams& p, int manual) {
  manual_ = manual;
  const double law = p.drawbarLawDb();
  for (int f = 0; f < kNumFootages; ++f) drawbar_[f].reset(drawbarLaw(p.drawbar(manual, f), law));
  const int sel = p.selector(manual);
  for (int i = 0; i < kNumSelectors; ++i) gates_[i].reset(i == sel ? 1.0 : 0.0);
}

void ManualMixer::onFrame(const EngineParams& p, int manual, const FrameCtx&) {
  manual_ = manual;
  const double law = p.drawbarLawDb();
  for (int f = 0; f < kNumFootages; ++f) drawbar_[f].retarget(drawbarLaw(p.drawbar(manual, f), law), rampLen_);
  const int sel = p.selector(manual);
  for (int i = 0; i < kNumSelectors; ++i) gates_[i].setTarget(i == sel ? 1.0 : 0.0);
}

void ManualMixer::process(const FootageBlock& p, double* m, int n, const FrameCtx& ctx) {
  [[maybe_unused]] const int dbIdx = manual_ * kNumFootages;
  [[maybe_unused]] const int gtIdx = manual_ * kNumSelectors;
  for (int i = 0; i < n; ++i) {
    double pf[kNumFootages];
    double g[kNumFootages];
    for (int f = 0; f < kNumFootages; ++f) {
      pf[f] = p.p[f][i];
      g[f] = drawbar_[f].next();
      VTX3_TRACE(probe_, test::Point::DrawbarGain, dbIdx + f, g[f]);
    }
    double gt[kNumSelectors];
    for (int k = 0; k < kNumSelectors; ++k) {
      gt[k] = gates_[k].next(ctx.denorm);
      VTX3_TRACE(probe_, test::Point::SelectorGate, gtIdx + k, gt[k]);
    }
    double d = g[0] * pf[0];
    for (int f = 1; f < kNumFootages; ++f) d = d + g[f] * pf[f];
    const double mix[kNumSelectors] = {d, presetSum(kPresetI, pf), presetSum(kPresetII, pf), presetSum(kPresetIII, pf)};
    double s = gt[0] * mix[0];
    for (int k = 1; k < kNumSelectors; ++k) s = s + gt[k] * mix[k];
    m[i] = -kMixerGain * s;
  }
}

double ManualMixer::drawbarGain(int footage) const { return drawbar_[footage].value(); }

double ManualMixer::gate(int selector) const { return gates_[selector].value(); }

}  // namespace vtx3::organ
