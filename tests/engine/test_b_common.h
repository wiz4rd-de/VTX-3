// Shared helpers of the Engine B tests (decimator, overdrive, tone control, rotary, output). Everything here
// is test-side: references are computed from the SPEC §7 values and formulas, never from engine code.
#pragma once

#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>

#include "common/dsp.h"

namespace vcx3test::b {

using Cplx = std::complex<double>;
constexpr double kPi = 3.14159265358979323846;

inline Cplx jw(double f) { return Cplx(0.0, 2.0 * kPi * f); }

// Analytic (s-domain) sections of R-E11.
inline Cplx lowPass2(double f, double f0, double q) {
  const double w0 = 2.0 * kPi * f0;
  const Cplx s = jw(f);
  return w0 * w0 / (s * s + s * (w0 / q) + w0 * w0);
}
inline Cplx highPass1(double f, double fc) {
  const Cplx s = jw(f);
  return s / (s + 2.0 * kPi * fc);
}

// Analytic shelves of R-E10 for a gain in dB.
inline Cplx bassShelf(double f, double gainDb) {
  const double k = std::pow(10.0, gainDb / 20.0), wb = 2.0 * kPi * 250.0;
  const Cplx s = jw(f);
  return (s + wb * std::sqrt(k)) / (s + wb / std::sqrt(k));
}
inline Cplx trebleShelf(double f, double gainDb) {
  const double k = std::pow(10.0, gainDb / 20.0), wt = 2.0 * kPi * 3000.0;
  const Cplx s = jw(f);
  return k * (s + wt / std::sqrt(k)) / (s + wt * std::sqrt(k));
}

// One period of deterministic white noise repeated `periods` times (an exact excitation for transfer
// functions measured on the FFT bins of one period).
inline std::vector<double> periodicNoise(double amplitude, std::size_t period, std::size_t periods,
                                         uint32_t seed = 4711u) {
  const std::vector<double> one = whiteNoise(amplitude, period, seed);
  std::vector<double> out;
  out.reserve(period * periods);
  for (std::size_t p = 0; p < periods; ++p) out.insert(out.end(), one.begin(), one.end());
  return out;
}

// Transfer function on the bins of one period: FFT(out[start .. start+n)) / FFT(in[start .. start+n)), bins
// 0..n/2. n must be a power of two; in and out are steady-state periodic with period n.
inline std::vector<Cplx> periodicTransfer(const std::vector<double>& in, const std::vector<double>& out,
                                          std::size_t start, std::size_t n) {
  std::vector<Cplx> x(n), y(n);
  for (std::size_t i = 0; i < n; ++i) {
    x[i] = Cplx(in[start + i], 0.0);
    y[i] = Cplx(out[start + i], 0.0);
  }
  fft(x);
  fft(y);
  std::vector<Cplx> h(n / 2 + 1);
  for (std::size_t k = 0; k <= n / 2; ++k) h[k] = y[k] / x[k];
  return h;
}

// Discrete-time Fourier transform of h at f (rate fs).
inline Cplx dtft(const std::vector<double>& h, double f, double fs) {
  Cplx acc(0.0, 0.0);
  const double w = 2.0 * kPi * f / fs;
  for (std::size_t n = 0; n < h.size(); ++n) acc += h[n] * std::polar(1.0, -w * static_cast<double>(n));
  return acc;
}

inline double dbOf(Cplx v) { return 20.0 * std::log10(std::abs(v)); }

}  // namespace vcx3test::b
