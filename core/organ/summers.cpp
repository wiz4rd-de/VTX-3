// R-E6 footage summers, see summers.h.
#include "organ/summers.h"

#include "organ/a_design.h"
#include "organ/simd.h"

namespace vcx3::organ {

void FootageSummers::prepare(int voiceRate) {
  voiceRate_ = voiceRate;
  for (int f = 0; f < kNumFootages; ++f) {
    Footage& ft = foot_[f];
    double gsum = 0.0;
    for (int b = 0; b < kBusesPerFootage; ++b) {
      ft.conductance[b] = 1.0 / static_cast<double>(kBusHarp[f][b].rInOhm);
      gsum += ft.conductance[b];
    }
    ft.rf = kSummers[f].rfOhm;
    const adesign::FirstOrderHp hp = adesign::highPass(gsum / kSummers[f].ccFarad, static_cast<double>(voiceRate));
    ft.g = hp.g;
    ft.a = hp.a;
  }
  reset();
}

void FootageSummers::reset() {
  for (double& s : state_) s = 0.0;
}

namespace {

// The coupling high-pass of footages f0 .. f0 + G - 1 (G = 1) or of the pairs f0, f0 + 1, ... (vector
// lanes), interleaved per sample. Per footage, exactly: y = g u + s;  s = a y - g u + dn.
template <int G>
void highPassScalar(const double (&u)[kNumFootages][kVoiceChunk], const int* foot, const double* g, const double* a,
                    double* state, double* const* out, int n, double dn) {
  double s[G], gg[G], aa[G];
  for (int k = 0; k < G; ++k) {
    s[k] = state[foot[k]];
    gg[k] = g[foot[k]];
    aa[k] = a[foot[k]];
  }
  for (int i = 0; i < n; ++i) {
    for (int k = 0; k < G; ++k) {
      const double uk = u[foot[k]][i];
      const double y = gg[k] * uk + s[k];
      s[k] = aa[k] * y - gg[k] * uk + dn;
      out[foot[k]][i] = y;
    }
  }
  for (int k = 0; k < G; ++k) state[foot[k]] = s[k];
}

#if VCX3_VEC2
template <int P>
void highPassPairs(const double (&u)[kNumFootages][kVoiceChunk], const int* foot, const double* g, const double* a,
                   double* state, double* const* out, int n, double dn) {
  using simd::f64x2;
  f64x2 s[P], gg[P], aa[P];
  const double* up[P][2];
  double* op[P][2];
  for (int k = 0; k < P; ++k) {
    const int f0 = foot[2 * k], f1 = foot[2 * k + 1];
    s[k] = simd::make(state[f0], state[f1]);
    gg[k] = simd::make(g[f0], g[f1]);
    aa[k] = simd::make(a[f0], a[f1]);
    up[k][0] = u[f0];
    up[k][1] = u[f1];
    op[k][0] = out[f0];
    op[k][1] = out[f1];
  }
  const f64x2 vdn = simd::splat(dn);
  for (int i = 0; i < n; ++i) {
    for (int k = 0; k < P; ++k) {
      const f64x2 uk = simd::make(up[k][0][i], up[k][1][i]);
      const f64x2 y = gg[k] * uk + s[k];
      s[k] = aa[k] * y - gg[k] * uk + vdn;
      op[k][0][i] = y[0];
      op[k][1][i] = y[1];
    }
  }
  for (int k = 0; k < P; ++k) {
    state[foot[2 * k]] = s[k][0];
    state[foot[2 * k + 1]] = s[k][1];
  }
}
#endif

}  // namespace

// Per footage, exactly: sum = v1 c1 + v2 c2 + v3 c3 + v4 c4 + v5 c5;  u = -R_f sum;  y = g u + s;
// s = a y - g u + dn. The weighted sums u are formed first (a plain loop over the samples), then the nine
// high-pass recursions run interleaved per sample (two footages per vector register where available).
void FootageSummers::process(const BusBlock& filtered, FootageBlock& p, int n, const FrameCtx& ctx) {
  const double dn = ctx.denorm;
  double u[kNumFootages][kVoiceChunk];
  double g[kNumFootages], a[kNumFootages];
  double* out[kNumFootages];
  for (int f = 0; f < kNumFootages; ++f) {
    const Footage& ft = foot_[f];
    const double* v1 = filtered.b[busIndex(f, 1)];
    const double* v2 = filtered.b[busIndex(f, 2)];
    const double* v3 = filtered.b[busIndex(f, 3)];
    const double* v4 = filtered.b[busIndex(f, 4)];
    const double* v5 = filtered.b[busIndex(f, 5)];
    const double c1 = ft.conductance[0], c2 = ft.conductance[1], c3 = ft.conductance[2], c4 = ft.conductance[3],
                 c5 = ft.conductance[4];
    const double nrf = -ft.rf;
    double* uf = u[f];
    for (int i = 0; i < n; ++i) {
      const double sum = v1[i] * c1 + v2[i] * c2 + v3[i] * c3 + v4[i] * c4 + v5[i] * c5;
      uf[i] = nrf * sum;
    }
    g[f] = ft.g;
    a[f] = ft.a;
    out[f] = p.p[f];
  }
  static constexpr int kFoot[kNumFootages] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
#if VCX3_VEC2
  highPassPairs<4>(u, kFoot, g, a, state_, out, n, dn);
  highPassScalar<1>(u, kFoot + 8, g, a, state_, out, n, dn);
#else
  highPassScalar<kNumFootages>(u, kFoot, g, a, state_, out, n, dn);
#endif
}

}  // namespace vcx3::organ
