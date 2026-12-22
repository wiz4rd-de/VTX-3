// R-E5 fixed filters and R-E6 footage summers: AC-E5.1, AC-E5.2, AC-E6.1. References are the analytic
// network responses of test_a_reference (SPEC §7 values, computed in the test).
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "test_a_reference.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using atest::kN;
using test::Point;
using test::TestAccess;

namespace {

// Max of the analytic magnitude of a filter over DC .. 16 kHz (the "maximum" of AC-E5.1); filter A peaks
// below its corner, so a fine log grid finds it.
double analyticMax(int footage, int bus) {
  double m = std::abs(atest::filterResponse(footage, bus, 0.0));
  for (int i = 0; i <= 4000; ++i) {
    const double f = 1.0 * std::pow(16000.0, i / 4000.0);
    m = std::max(m, std::abs(atest::filterResponse(footage, bus, f)));
  }
  return m;
}

}  // namespace

TEST_CASE("AC-E5.1 fixed filters match the analytic R-E5 network within 0.5 dB from 20 Hz to 16 kHz at 44.1, 48 and 96 kHz",
          "[engine][filters]") {
  // Periodic white noise (period 2^16 voice samples) is injected at all 45 upper buses at once (each bus has its
  // own filter); after >= 1 s the filter outputs are periodic, so FFT(out) / FFT(in) over one period is the
  // discrete filter's response at every bin.
  const std::vector<double> noise = whiteNoise(1.0, kN, 0xACE51u);
  std::vector<std::complex<double>> xf(noise.begin(), noise.end());
  fft(xf);
  double worstAll = 0.0;
  for (double fs : {44100.0, 48000.0, 96000.0}) {
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    const int pre = static_cast<int>(std::ceil(fv / static_cast<double>(kN)));   // >= 1 s
    for (int period = 0; period <= pre; ++period) {
      if (period == pre)
        for (int b = 0; b < 45; ++b) ta.capture(Point::FilterOut, b, kN);
      for (int b = 0; b < 45; ++b) ta.inject(Point::Bus, b, noise);
      render(*inst, static_cast<int64_t>(kN / 4), 512);
    }
    const std::size_t kLo = static_cast<std::size_t>(std::ceil(20.0 * kN / fv));
    const std::size_t kHi = static_cast<std::size_t>(std::floor(16000.0 * kN / fv));
    for (int f = 0; f < 9; ++f) {
      for (int b = 0; b < 5; ++b) {
        const std::vector<double>& y = ta.captured(Point::FilterOut, f * 5 + b);
        REQUIRE(y.size() == kN);
        std::vector<std::complex<double>> yf(y.begin(), y.end());
        fft(yf);
        const double floorMag = analyticMax(f, b) * 1e-3;   // 60 dB below the maximum
        double worst = 0.0, worstHz = 0.0;
        int evaluated = 0;
        for (std::size_t k = kLo; k <= kHi; ++k) {
          const double hz = static_cast<double>(k) * fv / static_cast<double>(kN);
          const double ref = std::abs(atest::filterResponse(f, b, hz));
          if (ref < floorMag) continue;
          const double err = db(std::abs(yf[k] / xf[k]) / ref);
          ++evaluated;
          if (std::fabs(err) > std::fabs(worst)) {
            worst = err;
            worstHz = hz;
          }
        }
        INFO("fs " << fs << " footage " << f << " bus " << (b + 1) << " worst " << worst << " dB at " << worstHz
                   << " Hz over " << evaluated << " bins");
        CHECK(evaluated >= 50);
        CHECK(std::fabs(worst) <= 0.5);
        worstAll = std::max(worstAll, std::fabs(worst));
      }
    }
  }
  INFO("worst deviation over all filters and rates: " << worstAll << " dB (limit 0.5 dB)");
  CHECK(worstAll <= 0.5);
}

TEST_CASE("AC-E5.2 8' keys 13..24: fundamental and third harmonic at the (P) output equal square x filter x summer +-0.3 dB",
          "[engine][filters]") {
  const int footage = 2;   // 8'
  double worst = 0.0;
  for (int key = 13; key <= 24; ++key) {
    auto inst = makeTestInstrument(48000.0, {{Param::U3, 8}});
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    noteOn(*inst, noteOfKey(key), 0);
    render(*inst, 48000, 512);                                   // 1 s pre-roll
    ta.capture(Point::POut, footage, kN);
    render(*inst, static_cast<int64_t>(kN / 4), 512);
    const std::vector<double>& p = ta.captured(Point::POut, footage);
    REQUIRE(p.size() == kN);
    const int tone = atest::harpTone(footage, key);
    const int bus = atest::harpBus(footage, key);
    const double f0 = atest::toneHz(tone);
    for (int h : {1, 3}) {
      const double hz = h * f0;
      const double square = atest::kBusVolts * 4.0 / (atest::kPi * h);
      const double expected = square * std::abs(atest::filterResponse(footage, bus, hz)) *
                              std::abs(atest::summerResponse(footage, bus, hz));
      const double measured = std::abs(atest::windowedDft(p, fv, hz, 0, kN));
      const double err = db(measured / expected);
      INFO("key " << key << " tone " << tone << " bus " << (bus + 1) << " harmonic " << h << " at " << hz
                  << " Hz: measured " << measured << " V, analytic " << expected << " V, " << err << " dB");
      CHECK(std::fabs(err) <= 0.3);
      worst = std::max(worst, std::fabs(err));
    }
  }
  INFO("worst deviation " << worst << " dB (limit 0.3 dB)");
  CHECK(worst <= 0.3);
}

