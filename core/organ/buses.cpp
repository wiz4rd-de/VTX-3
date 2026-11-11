// R-E4 bus signals, see buses.h.
#include "organ/buses.h"

#include <cstring>

namespace vcx3::organ {

namespace {
HarpMap buildHarpMap() {
  HarpMap m{};
  for (int f = 0; f < kNumFootages; ++f) {
    for (int k = 1; k <= kNumKeys; ++k) {
      m.tone[f][k - 1] = static_cast<uint8_t>(harpTone(f, k));
      m.bus[f][k - 1] = static_cast<uint8_t>(busIndex(f, harpBus(f, k)));
    }
  }
  return m;
}
}  // namespace

const HarpMap& harpMap() {
  static const HarpMap m = buildHarpMap();
  return m;
}

void HarpBuses::reset() { std::memset(termCount_, 0, sizeof termCount_); }

void HarpBuses::setLatched(KeyMask keys) {
  const HarpMap& map = harpMap();
  uint8_t counts[kNumBuses][kNumTones];
  std::memset(counts, 0, sizeof counts);
  for (int k = 1; k <= kNumKeys; ++k) {
    if (!((keys >> (k - 1)) & 1u)) continue;
    for (int f = 0; f < kNumFootages; ++f) ++counts[map.bus[f][k - 1]][map.tone[f][k - 1]];
  }
  for (int b = 0; b < kNumBuses; ++b) {
    int c = 0;
    for (int t = 0; t < kNumTones && c < kMaxTermsPerBus; ++t) {
      if (counts[b][t]) {
        terms_[b][c].tone = static_cast<uint8_t>(t);
        terms_[b][c].count = static_cast<double>(counts[b][t]);
        ++c;
      }
    }
    termCount_[b] = static_cast<uint8_t>(c);
  }
}

void HarpBuses::render(const ToneBlock& tones, BusBlock& out, int n) const {
  for (int b = 0; b < kNumBuses; ++b) {
    double* o = out.b[b];
    const int tc = termCount_[b];
    if (tc == 0) {
      for (int i = 0; i < n; ++i) o[i] = 0.0;
      continue;
    }
    const Term* tm = terms_[b];
    {
      const double* x = tones.t[tm[0].tone];
      const double c = tm[0].count;
      for (int i = 0; i < n; ++i) o[i] = c * x[i];
    }
    for (int j = 1; j < tc; ++j) {
      const double* x = tones.t[tm[j].tone];
      const double c = tm[j].count;
      for (int i = 0; i < n; ++i) o[i] += c * x[i];
    }
    for (int i = 0; i < n; ++i) o[i] *= kBusAmplitudeV;
  }
}

}  // namespace vcx3::organ
