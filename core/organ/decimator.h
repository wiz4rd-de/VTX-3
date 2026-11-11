// R-E1 decimator: voice path (4 f_s) -> host rate, flat +-0.1 dB to f_pass = min(20 kHz, 0.4535 f_s),
// >= 90 dB attenuation from f_s - f_pass. latencySamples() = group delay in host samples, rounded (the
// plugin reports it).
//
// Design (§14 latitude): one linear-phase FIR at the voice rate, a Kaiser-windowed quarter-band (4th-band)
// low-pass with its cutoff at f_s / 2 (the midpoint of f_pass and f_s - f_pass), designed in prepare()
// for a 100 dB stop band. Its length N = 8 D + 1 makes the group delay exactly D host samples:
// host sample i is the FIR output at voice sample 4 i. D = 35 at 44.1 kHz, 20 at 48 kHz, 6 at 96 kHz.
#pragma once

#include <vector>

#include "organ/blocks.h"
#include "organ/probe.h"
#include "organ/state_visitor.h"

namespace vcx3::organ {

class Decimator : public StageBase {
public:
  void prepare(int hostRate);       // filter design for f_s (may allocate)
  void reset();                     // zero history
  int latencySamples() const;
  // host[i] for i = 0..nHost-1 from voice[0 .. 4*nHost-1]; nHost = 1..kHostChunk.
  void process(const double* voice, double* host, int nHost, const FrameCtx& ctx);

  int taps() const { return n_; }   // FIR length N
#if VCX3_TEST_BUILD
  // AC-E14.1: the FIR history and taps.
  void forEachState(StateVisitor& v) const {
    v.visitAll("decimator.hist", hist_.data(), static_cast<int>(hist_.size()));
    v.visitAll("decimator.taps", taps_.data(), static_cast<int>(taps_.size()));
  }
#endif

private:
  void push(double x) {
    hist_[pos_] = x;
    hist_[pos_ + n_] = x;
    pos_ = (pos_ + 1 == n_) ? 0 : pos_ + 1;
  }
  double output() const;

  int hostRate_ = 48000;
  int n_ = 1;                       // FIR length N = 8 D + 1
  int latency_ = 0;                 // D
  int pos_ = 0;                     // oldest sample of the window hist_[pos_ .. pos_ + N - 1]
  std::vector<double> taps_;        // h[0 .. N-1], symmetric, sum 1
  std::vector<double> hist_;        // 2 N: every sample is stored twice so the window is contiguous
};

}  // namespace vcx3::organ
