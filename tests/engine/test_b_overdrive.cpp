// R-E10 overdrive: AC-E10.1 (static transfer curve against an independent Newton solution written here,
// small-signal gain, clip) and AC-E10.2 (aliases after decimation). Signals are injected at the overdrive
// input (MixerX) and captured at the overdrive output / the decimator output.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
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

// The R-E10 soft rail (v1.4), written out here: linear to 3.5 V, then y = m - (m - 3.5)^2 / 4 up to
// |v| = 5.5 V, then 4.5 V.
double rail(double v) {
  const double m = std::fabs(v);
  const double y = m <= 3.5 ? m : (m >= 5.5 ? 4.5 : m - (m - 3.5) * (m - 3.5) / 4.0);
  return std::copysign(y, v);
}

// SPEC R-E10 component values.
constexpr double kRi = 500e3, kRf = 1e6, kPot = 1e6, kIs = 2.52e-9, kN = 1.752, kVT = 25.85e-3, kClip = 4.5;

double potOf(int od) { return kPot * (1.0 - od / 127.0); }

// Independent solution of the R-E10 equations (the pot divides Y to ground, R_p from Y to the wiper,
// alpha = 1 - R_p / 1 MOhm)
//   X / R_i = -(Y / R_f + i_d),  alpha Y = i_d alpha R_p + v_d,  i_d = 2 I_s sinh(v_d / (n V_T))
// in the unknown v_d, with Y(v_d) = -R_f (X / R_i + i_d): h(v_d) = v_d + alpha R_p i_d - alpha Y(v_d) = 0
// (h is increasing). Safeguarded Newton: Newton steps on v_d, falling back to bisection whenever a step
// leaves the bracket.
double referenceY(double x, double rp) {
  const double alpha = 1.0 - rp / kPot;
  auto id = [](double vd) { return 2.0 * kIs * std::sinh(vd / (kN * kVT)); };
  auto yOf = [&](double vd) { return -kRf * (x / kRi + id(vd)); };
  auto h = [&](double vd) { return vd + alpha * rp * id(vd) - alpha * yOf(vd); };
  auto dh = [&](double vd) {
    const double did = 2.0 * kIs * std::cosh(vd / (kN * kVT)) / (kN * kVT);
    return 1.0 + alpha * (rp + kRf) * did;
  };
  double lo = -2.0, hi = 2.0;   // |v_d| < 2 V for every |X| <= 1e3 V
  double vd = 0.0;
  for (int it = 0; it < 500; ++it) {
    const double fv = h(vd);
    if (fv == 0.0) break;
    if (fv > 0.0) hi = vd; else lo = vd;
    double next = vd - fv / dh(vd);
    if (!(next > lo && next < hi)) next = 0.5 * (lo + hi);
    if (std::fabs(next - vd) <= 1e-16 * (1.0 + std::fabs(vd))) {
      vd = next;
      break;
    }
    vd = next;
  }
  return rail(yOf(vd));
}

// -(R_f || ((alpha R_p + r_d) / alpha)) / R_i: the diode branch draws alpha Y / (alpha R_p + r_d) from Y.
double smallSignalGain(double rp) {
  const double alpha = 1.0 - rp / kPot;
  const double rd = kN * kVT / (2.0 * kIs);
  const double par = 1.0 / (1.0 / kRf + alpha / (alpha * rp + rd));
  return -par / kRi;
}

}  // namespace

TEST_CASE("AC-E10.1 overdrive static transfer curve, small-signal gain and clip", "[engine][overdrive]") {
  const double fs = 48000.0;
  const double spec[3] = {-2.000, -1.897, -1.800};
  const int ods[3] = {0, 64, 127};
  for (int o = 0; o < 3; ++o) {
    const int od = ods[o];
    const double rp = potOf(od);
    auto inst = makeTestInstrument(fs, {{Param::OD, od}});
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    // 20 amplitudes from 1 mV to 5 V (log spaced), each a 1 kHz sine of 2 periods.
    const std::size_t seg = static_cast<std::size_t>(2.0 * fv / 1000.0);
    std::vector<double> x;
    std::vector<double> amps;
    for (int a = 0; a < 20; ++a) {
      const double amp = 1e-3 * std::pow(5.0 / 1e-3, a / 19.0);
      amps.push_back(amp);
      const std::vector<double> s = sine(amp, 1000.0, fv, seg);
      x.insert(x.end(), s.begin(), s.end());
    }
    ta.inject(Point::MixerX, 0, x);
    ta.capture(Point::MixerX, 0, x.size());
    ta.capture(Point::OverdriveOut, 0, x.size());
    render(*inst, static_cast<int64_t>(x.size() / 4), 64);
    const std::vector<double>& in = ta.captured(Point::MixerX, 0);
    const std::vector<double>& y = ta.captured(Point::OverdriveOut, 0);
    REQUIRE(y.size() == x.size());

    double worstRel = 0.0, peakOut = 0.0;
    int failures = 0;
    for (std::size_t i = 0; i < y.size(); ++i) {
      const double ref = referenceY(in[i], rp);
      const double err = std::fabs(y[i] - ref);
      if (!(err <= 0.01 * std::fabs(ref) || err <= 1e-3)) ++failures;
      if (std::fabs(ref) > 1e-3) worstRel = std::max(worstRel, err / std::fabs(ref));
      peakOut = std::max(peakOut, std::fabs(y[i]));
    }
    INFO("OD " << od << " worst relative error " << worstRel << ", peak output " << peakOut << " V");
    CHECK(failures == 0);
    CHECK(peakOut <= kClip);

    // Small-signal gain at 1 mV (the first segment): least-squares gain y = g x.
    double sxy = 0.0, sxx = 0.0;
    for (std::size_t i = 0; i < seg; ++i) {
      sxy += in[i] * y[i];
      sxx += in[i] * in[i];
    }
    const double g = sxy / sxx;
    const double expect = smallSignalGain(rp);
    INFO("OD " << od << " gain " << g << ", expected " << expect);
    CHECK(std::fabs(g / expect - 1.0) <= 0.01);
    CHECK(std::fabs(expect - spec[o]) <= 0.0005);   // the R-E10 reference numbers
    CHECK(g < -1.79);
  }
}

