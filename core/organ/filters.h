// R-E5 fixed filters: one per bus, 45 per manual (filter A: exact third-order network; filter B: F8 one
// pole). Filter A is the impulse-invariant discretisation of the network's transfer function (parallel
// form: one real pole + one second-order section); filter B has its pole matched and one zero placed for
// the analog magnitude at Nyquist (organ/a_design.h, DECISIONS.md).
//
// Processing: the filters are run in groups of kLanes independent filters of the same kind, interleaved
// sample by sample so their recursions overlap in the CPU, two buses per vector register where the compiler
// has vector extensions (organ/simd.h). Every filter computes exactly the same operations in the same order
// as on its own, so the result is bit-identical to filtering one bus after the other.
#pragma once

#include <initializer_list>

#include "organ/blocks.h"
#include "organ/probe.h"
#include "organ/simd.h"
#include "organ/state_visitor.h"

namespace vtx3::organ {

class FixedFilterBank : public StageBase {
public:
  void prepare(int voiceRate);      // coefficients of the 45 filters at the voice-path rate
  void reset();                     // zero state (prepare(), Single -> Dual for the lower manual)
  // out.b[i] = filter_i(in.b[i]) for the 45 buses, n = 1..kVoiceChunk.
  void process(const BusBlock& in, BusBlock& out, int n, const FrameCtx& ctx);

#if VTX3_TEST_BUILD
  // AC-E14.1: every recursive state value and coefficient.
  void forEachState(StateVisitor& v) const {
    for (int b = 0; b < kNumBuses; ++b) {
      const Coeffs& c = coef_[b];
      for (double x : {c.q0, c.c0, c.n0, c.n1, c.d1, c.d2, c.g, c.gBeta, c.a}) v.visit("filter.coef", x);
      v.visit("filter.y0", state_[b].y0);
      v.visit("filter.z1", state_[b].z1);
      v.visit("filter.z2", state_[b].z2);
    }
  }
#endif

private:
  static constexpr int kLanes = 8;
  struct Coeffs {
    bool filterB;                   // F8: first order; otherwise filter A
    // filter A: y0 = q0 y0 + c0 x; yb = n0 x + z1; z1 = n1 x - d1 yb + z2; z2 = -d2 yb; out = y0 + yb
    double q0, c0, n0, n1, d1, d2;
    // filter B: y = g x + s; s = gBeta x + a y
    double g, gBeta, a;
  };
  struct State {
    double y0, z1, z2;              // filter B uses z1 only
  };
  // A group of up to kLanes filters of one kind, processed together.
  struct Group {
    bool filterB;
    int lanes;
    int bus[kLanes];
  };

  template <int G, typename V>
  void processA(const int* bus, const BusBlock& in, BusBlock& out, int n, double dn);
  template <int G, typename V>
  void processB(const int* bus, const BusBlock& in, BusBlock& out, int n, double dn);
  // processA/processB with G = lanes (1..G).
  template <bool B, typename V, int G>
  void run(const int* bus, int lanes, const BusBlock& in, BusBlock& out, int n, double dn);
  template <bool B>
  void runGroup(const Group& grp, const BusBlock& in, BusBlock& out, int n, double dn);

  int voiceRate_ = 192000;
  Coeffs coef_[kNumBuses] = {};
  State state_[kNumBuses] = {};
  Group groups_[kNumBuses] = {};
  int groupCount_ = 0;
};

}  // namespace vtx3::organ
