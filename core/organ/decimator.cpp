// R-E1 decimator, see decimator.h.
#include "organ/decimator.h"

#include "organ/dmath.h"

namespace vcx3::organ {

namespace {

// Design target of the Kaiser window (implementation choice, §14): 10 dB beyond the 90 dB of R-E1.
constexpr double kDesignStopbandDb = kDecimStopbandDb + 10.0;

// Modified Bessel function of the first kind, order 0 (power series; converges quickly for x < 20).
double besselI0(double x) {
  const double q = 0.25 * x * x;
  double term = 1.0, sum = 1.0;
  for (int k = 1; k < 200; ++k) {
    term *= q / (static_cast<double>(k) * static_cast<double>(k));
    sum += term;
    if (term < 1e-17 * sum) break;
  }
  return sum;
}

// sin(pi k / 4) exactly (k integer).
double sinQuarterPi(int k) {
  const double r = dmath::sqrt(0.5);
  switch (((k % 8) + 8) % 8) {
    case 0: return 0.0;
    case 1: return r;
    case 2: return 1.0;
    case 3: return r;
    case 4: return 0.0;
    case 5: return -r;
    case 6: return -1.0;
    default: return -r;
  }
}

}  // namespace

void Decimator::prepare(int hostRate) {
  hostRate_ = hostRate;
  const double fs = static_cast<double>(hostRate);
  const double fv = fs * kOversample;
  const double fpass = kDecimPassbandMaxHz < kDecimPassbandRatio * fs ? kDecimPassbandMaxHz : kDecimPassbandRatio * fs;
  const double fstop = fs - fpass;
  const double dw = 2.0 * dmath::kPi * (fstop - fpass) / fv;   // transition width, rad per voice sample
  const double a = kDesignStopbandDb;
  // Kaiser's estimate of the order, rounded up to a multiple of 8 so the group delay is whole host samples.
  const double order = (a - 7.95) / (2.285 * dw);
  int d = static_cast<int>(dmath::ceil(order / 8.0));
  if (d < 1) d = 1;
  latency_ = d;
  n_ = 8 * d + 1;
  const int c = 4 * d;                                         // centre tap
  const double beta = 0.1102 * (a - 8.7);
  const double i0beta = besselI0(beta);

  taps_.assign(static_cast<std::size_t>(n_), 0.0);
  for (int k = 0; k <= c; ++k) {
    // Ideal 4th-band low-pass sin(pi k/4) / (pi k), cutoff at fv / 8 = fs / 2; exactly 0 at k = 4, 8, ...
    const double ideal = (k == 0) ? 0.25 : sinQuarterPi(k) / (dmath::kPi * static_cast<double>(k));
    const double r = static_cast<double>(k) / static_cast<double>(c);
    const double w = besselI0(beta * dmath::sqrt(1.0 - r * r)) / i0beta;
    taps_[static_cast<std::size_t>(c + k)] = ideal * w;
    taps_[static_cast<std::size_t>(c - k)] = ideal * w;
  }
  double sum = 0.0;
  for (double h : taps_) sum += h;
  for (double& h : taps_) h /= sum;                            // unity gain at DC

  hist_.assign(static_cast<std::size_t>(2 * n_), 0.0);
  pos_ = 0;
}

void Decimator::reset() {
  for (double& v : hist_) v = 0.0;
  pos_ = 0;
}

int Decimator::latencySamples() const { return latency_; }

double Decimator::output() const {
  const double* x = hist_.data() + pos_;
  const double* h = taps_.data();
  // Four partial sums in a fixed order (deterministic; the compiler may not reassociate them).
  double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0;
  int i = 0;
  for (; i + 4 <= n_; i += 4) {
    s0 += h[i] * x[i];
    s1 += h[i + 1] * x[i + 1];
    s2 += h[i + 2] * x[i + 2];
    s3 += h[i + 3] * x[i + 3];
  }
  for (; i < n_; ++i) s0 += h[i] * x[i];
  return (s0 + s1) + (s2 + s3);
}

void Decimator::process(const double* voice, double* host, int nHost, const FrameCtx&) {
  for (int i = 0; i < nHost; ++i) {
    const double* v = voice + kOversample * i;
    push(v[0]);
    host[i] = output();   // FIR output at voice sample 4 i
    push(v[1]);
    push(v[2]);
    push(v[3]);
  }
}

}  // namespace vcx3::organ