TEST_CASE("AC-E6.1 footage summers: gain R_f/R_in inverted at 10 kHz, first-order high-pass at the R-E6 corner",
          "[engine][summers]") {
  const double fs = 48000.0;
  const std::size_t pre = 192000;   // 1 s at the voice rate
  // Renders one sine per footage injected at the fixed-filter output of `bus` (0..4) of every footage at
  // once (the footages are independent), and returns the complex gain (P) / input per footage.
  auto measure = [&](int bus, const double (&hz)[9]) {
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    for (int f = 0; f < 9; ++f) ta.inject(Point::FilterOut, f * 5 + bus, sine(1.0, hz[f], fv, pre + kN));
    render(*inst, static_cast<int64_t>(pre / 4), 512);
    for (int f = 0; f < 9; ++f) ta.capture(Point::POut, f, kN);
    render(*inst, static_cast<int64_t>(kN / 4), 512);
    std::vector<std::complex<double>> gains(9);
    for (int f = 0; f < 9; ++f) {
      const std::vector<double>& p = ta.captured(Point::POut, f);
      REQUIRE(p.size() == kN);
      // The injected sine is sin(2 pi f n / fv) from the injection start; at the capture start it has
      // advanced by `pre` samples. Reference phasor of the input over the capture window:
      const std::vector<double> in = sine(1.0, hz[f], fv, pre + kN);
      gains[f] = atest::windowedDft(p, fv, hz[f], 0, kN) / atest::windowedDft(in, fv, hz[f], pre, kN);
    }
    return gains;
  };

  SECTION("gain R_f / R_in +-0.1 dB at 10 kHz, inverted") {
    const double tenK[9] = {1e4, 1e4, 1e4, 1e4, 1e4, 1e4, 1e4, 1e4, 1e4};
    for (int bus = 0; bus < 5; ++bus) {
      const std::vector<std::complex<double>> g = measure(bus, tenK);
      for (int f = 0; f < 9; ++f) {
        const double expectedDb = db(atest::kSummerRef[f].rf / atest::kBusRef[f][bus].rIn);
        const double phaseDeg = std::arg(g[f]) * 180.0 / atest::kPi;
        INFO("footage " << f << " bus " << (bus + 1) << ": " << db(std::abs(g[f])) << " dB, expected "
                        << expectedDb << " dB, phase " << phaseDeg << " deg");
        CHECK(std::fabs(db(std::abs(g[f])) - expectedDb) <= 0.1);
        CHECK(std::fabs(std::fabs(phaseDeg) - 180.0) <= 5.0);   // inverted (the high-pass adds < 2.2 deg)
      }
    }
  }

  SECTION("first-order high-pass, -3 dB at the R-E6 corner +-3 %") {
    // Measured |H| / (R_f / R_in) at f gives the corner of a first-order high-pass: f0 = f sqrt(1/|H|^2 - 1).
    // Evaluated at half, one and two times the tabulated corner: all three must give the corner +-3 %, which
    // also checks the first-order shape.
    for (double ratio : {0.5, 1.0, 2.0}) {
      double hz[9];
      for (int f = 0; f < 9; ++f) hz[f] = ratio * atest::kSummerRef[f].cornerHz;
      const int bus = 0;
      const std::vector<std::complex<double>> g = measure(bus, hz);
      for (int f = 0; f < 9; ++f) {
        const double h = std::abs(g[f]) / (atest::kSummerRef[f].rf / atest::kBusRef[f][bus].rIn);
        const double f0 = hz[f] * std::sqrt(1.0 / (h * h) - 1.0);
        INFO("footage " << f << " at " << hz[f] << " Hz: |H| " << db(h) << " dB, corner " << f0 << " Hz, table "
                        << atest::kSummerRef[f].cornerHz << " Hz");
        CHECK(std::fabs(f0 / atest::kSummerRef[f].cornerHz - 1.0) <= 0.03);
        if (ratio == 1.0) CHECK(std::fabs(db(h) + 3.0103) <= 0.15);
      }
    }
  }
}
