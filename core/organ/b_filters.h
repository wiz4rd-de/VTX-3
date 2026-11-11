// Engine B building blocks (R-E10, R-E11): first- and second-order IIR sections designed with the bilinear
// transform pre-warped at their characteristic frequency, and the fractional delay line of the BBD model.
// Coefficients are computed with dmath only (R-E14); every recursive update adds the frame's anti-denormal
// offset (ctx.denorm, organ/blocks.h). Everything here is allocation-free after prepare().
#pragma once

#include <cstddef>
#include <initializer_list>
#include <vector>

#include "organ/dmath.h"
#include "organ/state_visitor.h"

namespace vcx3::organ::b {

// Direct form I second-order section: y = b0 x + b1 x1 + b2 x2 - a1 y1 - a2 y2 (+ denorm).
struct Biquad {
  double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
  double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;

  void clear() { x1 = x2 = y1 = y2 = 0.0; }
#if VCX3_TEST_BUILD
  void forEachState(StateVisitor& v, const char* name) const {
    for (double s : {b0, b1, b2, a1, a2, x1, x2, y1, y2}) v.visit(name, s);
  }
#endif
  double process(double x, double denorm) {
    const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2 + denorm;
    x2 = x1;
    x1 = x;
    y2 = y1;
    y1 = y;
    return y;
  }
};

// Direct form I first-order section: y = b0 x + b1 x1 - a1 y1 (+ denorm).
struct FirstOrder {
  double b0 = 1.0, b1 = 0.0, a1 = 0.0;
  double x1 = 0.0, y1 = 0.0;

  void clear() { x1 = y1 = 0.0; }
#if VCX3_TEST_BUILD
  void forEachState(StateVisitor& v, const char* name) const {
    for (double s : {b0, b1, a1, x1, y1}) v.visit(name, s);
  }
#endif
  double process(double x, double denorm) {
    const double y = b0 * x + b1 * x1 - a1 * y1 + denorm;
    x1 = x;
    y1 = y;
    return y;
  }
};

// tan(pi f / rate): the bilinear pre-warping term for a section characterised at f.
inline double prewarp(double f, double rate) { return dmath::tan(dmath::kPi * f / rate); }

// 2-pole low-pass w0^2 / (s^2 + s w0/Q + w0^2), bilinear transform pre-warped at f0.
inline Biquad lowPass2(double f0, double q, double rate) {
  const double t = prewarp(f0, rate);
  const double tt = t * t;
  const double a0 = 1.0 + t / q + tt;
  Biquad s;
  s.b0 = tt / a0;
  s.b1 = 2.0 * tt / a0;
  s.b2 = tt / a0;
  s.a1 = (2.0 * tt - 2.0) / a0;
  s.a2 = (1.0 - t / q + tt) / a0;
  return s;
}

// 1-pole high-pass s / (s + wc), bilinear transform pre-warped at fc.
inline FirstOrder highPass1(double fc, double rate) {
  const double t = prewarp(fc, rate);
  FirstOrder s;
  s.b0 = 1.0 / (1.0 + t);
  s.b1 = -1.0 / (1.0 + t);
  s.a1 = (t - 1.0) / (t + 1.0);
  return s;
}

// Fractional delay line: a power-of-two ring buffer read with 4-point (cubic) Lagrange interpolation.
// write() first, then read(D) returns the input of D samples ago (D >= 1, D <= capacity - 3).
class DelayLine {
public:
  // Allocates for delays up to maxDelaySamples (not real-time).
  void allocate(double maxDelaySamples) {
    std::size_t n = 16;
    while (static_cast<double>(n) < maxDelaySamples + 8.0) n <<= 1;
    buf_.assign(n, 0.0);
    mask_ = n - 1;
    w_ = 0;
  }
  void clear() {
    for (double& v : buf_) v = 0.0;
    w_ = 0;
  }
  void write(double x) {
    w_ = (w_ + 1) & mask_;
    buf_[w_] = x;
  }
  double read(double delaySamples) const {
    const double fl = dmath::floor(delaySamples);
    const double f = delaySamples - fl;
    const std::size_t i = static_cast<std::size_t>(fl);
    // Points at delays i-1, i, i+1, i+2; the value sits between delay i and i+1 at fraction f.
    const double pm = buf_[(w_ - i + 1) & mask_];
    const double p0 = buf_[(w_ - i) & mask_];
    const double p1 = buf_[(w_ - i - 1) & mask_];
    const double p2 = buf_[(w_ - i - 2) & mask_];
    const double fp1 = f + 1.0, fm1 = f - 1.0, fm2 = f - 2.0;
    const double lm = -f * fm1 * fm2 / 6.0;
    const double l0 = fp1 * fm1 * fm2 / 2.0;
    const double l1 = -fp1 * f * fm2 / 2.0;
    const double l2 = fp1 * f * fm1 / 6.0;
    return lm * pm + l0 * p0 + l1 * p1 + l2 * p2;
  }
  std::size_t capacity() const { return buf_.size(); }
#if VCX3_TEST_BUILD
  void forEachState(StateVisitor& v, const char* name) const {
    v.visitAll(name, buf_.data(), static_cast<int>(buf_.size()));
  }
#endif

private:
  std::vector<double> buf_;
  std::size_t mask_ = 0;
  std::size_t w_ = 0;
};

}  // namespace vcx3::organ::b