TEST_CASE("R-E10 OD 0 is linear: Y = -2 X exactly below the rail's knee", "[engine][overdrive]") {
  auto inst = makeTestInstrument(48000.0, {{Param::OD, 0}});
  TestAccess ta(*inst);
  const double fv = ta.voiceRate();
  // 1 kHz sine, amplitudes from 1 mV up to 1.75 V (|Y| = 3.5 V, where the soft rail's knee starts).
  std::vector<double> x;
  for (double amp : {1e-3, 0.05, 0.5, 1.0, 1.75}) {
    const std::vector<double> s = sine(amp, 1000.0, fv, static_cast<std::size_t>(fv / 500.0));
    x.insert(x.end(), s.begin(), s.end());
  }
  ta.inject(Point::MixerX, 0, x);
  ta.capture(Point::MixerX, 0, x.size());
  ta.capture(Point::OverdriveOut, 0, x.size());
  render(*inst, static_cast<int64_t>(x.size() / 4), 64);
  const std::vector<double>& in = ta.captured(Point::MixerX, 0);
  const std::vector<double>& y = ta.captured(Point::OverdriveOut, 0);
  REQUIRE(y.size() == x.size());
  int mismatches = 0;
  for (std::size_t i = 0; i < y.size(); ++i)
    if (y[i] != -2.0 * in[i]) ++mismatches;
  CHECK(mismatches == 0);
}

TEST_CASE("AC-E10.1 the hard clip holds for large inputs at every OD", "[engine][overdrive]") {
  for (int od : {0, 32, 64, 127}) {
    auto inst = makeTestInstrument(48000.0, {{Param::OD, od}});
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    const std::vector<double> x = sine(40.0, 500.0, fv, static_cast<std::size_t>(fv * 0.01));
    ta.inject(Point::MixerX, 0, x);
    ta.capture(Point::OverdriveOut, 0, x.size());
    render(*inst, static_cast<int64_t>(x.size() / 4), 64);
    const std::vector<double>& y = ta.captured(Point::OverdriveOut, 0);
    INFO("OD " << od);
    CHECK(peak(y) <= kClip);
    for (std::size_t i = 0; i < y.size(); i += 97) CHECK(std::fabs(y[i] - referenceY(x[i], potOf(od))) <= 1e-3);
  }
}

TEST_CASE("AC-E10.2 overdrive OD 127, 1 kHz at 0.5 V: aliases after decimation <= -60 dB", "[engine][overdrive]") {
  // 48 kHz is the test-registration rate; at 44.1 kHz the aliases of the 1 kHz harmonics do not fall onto
  // harmonics, so they are visible in the spectrum.
  for (double fs : {48000.0, 44100.0}) {
    auto inst = makeTestInstrument(fs, {{Param::OD, 127}});
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    const std::size_t preroll = static_cast<std::size_t>(fs);
    const std::size_t hostLen = preroll + kFftSize;
    ta.inject(Point::MixerX, 0, sine(0.5, 1000.0, fv, 4 * hostLen));
    ta.capture(Point::RotaryIn, 0, hostLen);
    render(*inst, static_cast<int64_t>(hostLen), 512);
    const std::vector<double>& y = ta.captured(Point::RotaryIn, 0);
    const std::vector<double> mag = amplitudeSpectrum(y, preroll, kFftSize, Window::BlackmanHarris4);
    const double fund = amplitudeAt(y, fs, 1000.0, preroll, kFftSize);
    const double fpass = std::min(20000.0, 0.4535 * fs);
    double worst = 0.0, worstF = 0.0;
    for (std::size_t k = 1; k < mag.size(); ++k) {
      const double f = binFrequency(k, fs, kFftSize);
      if (f > fpass) break;
      const double nearest = std::round(f / 1000.0) * 1000.0;
      if (std::fabs(f - nearest) <= 6.0 * fs / kFftSize) continue;   // a harmonic (or DC) and its window lobe
      if (mag[k] > worst) {
        worst = mag[k];
        worstF = f;
      }
    }
    const double rel = db(worst / fund);
    INFO("fs " << fs << " fundamental " << fund << " V, worst non-harmonic " << rel << " dB at " << worstF << " Hz");
    CHECK(fund > 0.2);
    CHECK(rel <= -60.0);
  }
}
