// R-E6 footage summers, see summers.h.
#include "organ/summers.h"

#include "organ/a_design.h"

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

void FootageSummers::process(const BusBlock& filtered, FootageBlock& p, int n, const FrameCtx& ctx) {
  const double dn = ctx.denorm;
  for (int f = 0; f < kNumFootages; ++f) {
    const Footage& ft = foot_[f];
    const double* v1 = filtered.b[busIndex(f, 1)];
    const double* v2 = filtered.b[busIndex(f, 2)];
    const double* v3 = filtered.b[busIndex(f, 3)];
    const double* v4 = filtered.b[busIndex(f, 4)];
    const double* v5 = filtered.b[busIndex(f, 5)];
    double* out = p.p[f];
    double s = state_[f];
    for (int i = 0; i < n; ++i) {
      const double sum = v1[i] * ft.conductance[0] + v2[i] * ft.conductance[1] + v3[i] * ft.conductance[2] +
                         v4[i] * ft.conductance[3] + v5[i] * ft.conductance[4];
      const double u = -ft.rf * sum;
      const double y = ft.g * u + s;
      s = ft.a * y - ft.g * u + dn;
      out[i] = y;
    }
    state_[f] = s;
  }
}

}  // namespace vcx3::organ
