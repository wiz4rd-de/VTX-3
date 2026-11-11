// R-E5 fixed filters, see filters.h and organ/a_design.h.
#include "organ/filters.h"

#include "organ/a_design.h"

namespace vcx3::organ {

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
  reset();
}

void FixedFilterBank::reset() {
  for (State& s : state_) s = State{};
}

void FixedFilterBank::process(const BusBlock& in, BusBlock& out, int n, const FrameCtx& ctx) {
  const double dn = ctx.denorm;
  for (int b = 0; b < kNumBuses; ++b) {
    const Coeffs& c = coef_[b];
    State& s = state_[b];
    const double* x = in.b[b];
    double* y = out.b[b];
    if (c.filterB) {
      double z1 = s.z1;
      for (int i = 0; i < n; ++i) {
        const double xi = x[i];
        const double yi = c.g * xi + z1;
        z1 = c.gBeta * xi + c.a * yi + dn;
        y[i] = yi;
      }
      s.z1 = z1;
    } else {
      double y0 = s.y0, z1 = s.z1, z2 = s.z2;
      for (int i = 0; i < n; ++i) {
        const double xi = x[i];
        y0 = c.q0 * y0 + c.c0 * xi + dn;
        const double yb = c.n0 * xi + z1;
        z1 = c.n1 * xi - c.d1 * yb + z2 + dn;
        z2 = dn - c.d2 * yb;
        y[i] = y0 + yb;
      }
      s.y0 = y0;
      s.z1 = z1;
      s.z2 = z2;
    }
  }
}

}  // namespace vcx3::organ
