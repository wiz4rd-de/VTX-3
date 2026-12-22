// R-E4 bus signals, see buses.h.
#include "organ/buses.h"

#include <cstring>

namespace vtx3::organ {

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

namespace {

// One pass of up to four terms over the samples: o = [o +] c0 x0 + c1 x1 + ... (left to right) [x A_S]. With
// Unit, every count of the pass is 1 and c x is x itself (1 x is exact), so the products are skipped.
template <int K, bool First, bool Last, bool Unit>
void busPass(double* o, const double* const* x, const double* c, int n) {
  const double* x0 = x[0];
  const double* x1 = x[K > 1 ? 1 : 0];
  const double* x2 = x[K > 2 ? 2 : 0];
  const double* x3 = x[K > 3 ? 3 : 0];
  const double c0 = c[0], c1 = c[K > 1 ? 1 : 0], c2 = c[K > 2 ? 2 : 0], c3 = c[K > 3 ? 3 : 0];
  for (int i = 0; i < n; ++i) {
    const double t0 = Unit ? x0[i] : c0 * x0[i];
    double v = First ? t0 : o[i] + t0;
    if (K > 1) v = v + (Unit ? x1[i] : c1 * x1[i]);
    if (K > 2) v = v + (Unit ? x2[i] : c2 * x2[i]);
    if (K > 3) v = v + (Unit ? x3[i] : c3 * x3[i]);
    o[i] = Last ? v * kBusAmplitudeV : v;
  }
}

template <int K, bool Unit>
void busPassU(bool first, bool last, double* o, const double* const* x, const double* c, int n) {
  if (first) {
    if (last) busPass<K, true, true, Unit>(o, x, c, n);
    else busPass<K, true, false, Unit>(o, x, c, n);
  } else {
    if (last) busPass<K, false, true, Unit>(o, x, c, n);
    else busPass<K, false, false, Unit>(o, x, c, n);
  }
}

template <int K>
void busPassK(bool first, bool last, bool unit, double* o, const double* const* x, const double* c, int n) {
  if (unit) busPassU<K, true>(first, last, o, x, c, n);
  else busPassU<K, false>(first, last, o, x, c, n);
}

}  // namespace

// bus = A_S x (((c_1 t_1 + c_2 t_2) + c_3 t_3) + ...) over the bus's terms in ascending tone order. The terms
// are accumulated up to four per pass over the samples and the last pass also scales; every sample sees
// exactly the sequence of operations of one term at a time (the sum is formed left to right, then scaled),
// so the result does not depend on the grouping.
void HarpBuses::render(const ToneBlock& tones, BusBlock& out, int n) const {
  for (int b = 0; b < kNumBuses; ++b) {
    double* o = out.b[b];
    const int tc = termCount_[b];
    if (tc == 0) {
      for (int i = 0; i < n; ++i) o[i] = 0.0;
      continue;
    }
    const Term* tm = terms_[b];
    for (int j = 0; j < tc; j += 4) {
      const int k = tc - j < 4 ? tc - j : 4;
      const double* x[4];
      double c[4];
      bool unit = true;
      for (int q = 0; q < k; ++q) {
        x[q] = tones.t[tm[j + q].tone];
        c[q] = tm[j + q].count;
        unit = unit && c[q] == 1.0;
      }
      const bool first = j == 0;
      const bool last = j + k == tc;
      switch (k) {
        case 4: busPassK<4>(first, last, unit, o, x, c, n); break;
        case 3: busPassK<3>(first, last, unit, o, x, c, n); break;
        case 2: busPassK<2>(first, last, unit, o, x, c, n); break;
        default: busPassK<1>(first, last, unit, o, x, c, n); break;
      }
    }
  }
}

}  // namespace vtx3::organ
