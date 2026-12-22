// R-E1 decimator: passband / stop band at every tested host rate, latency, AC-E1.1. The response is
// measured through the instrument: impulses injected at the tone-control input (the tone control at 64 is
// exactly unity) and captured at the rotary input (the decimator output).
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "engine/test_b_common.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;
using test::TestAccess;

namespace {

struct DecimatorResponse {
  std::vector<double> h;   // impulse response at the voice rate, h[j]: voice sample j after the impulse
  int latency = 0;         // latencySamples()
  double fs = 0.0;
};

// Recovers the full voice-rate impulse response from four impulses at the four voice phases of a host
// sample: an impulse at voice sample m appears at host sample i as h[4 i - m].
DecimatorResponse measureDecimator(double fs) {
  auto inst = makeTestInstrument(fs);
  TestAccess ta(*inst);
  constexpr int kStart = 64, kSpacing = 256, kHostTaps = 200;
  const int hostLen = kStart + 4 * kSpacing + 64;
  std::vector<double> x(static_cast<std::size_t>(4 * hostLen), 0.0);
  for (int p = 0; p < 4; ++p) x[static_cast<std::size_t>(4 * (kStart + p * kSpacing) + p)] = 1.0;
  ta.inject(Point::OverdriveOut, 0, x);
  ta.capture(Point::RotaryIn, 0, static_cast<std::size_t>(hostLen));
  render(*inst, hostLen, 64);
  const std::vector<double>& y = ta.captured(Point::RotaryIn, 0);
  DecimatorResponse r;
  r.fs = fs;
  r.latency = inst->latencySamples();
  r.h.assign(static_cast<std::size_t>(4 * kHostTaps), 0.0);
  for (int j = 0; j < 4 * kHostTaps; ++j) {
    const int p = (4 - j % 4) % 4;
    const int q = (j + p) / 4;
    r.h[static_cast<std::size_t>(j)] = y[static_cast<std::size_t>(kStart + p * kSpacing + q)];
  }
  return r;
}

double passbandEdge(double fs) { return std::min(20000.0, 0.4535 * fs); }

struct BandResult {
  double passDevDb = 0.0;      // max |dB| deviation from 0 dB over 0 .. f_pass
  double stopDb = 0.0;         // max level in dB from f_s / 2 to the voice-rate Nyquist frequency
};

BandResult bands(const DecimatorResponse& r, std::size_t fftSize) {
  const double fv = 4.0 * r.fs;
  const double fp = passbandEdge(r.fs), fst = 0.5 * r.fs;
  std::vector<b::Cplx> a(fftSize, b::Cplx(0.0, 0.0));
  for (std::size_t j = 0; j < r.h.size(); ++j) a[j] = b::Cplx(r.h[j], 0.0);
  fft(a);
  BandResult out;
  out.stopDb = -400.0;
  for (std::size_t k = 0; k <= fftSize / 2; ++k) {
    const double f = binFrequency(k, fv, fftSize);
    const double d = b::dbOf(a[k]);
    if (f <= fp) out.passDevDb = std::max(out.passDevDb, std::fabs(d));
    if (f >= fst) out.stopDb = std::max(out.stopDb, d);
  }
  // The band edges themselves.
  out.passDevDb = std::max(out.passDevDb, std::fabs(b::dbOf(b::dtft(r.h, fp, fv))));
  out.stopDb = std::max(out.stopDb, b::dbOf(b::dtft(r.h, fst, fv)));
  return out;
}

// Peak position (voice samples) of the impulse response.
std::size_t peakIndex(const std::vector<double>& h) {
  std::size_t best = 0;
  for (std::size_t j = 1; j < h.size(); ++j)
    if (std::fabs(h[j]) > std::fabs(h[best])) best = j;
  return best;
}

}  // namespace

TEST_CASE("R-E1 decimator: flat +-0.1 dB to f_pass, >= 90 dB from f_s / 2, at 44.1 to 192 kHz",
          "[engine][decimator]") {
  for (double fs : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
    const DecimatorResponse r = measureDecimator(fs);
    const BandResult br = bands(r, kFftSize);
    INFO("fs " << fs << " passband deviation " << br.passDevDb << " dB, stop band " << br.stopDb << " dB");
    CHECK(br.passDevDb <= 0.1);
    CHECK(br.stopDb <= -90.0);
    // Linear phase: a symmetric response centred on the reported latency (in voice samples).
    const std::size_t c = static_cast<std::size_t>(4 * r.latency);
    CHECK(peakIndex(r.h) == c);
    double asym = 0.0;
    for (std::size_t j = 0; j <= c; ++j) asym = std::max(asym, std::fabs(r.h[c + j] - r.h[c - j]));
    CHECK(asym <= 1e-15);
  }
}

TEST_CASE("R-E1 decimator meets its bands at every supported rate (sweep 44.1 to 192 kHz)", "[engine][decimator]") {
  for (int fs = 44100; fs <= 192000; fs += 3700) {
    const DecimatorResponse r = measureDecimator(static_cast<double>(fs));
    const BandResult br = bands(r, std::size_t(1) << 14);
    INFO("fs " << fs << " passband deviation " << br.passDevDb << " dB, stop band " << br.stopDb << " dB");
    CHECK(br.passDevDb <= 0.1);
    CHECK(br.stopDb <= -90.0);
  }
}

TEST_CASE("R-E1 latency is the decimator's group delay in host samples", "[engine][decimator]") {
  for (double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
    const DecimatorResponse r = measureDecimator(fs);
    // Group delay from the phase slope at low frequencies (voice samples) / 4 = host samples.
    const double fv = 4.0 * fs, f1 = 100.0, f2 = 200.0;
    const double dphi = std::arg(b::dtft(r.h, f2, fv) / b::dtft(r.h, f1, fv));
    const double groupDelayHost = -dphi / (2.0 * b::kPi * (f2 - f1) / fv) / 4.0;
    INFO("fs " << fs << " group delay " << groupDelayHost << " host samples, latency " << r.latency);
    CHECK(r.latency == static_cast<int>(std::lround(groupDelayHost)));
    CHECK(r.latency > 0);
  }
}

TEST_CASE("AC-E1.1 an impulse at the tone-control input peaks latencySamples() later; L = R", "[engine][decimator]") {
  for (double fs : {44100.0, 48000.0, 96000.0}) {
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    const int latency = inst->latencySamples();
    constexpr int kAt = 300;   // host sample of the impulse
    const int len = 1024;
    std::vector<double> x(static_cast<std::size_t>(4 * len), 0.0);
    x[static_cast<std::size_t>(4 * kAt)] = 1.0;
    ta.inject(Point::OverdriveOut, 0, x);
    const Stereo out = render(*inst, len, 64);
    std::size_t peak = 0;
    for (std::size_t i = 1; i < out.L.size(); ++i)
      if (std::fabs(out.L[i]) > std::fabs(out.L[peak])) peak = i;
    INFO("fs " << fs << " latency " << latency << " peak at " << peak);
    CHECK(std::fabs(out.L[peak]) > 0.02f);   // the impulse, not silence: 0.25 x the centre tap (0.18 to 0.24)
    CHECK(std::llabs(static_cast<long long>(peak) - (kAt + latency)) <= 1);
    CHECK(std::memcmp(out.L.data(), out.R.data(), out.L.size() * sizeof(float)) == 0);
  }
}
