// R-E5 fixed filters, see filters.h and organ/a_design.h.
#include "organ/filters.h"

#include "organ/a_design.h"

namespace vtx3::organ {

void FixedFilterBank::prepare(int voiceRate) {
  voiceRate_ = voiceRate;
  const double fs = static_cast<double>(voiceRate);
  for (int f = 0; f < kNumFootages; ++f) {
    for (int b = 0; b < kBusesPerFootage; ++b) {
      const BusHarp& h = kBusHarp[f][b];
      Coeffs& c = coef_[busIndex(f, b + 1)];
      c = Coeffs{};
      if (h.filter == FilterId::F8) {
        const adesign::FirstOrderLp lp = adesign::filterB(kFilterBRohm, kFilterBCfarad, fs);
        c.filterB = true;
        c.g = lp.g;
        c.gBeta = lp.gBeta;
        c.a = lp.a;
      } else {
        const double r2 = h.r2Star ? kFilterR2StarOhm : kFilterR2Ohm;
        const adesign::CubicDen den =
            adesign::filterADenominator(kFilterParts[static_cast<int>(h.filter)], r2);
        const adesign::ParallelThird p = adesign::impulseInvariant(den, fs);
        c.filterB = false;
        c.q0 = p.q0;
        c.c0 = p.c0;
        c.n0 = p.n0;
        c.n1 = p.n1;
        c.d1 = p.d1;
        c.d2 = p.d2;
      }
    }
  }
  // Groups of up to kLanes filters of one kind, in bus order.
  groupCount_ = 0;
  for (int kind = 0; kind < 2; ++kind) {
    Group* open = nullptr;
    for (int b = 0; b < kNumBuses; ++b) {
      if (coef_[b].filterB != (kind == 1)) continue;
      if (open == nullptr || open->lanes == kLanes) {
        open = &groups_[groupCount_++];
        open->filterB = kind == 1;
        open->lanes = 0;
      }
      open->bus[open->lanes++] = b;
    }
  }
  reset();
}

void FixedFilterBank::reset() {
  for (State& s : state_) s = State{};
}

// One "lane" of the grouped loops: one bus (double) or two buses side by side (simd::f64x2).
template <typename V>
struct LaneIo;
template <>
struct LaneIo<double> {
  static constexpr int kWidth = 1;
  static double load(const double* const* p, int i) { return p[0][i]; }
  static void store(double* const* p, int i, double v) { p[0][i] = v; }
  static double pack(const double* v) { return v[0]; }
  static void unpack(double v, double* out) { out[0] = v; }
  static double splat(double v) { return v; }
};
#if VTX3_VEC2
template <>
struct LaneIo<simd::f64x2> {
  using V = simd::f64x2;
  static constexpr int kWidth = 2;
  static V load(const double* const* p, int i) { return simd::make(p[0][i], p[1][i]); }
  static void store(double* const* p, int i, V v) {
    p[0][i] = v[0];
    p[1][i] = v[1];
  }
  static V pack(const double* v) { return simd::make(v[0], v[1]); }
  static void unpack(V v, double* out) {
    out[0] = v[0];
    out[1] = v[1];
  }
  static V splat(double v) { return simd::splat(v); }
};
#endif

// Filter A on G lanes of V (G or 2 G buses), interleaved per sample. Per filter, exactly:
//   y0 = q0 y0 + c0 x + dn;  yb = n0 x + z1;  z1 = n1 x - d1 yb + z2 + dn;  z2 = dn - d2 yb;  y = y0 + yb
template <int G, typename V>
void FixedFilterBank::processA(const int* bus, const BusBlock& in, BusBlock& out, int n, double dn) {
  using IO = LaneIo<V>;
  constexpr int W = IO::kWidth;
  const double* x[G][W];
  double* y[G][W];
  V q0[G], c0[G], n0[G], n1[G], d1[G], d2[G], y0[G], z1[G], z2[G];
  for (int g = 0; g < G; ++g) {
    double t[9][W];
    for (int w = 0; w < W; ++w) {
      const int b = bus[g * W + w];
      const Coeffs& c = coef_[b];
      x[g][w] = in.b[b];
      y[g][w] = out.b[b];
      t[0][w] = c.q0;
      t[1][w] = c.c0;
      t[2][w] = c.n0;
      t[3][w] = c.n1;
      t[4][w] = c.d1;
      t[5][w] = c.d2;
      t[6][w] = state_[b].y0;
      t[7][w] = state_[b].z1;
      t[8][w] = state_[b].z2;
    }
    q0[g] = IO::pack(t[0]);
    c0[g] = IO::pack(t[1]);
    n0[g] = IO::pack(t[2]);
    n1[g] = IO::pack(t[3]);
    d1[g] = IO::pack(t[4]);
    d2[g] = IO::pack(t[5]);
    y0[g] = IO::pack(t[6]);
    z1[g] = IO::pack(t[7]);
    z2[g] = IO::pack(t[8]);
  }
  const V vdn = IO::splat(dn);
  auto step = [&](int g, V xi) {
    y0[g] = q0[g] * y0[g] + c0[g] * xi + vdn;
    const V yb = n0[g] * xi + z1[g];
    z1[g] = n1[g] * xi - d1[g] * yb + z2[g] + vdn;
    z2[g] = vdn - d2[g] * yb;
    return y0[g] + yb;
  };
  for (int i = 0; i < n; ++i)
    for (int g = 0; g < G; ++g) IO::store(y[g], i, step(g, IO::load(x[g], i)));
  for (int g = 0; g < G; ++g) {
    double t[3][W];
    IO::unpack(y0[g], t[0]);
    IO::unpack(z1[g], t[1]);
    IO::unpack(z2[g], t[2]);
    for (int w = 0; w < W; ++w) {
      State& st = state_[bus[g * W + w]];
      st.y0 = t[0][w];
      st.z1 = t[1][w];
      st.z2 = t[2][w];
    }
  }
}

// Filter B (F8) on G lanes of V. Per filter, exactly: y = g x + z1;  z1 = gBeta x + a y + dn
template <int G, typename V>
void FixedFilterBank::processB(const int* bus, const BusBlock& in, BusBlock& out, int n, double dn) {
  using IO = LaneIo<V>;
  constexpr int W = IO::kWidth;
  const double* x[G][W];
  double* y[G][W];
  V gg[G], gb[G], aa[G], z1[G];
  for (int g = 0; g < G; ++g) {
    double t[4][W];
    for (int w = 0; w < W; ++w) {
      const int b = bus[g * W + w];
      const Coeffs& c = coef_[b];
      x[g][w] = in.b[b];
      y[g][w] = out.b[b];
      t[0][w] = c.g;
      t[1][w] = c.gBeta;
      t[2][w] = c.a;
      t[3][w] = state_[b].z1;
    }
    gg[g] = IO::pack(t[0]);
    gb[g] = IO::pack(t[1]);
    aa[g] = IO::pack(t[2]);
    z1[g] = IO::pack(t[3]);
  }
  const V vdn = IO::splat(dn);
  auto step = [&](int g, V xi) {
    const V yi = gg[g] * xi + z1[g];
    z1[g] = gb[g] * xi + aa[g] * yi + vdn;
    return yi;
  };
  for (int i = 0; i < n; ++i)
    for (int g = 0; g < G; ++g) IO::store(y[g], i, step(g, IO::load(x[g], i)));
  for (int g = 0; g < G; ++g) {
    double t[W];
    IO::unpack(z1[g], t);
    for (int w = 0; w < W; ++w) state_[bus[g * W + w]].z1 = t[w];
  }
}

template <bool B, typename V, int G>
void FixedFilterBank::run(const int* bus, int lanes, const BusBlock& in, BusBlock& out, int n, double dn) {
  if (lanes == G) {
    if (B) processB<G, V>(bus, in, out, n, dn);
    else processA<G, V>(bus, in, out, n, dn);
  } else if constexpr (G > 1) {
    run<B, V, G - 1>(bus, lanes, in, out, n, dn);
  }
}

template <bool B>
void FixedFilterBank::runGroup(const Group& grp, const BusBlock& in, BusBlock& out, int n, double dn) {
#if VTX3_VEC2
  // Pairs of buses in vector lanes, an odd last bus alone.
  const int pairs = grp.lanes / 2;
  if (pairs > 0) run<B, simd::f64x2, kLanes / 2>(grp.bus, pairs, in, out, n, dn);
  if (grp.lanes % 2 != 0) run<B, double, 1>(grp.bus + 2 * pairs, 1, in, out, n, dn);
#else
  run<B, double, kLanes>(grp.bus, grp.lanes, in, out, n, dn);
#endif
}

void FixedFilterBank::process(const BusBlock& in, BusBlock& out, int n, const FrameCtx& ctx) {
  const double dn = ctx.denorm;
  for (int k = 0; k < groupCount_; ++k) {
    const Group& grp = groups_[k];
    if (grp.filterB) runGroup<true>(grp, in, out, n, dn);
    else runGroup<false>(grp, in, out, n, dn);
  }
}

}  // namespace vtx3::organ
