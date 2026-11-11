// Shared smoothing utilities of R-E1 (one implementation for every stage):
//   LinearRamp  knob and drawbar gains: 5 ms linear ramp ending exactly on the target
//   OnePole     selector gates, ROTARY ON mix r, rotor rates: 1-pole response with snapping within 1e-6
// and the R-E14 anti-denormal offset (organ/blocks.h: denormFor(), FrameCtx::denorm).
#pragma once

#include <cstdint>

#include "organ/constants.h"
#include "organ/dmath.h"
#include "organ/state_visitor.h"

namespace vcx3::organ {

// Ramp length of R-E1 at `rate` samples per second: round(0.005 x rate).
inline int rampSamples(double rate) { return static_cast<int>(dmath::lround(kRampSeconds * rate)); }

// Linear ramp (R-E1). After setTarget(t, N), the k-th following call of next() (k = 1..N) returns
// start + (t - start) * k / N, and the N-th returns t exactly; with N <= 0 the value jumps to t.
// A new target during a ramp starts a new ramp from the current value.
class LinearRamp {
public:
  void reset(double v) {
    start_ = target_ = cur_ = v;
    k_ = n_ = 0;
    delta_ = inv_ = 0.0;
  }
  void setTarget(double t, int rampLength) {
    if (rampLength <= 0) {
      reset(t);
      return;
    }
    start_ = cur_;
    target_ = t;
    delta_ = target_ - start_;
    n_ = rampLength;
    k_ = 0;
    inv_ = 1.0 / static_cast<double>(n_);
  }
  // Sets a new target only if it differs from the current target.
  void retarget(double t, int rampLength) {
    if (t != target_) setTarget(t, rampLength);
  }
  double next() {
    if (k_ < n_) {
      ++k_;
      cur_ = (k_ == n_) ? target_ : start_ + delta_ * (static_cast<double>(k_) * inv_);
      if (k_ == n_) n_ = k_ = 0;
    }
    return cur_;
  }
  double value() const { return cur_; }
  double target() const { return target_; }
  bool ramping() const { return k_ < n_; }
#if VCX3_TEST_BUILD
  void forEachState(StateVisitor& v, const char* name) const {
    v.visit(name, start_);
    v.visit(name, target_);
    v.visit(name, cur_);
    v.visit(name, delta_);
    v.visit(name, inv_);
  }
#endif

private:
  double start_ = 0.0, target_ = 0.0, cur_ = 0.0, delta_ = 0.0, inv_ = 0.0;
  int k_ = 0, n_ = 0;
};

// 1-pole smoother y' = (target - y) / tau, discretised exactly (impulse invariance):
// y += a (target - y) + denorm with a = 1 - exp(-1 / (tau rate)); snaps to the target once
// |y - target| < kSnapEpsilon (R-E1).
class OnePole {
public:
  void setTimeConstant(double tauSeconds, double rate) { a_ = -dmath::expm1(-1.0 / (tauSeconds * rate)); }
  void reset(double v) { y_ = target_ = v; }
  void setTarget(double t) { target_ = t; }
  double next(double denorm) {
    if (y_ != target_) {
      y_ += a_ * (target_ - y_) + denorm;
      const double d = y_ - target_;
      if (d < kSnapEpsilon && d > -kSnapEpsilon) y_ = target_;
    }
    return y_;
  }
  double value() const { return y_; }
  double target() const { return target_; }
  double coefficient() const { return a_; }
  bool settled() const { return y_ == target_; }
#if VCX3_TEST_BUILD
  void forEachState(StateVisitor& v, const char* name) const {
    v.visit(name, a_);
    v.visit(name, y_);
    v.visit(name, target_);
  }
#endif

private:
  double a_ = 1.0, y_ = 0.0, target_ = 0.0;
};

}  // namespace vcx3::organ
