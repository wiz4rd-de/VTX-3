// The gentle top filters (R-E4a), see top_split.h.
#include "organ/top_split.h"

#include "organ/a_design.h"

namespace vtx3::organ {

void TopSplit::prepare(int voiceRate) {
  const double fs = static_cast<double>(voiceRate);
  rampLen_ = rampSamples(fs);
  for (int i = 0; i < kNumSplitBands; ++i) {
    const SplitBandHarp& h = kSplitBands[i];
    const double r2 = h.r2Star ? kFilterR2StarOhm : kFilterR2Ohm;
    const adesign::ParallelThird p =
        adesign::impulseInvariant(adesign::filterADenominator(kFilterParts[static_cast<int>(h.filter)], r2), fs);
    Band& b = bands_[i];
    b = Band{};
    b.q0 = p.q0;
    b.c0 = p.c0;
    b.n0 = p.n0;
    b.n1 = p.n1;
    b.d1 = p.d1;
    b.d2 = p.d2;
    b.weight = static_cast<double>(kBusHarp[h.footage][kBusesPerFootage - 1].rInOhm) / static_cast<double>(h.rInOhm);
  }
}

void TopSplit::clearFilters() {
  for (Band& b : bands_) b.y0 = b.z1 = b.z2 = 0.0;
}

void TopSplit::reset(const EngineParams& p) {
  clearFilters();
  for (Band& b : bands_) b.toneCount = 0;
  gain_.reset(p.gentleTop() ? 1.0 : 0.0);
}

void TopSplit::setLatched(KeyMask keys) {
  for (int i = 0; i < kNumSplitBands; ++i) {
    const SplitBandHarp& h = kSplitBands[i];
    Band& b = bands_[i];
    b.toneCount = 0;
    // Neither footage folds, so every tone belongs to exactly one key: k = t - 11 - o (R-E4).
    for (int t = h.toneLo; t <= h.toneHi; ++t) {
      const int key = t - 11 - kFootageHarp[h.footage].offset;
      if ((keys >> (key - 1)) & 1u) b.tone[b.toneCount++] = static_cast<uint8_t>(t);
    }
  }
}

void TopSplit::onFrame(const EngineParams& p) {
  const double target = p.gentleTop() ? 1.0 : 0.0;
  // Idle until now: the filters start from zero under the ramp.
  if (target != 0.0 && gain_.value() == 0.0 && !gain_.ramping()) clearFilters();
  gain_.retarget(target, rampLen_);
}

void TopSplit::process(const ToneBlock& tones, BusBlock& filtered, int n, const FrameCtx& ctx) {
  if (gain_.value() == 0.0 && !gain_.ramping()) return;
  const double dn = ctx.denorm;
  double sum[kNumFootages][kVoiceChunk];
  for (const SplitBandHarp& h : kSplitBands)
    for (int i = 0; i < n; ++i) sum[h.footage][i] = 0.0;
  for (int k = 0; k < kNumSplitBands; ++k) {
    Band& b = bands_[k];
    double x[kVoiceChunk];
    for (int i = 0; i < n; ++i) x[i] = 0.0;
    for (int j = 0; j < b.toneCount; ++j) {
      const double* t = tones.t[b.tone[j]];
      for (int i = 0; i < n; ++i) x[i] += t[i];
    }
    double* s = sum[kSplitBands[k].footage];
    for (int i = 0; i < n; ++i) {
      const double xi = x[i] * kBusAmplitudeV;
      b.y0 = b.q0 * b.y0 + b.c0 * xi + dn;
      const double yb = b.n0 * xi + b.z1;
      b.z1 = b.n1 * xi - b.d1 * yb + b.z2 + dn;
      b.z2 = dn - b.d2 * yb;
      s[i] += (b.y0 + yb) * b.weight;
    }
  }
  double g[kVoiceChunk];
  for (int i = 0; i < n; ++i) g[i] = gain_.next();
  for (int f : kSplitFootages) {
    double* o = filtered.b[busIndex(f, kBusesPerFootage)];
    for (int i = 0; i < n; ++i) o[i] = g[i] == 1.0 ? sum[f][i] : o[i] + g[i] * (sum[f][i] - o[i]);
  }
}

}  // namespace vtx3::organ
