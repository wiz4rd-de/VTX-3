// R-E6 footage summers. Pass-through stub (plain sum of the five buses) with the final interface; filled by
// slice S2 (Engine A).
#include "organ/summers.h"

namespace vcx3::organ {

void FootageSummers::prepare(int voiceRate) { voiceRate_ = voiceRate; }

void FootageSummers::reset() {}

void FootageSummers::process(const BusBlock& filtered, FootageBlock& p, int n, const FrameCtx&) {
  for (int f = 0; f < kNumFootages; ++f) {
    double* o = p.p[f];
    for (int i = 0; i < n; ++i) {
      double s = 0.0;
      for (int b = 0; b < kBusesPerFootage; ++b) s += filtered.b[busIndex(f, b + 1)][i];
      o[i] = s;
    }
  }
}

}  // namespace vcx3::organ
