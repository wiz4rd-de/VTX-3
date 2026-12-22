// R-E11 rotary effect: AC-E11.1 ... AC-E11.6. Signals are injected at the rotary input (host rate) and
// captured at wet_low, wet_high and `out`; rotor rates, phases, BBD delays and r are read from the state
// points. References (rotor phases, the delay formula, the analytic filter cascades) are computed here from
// the R-E11 values.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "engine/test_b_common.h"
#include "vtx3/command.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;
using test::TestAccess;

namespace {

// SPEC R-E11 values.
constexpr double kFastLow = 6.897, kFastHigh = 7.692;
constexpr double kTauLow = 4.84, kTauHigh = 1.0;
constexpr double kFc[2] = {43000.0, 64000.0};
constexpr double kM[2] = {0.13, 0.125};

double triOf(double phi) { return 1.0 - 4.0 * std::fabs(phi - 0.5); }
double phaseAt(double rateHz, double t) { return rateHz * t - std::floor(rateHz * t); }
double delayFormula(int rotor, double depth, double tri) { return 256.0 / (kFc[rotor] * (1.0 + kM[rotor] * depth * tri)); }

// Analytic cascades of R-E11.
b::Cplx lowPre(double f) { return b::lowPass2(f, 4867.0, 0.91); }
b::Cplx lowPost(double f) { return b::lowPass2(f, 658.0, 0.81); }
b::Cplx highPre(double f) { return b::highPass1(f, 800.0) * b::lowPass2(f, 4867.0, 0.91); }
b::Cplx highPost(double f) {
  const b::Cplx l = b::lowPass2(f, 4522.0, 0.88);
  return l * l;
}

// Energy centroid (seconds) of the impulse response of H: integral of group delay x |H|^2 over
// |H|^2, from 0 to fs/2 (the identity  sum t h^2 / sum h^2 = int tau_g |H|^2 / int |H|^2).
template <typename F>
double energyCentroid(F h, double fs) {
  const int steps = 24000;
  const double df = 0.5 * fs / steps, delta = 0.05;
  double num = 0.0, den = 0.0;
  for (int i = 1; i < steps; ++i) {
    const double f = i * df;
    const double tau = -std::arg(h(f + delta) / h(f - delta)) / (2.0 * b::kPi * 2.0 * delta);
    const double p = std::norm(h(f));
    num += tau * p;
    den += p;
  }
  return num / den;
}

double centroidOf(const std::vector<double>& x, std::size_t start, std::size_t len) {
  double num = 0.0, den = 0.0;
  for (std::size_t i = 0; i < len; ++i) {
    const double e = x[start + i] * x[start + i];
    num += static_cast<double>(i) * e;
    den += e;
  }
  return num / den;
}

// Envelope of a carrier: the magnitude of every half-cycle peak of x in [start, end), with parabolic
// interpolation, and its (fractional) sample position. Robust to the slow frequency modulation the moving
// delay causes.
struct EnvelopePoint {
  double t;
  double a;
};
std::vector<EnvelopePoint> peakEnvelope(const std::vector<double>& x, std::size_t start, std::size_t end) {
  std::vector<EnvelopePoint> e;
  for (std::size_t i = start + 1; i + 1 < end; ++i) {
    const double l = std::fabs(x[i - 1]), m = std::fabs(x[i]), r = std::fabs(x[i + 1]);
    if (!(m >= l && m > r)) continue;
    const double a = x[i - 1], b0 = x[i], c = x[i + 1];
    const double p = 0.5 * (a - c) / (a - 2.0 * b0 + c);
    e.push_back({static_cast<double>(i) + p, std::fabs(b0 - 0.25 * (a - c) * p)});
  }
  return e;
}

struct DelayStats {
  double worstErr = 0.0;            // max |measured - formula| (s)
  double minMeasured = 1.0, maxMeasured = 0.0;
  int count = 0;
};

// Impulse train at the rotary input (one impulse every `spacing` samples); the BBD delay of each impulse is
// the energy centroid of its wet response minus the analytic centroid of the path's filters. The formula
// is evaluated at the time the impulse leaves the BBD, with tri from the rotor phase v t (prepare at t = 0)
// and `sign` = +1 for the left, -1 for the right delay line.
DelayStats impulseDelays(TestAccess& ta, Point wet, int channel, int rotor, double rateHz, double depth,
                         double sign, std::size_t first, std::size_t spacing, std::size_t count) {
  const double fs = ta.hostRate();
  const std::vector<double>& y = ta.captured(wet, channel);
  const double preC = rotor == 0 ? energyCentroid(lowPre, fs) : energyCentroid(highPre, fs);
  const double pathC = rotor == 0 ? energyCentroid([](double f) { return lowPre(f) * lowPost(f); }, fs)
                                  : energyCentroid([](double f) { return highPre(f) * highPost(f); }, fs);
  DelayStats st;
  for (std::size_t k = 0; k < count; ++k) {
    const std::size_t at = first + k * spacing;
    if (at + spacing > y.size()) break;
    const double measured = centroidOf(y, at, spacing) / fs - pathC;
    // Exit time t1 with t1 = t_in + pre-filter centroid + d(t1).
    const double tin = static_cast<double>(at) / fs + preC;
    double d = delayFormula(rotor, depth, 0.0);
    for (int it = 0; it < 4; ++it) d = delayFormula(rotor, depth, sign * triOf(phaseAt(rateHz, tin + d)));
    st.worstErr = std::max(st.worstErr, std::fabs(measured - d));
    st.minMeasured = std::min(st.minMeasured, measured);
    st.maxMeasured = std::max(st.maxMeasured, measured);
    ++st.count;
  }
  return st;
}

// Renders an impulse train through the rotary effect with the wet signals captured.
std::unique_ptr<Instrument> impulseTrainRun(std::initializer_list<ParamValue> params, std::size_t len,
                                            std::size_t first, std::size_t spacing) {
  auto inst = makeTestInstrument(48000.0, params);
  TestAccess ta(*inst);
  std::vector<double> x(len, 0.0);
  for (std::size_t i = first; i < len; i += spacing) x[i] = 1.0;
  ta.inject(Point::RotaryIn, 0, x);
  for (Point p : {Point::WetLow, Point::WetHigh}) ta.captureAll(p, len);
  ta.captureAll(Point::BbdDelay, len);
  render(*inst, static_cast<int64_t>(len), 64);
  return inst;
}

// Index of the first sample of `trace` at or after `from` that reaches `level` (moving in direction dir).
std::size_t firstReach(const std::vector<double>& trace, std::size_t from, double level, double dir) {
  for (std::size_t i = from; i < trace.size(); ++i)
    if ((trace[i] - level) * dir >= 0.0) return i;
  return trace.size();
}

bool sameBits(const std::vector<double>& a, const std::vector<double>& b, std::size_t from, std::size_t to) {
  if (a.size() < to || b.size() < to) return false;
  return std::memcmp(a.data() + from, b.data() + from, (to - from) * sizeof(double)) == 0;
}

}  // namespace

TEST_CASE("AC-E11.1 rotor rates: FAST and SLOW targets, 4.84 s and 1.0 s time constants", "[engine][rotary]") {
  const double fs = 48000.0;
  {
    // Settled FAST (v equals its target at prepare): rates and LFO periods 145 ms / 130 ms.
    auto inst = makeTestInstrument(fs, {{Param::RF, 1}});
    TestAccess ta(*inst);
    CHECK(std::fabs(ta.value(Point::RotorRate, 0) / kFastLow - 1.0) <= 0.001);
    CHECK(std::fabs(ta.value(Point::RotorRate, 1) / kFastHigh - 1.0) <= 0.001);
    const std::size_t n = 96000;
    ta.captureAll(Point::RotorPhase, n);
    ta.renderDiscard(static_cast<int64_t>(n), 256);
    const double periods[2] = {0.145, 0.130};
    for (int r = 0; r < 2; ++r) {
      const std::vector<double>& ph = ta.captured(Point::RotorPhase, r);
      std::vector<std::size_t> wraps;
      for (std::size_t i = 1; i < ph.size(); ++i)
        if (ph[i] < ph[i - 1]) wraps.push_back(i);
      REQUIRE(wraps.size() >= 10);
      const double period = static_cast<double>(wraps.back() - wraps.front()) / (wraps.size() - 1) / fs;
      INFO("rotor " << r << " period " << period << " s");
      CHECK(std::fabs(period / periods[r] - 1.0) <= 0.001);
      CHECK(ph.front() == 0.0);   // phases are 0 at prepare()
    }
  }
  {
    // SLOW: the trims (defaults and other values).
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    CHECK(ta.value(Point::RotorRate, 0) == 0.70);
    CHECK(ta.value(Point::RotorRate, 1) == 0.83);
    auto other = makeTestInstrument(fs, {{Param::TrimSlowLow, 123}, {Param::TrimSlowHigh, 45}});
    TestAccess to(*other);
    CHECK(to.value(Point::RotorRate, 0) == 1.23);
    CHECK(to.value(Point::RotorRate, 1) == 0.45);
  }
  {
    // SLOW -> FAST -> SLOW: each rotor covers 63.2 % of the change in its time constant.
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    const std::size_t window = static_cast<std::size_t>(6.0 * fs);
    auto measure = [&](int64_t pos, bool fast) {
      ta.postAt(Command::setParam(Param::RF, fast ? 1 : 0, Source::Test), pos);
      // The boundary is the first frame boundary at or after pos.
      int64_t j = 0;
      while (ta.frameBoundary(j) < pos) ++j;
      const int64_t boundary = ta.frameBoundary(j);
      const int64_t start = ta.hostPosition();
      ta.captureAll(Point::RotorRate, window);
      ta.renderDiscard(static_cast<int64_t>(window), 512);
      const double targets[2] = {fast ? kFastLow : 0.70, fast ? kFastHigh : 0.83};
      const double taus[2] = {kTauLow, kTauHigh};
      for (int r = 0; r < 2; ++r) {
        const std::vector<double>& v = ta.captured(Point::RotorRate, r);
        const std::size_t b = static_cast<std::size_t>(boundary - start);
        const double v0 = v[b - 1];   // the rate just before the frame boundary
        const double level = v0 + (1.0 - std::exp(-1.0)) * (targets[r] - v0);
        const std::size_t at = firstReach(v, b, level, targets[r] > v0 ? 1.0 : -1.0);
        const double t63 = static_cast<double>(at - b + 1) / fs;
        INFO((fast ? "SLOW -> FAST" : "FAST -> SLOW") << " rotor " << r << ": 63.2 % after " << t63 << " s");
        CHECK(std::fabs(t63 / taus[r] - 1.0) <= 0.02);
      }
    };
    measure(4800, true);
    // Settled FAST: 34 s after the switch the low rotor is within 0.1 %, the high rotor has snapped.
    ta.renderDiscard(static_cast<int64_t>(28.0 * fs), 512);
    CHECK(std::fabs(ta.value(Point::RotorRate, 0) / kFastLow - 1.0) <= 0.001);
    CHECK(ta.value(Point::RotorRate, 1) == kFastHigh);
    measure(ta.hostPosition() + 100, false);
  }
}

TEST_CASE("AC-E11.2 BBD delays from an impulse train follow 256 / (f_c (1 + m depth tri))", "[engine][rotary]") {
  const std::size_t first = 480, spacing = 960, len = 2 * 48000;
  const std::size_t count = (len - first) / spacing;
  struct Case {
    int depthTrim;
    double lo[2], hi[2];   // expected delay range per rotor (s)
  };
  const Case cases[] = {
      {100, {5.27e-3, 3.56e-3}, {6.84e-3, 4.57e-3}},
      {0, {5.95e-3, 4.00e-3}, {5.95e-3, 4.00e-3}},
      {200, {delayFormula(0, 2.0, 1.0), delayFormula(1, 2.0, 1.0)},
       {delayFormula(0, 2.0, -1.0), delayFormula(1, 2.0, -1.0)}},
  };
  for (const Case& c : cases) {
    auto inst = impulseTrainRun({{Param::RF, 1}, {Param::TrimDepthLow, c.depthTrim}, {Param::TrimDepthHigh, c.depthTrim}},
                                len, first, spacing);
    TestAccess ta(*inst);
    const double depth = c.depthTrim / 100.0;
    for (int rotor = 0; rotor < 2; ++rotor) {
      const Point wet = rotor == 0 ? Point::WetLow : Point::WetHigh;
      const DelayStats st = impulseDelays(ta, wet, 0, rotor, rotor == 0 ? kFastLow : kFastHigh, depth, 1.0, first,
                                          spacing, count);
      const std::vector<double>& tr = ta.captured(Point::BbdDelay, rotor * 2);
      const double tmin = *std::min_element(tr.begin(), tr.end());
      const double tmax = *std::max_element(tr.begin(), tr.end());
      INFO("depth " << c.depthTrim << " % rotor " << rotor << ": " << st.count << " impulses, worst error "
                    << st.worstErr * 1e3 << " ms, measured " << st.minMeasured * 1e3 << " .. "
                    << st.maxMeasured * 1e3 << " ms, trace " << tmin * 1e3 << " .. " << tmax * 1e3 << " ms");
      CHECK(st.count >= 90);
      CHECK(st.worstErr <= 0.05e-3);
      CHECK(st.minMeasured >= c.lo[rotor] - 0.05e-3);
      CHECK(st.maxMeasured <= c.hi[rotor] + 0.05e-3);
      // The delay sweeps the whole range (to the table's rounding).
      CHECK(std::fabs(tmin - c.lo[rotor]) <= 0.01e-3);
      CHECK(std::fabs(tmax - c.hi[rotor]) <= 0.01e-3);
      if (c.depthTrim == 0) CHECK(tmin == tmax);
    }
  }
}

TEST_CASE("AC-E11.3 wet_low and wet_high match the analytic R-E11 filter cascades", "[engine][rotary]") {
  for (double fs : {48000.0, 44100.0, 96000.0}) {
    auto inst = makeTestInstrument(fs, {{Param::TrimDepthLow, 0}, {Param::TrimDepthHigh, 0}, {Param::TrimAmDepth, 0}});
    TestAccess ta(*inst);
    const std::size_t period = kFftSize;
    const std::size_t periods = static_cast<std::size_t>(std::ceil(fs / period)) + 1;   // >= 1 s pre-roll
    const std::vector<double> x = b::periodicNoise(0.5, period, periods);
    ta.inject(Point::RotaryIn, 0, x);
    for (Point p : {Point::WetLow, Point::WetHigh}) ta.captureAll(p, x.size());
    render(*inst, static_cast<int64_t>(x.size()), 512);
    for (int ch = 0; ch < 2; ++ch) {
      const std::vector<b::Cplx> hl = b::periodicTransfer(x, ta.captured(Point::WetLow, ch), x.size() - period, period);
      const std::vector<b::Cplx> hh = b::periodicTransfer(x, ta.captured(Point::WetHigh, ch), x.size() - period, period);
      double worstLow = 0.0, worstHigh = 0.0;
      for (std::size_t k = 1; k < hl.size(); ++k) {
        const double f = binFrequency(k, fs, period);
        if (f >= 50.0 && f <= 2000.0)
          worstLow = std::max(worstLow, std::fabs(b::dbOf(hl[k]) - b::dbOf(lowPre(f) * lowPost(f))));
        if (f >= 300.0 && f <= 6000.0)
          worstHigh = std::max(worstHigh, std::fabs(b::dbOf(hh[k]) - b::dbOf(highPre(f) * highPost(f))));
      }
      INFO("fs " << fs << " channel " << ch << ": worst low " << worstLow << " dB, worst high " << worstHigh << " dB");
      CHECK(worstLow <= 1.5);
      CHECK(worstHigh <= 1.5);
    }
  }
}

TEST_CASE("AC-E11.4 wet_high envelope: AM at 7.692 Hz between 1.0 and 0.65; none at AM 0", "[engine][rotary]") {
  const double fs = 48000.0;
  for (int am : {35, 0}) {
    auto inst = makeTestInstrument(fs, {{Param::RF, 1}, {Param::TrimAmDepth, am}});
    TestAccess ta(*inst);
    const std::size_t preroll = static_cast<std::size_t>(fs), len = preroll + kFftSize;
    ta.inject(Point::RotaryIn, 0, sine(1.0, 2000.0, fs, len));
    ta.capture(Point::WetHigh, 0, len);
    render(*inst, static_cast<int64_t>(len), 512);
    const std::vector<EnvelopePoint> env = peakEnvelope(ta.captured(Point::WetHigh, 0), preroll, len);
    double mx = 0.0, mn = 1e9, sum = 0.0;
    for (const EnvelopePoint& p : env) {
      mx = std::max(mx, p.a);
      mn = std::min(mn, p.a);
      sum += p.a;
    }
    INFO("AM " << am << " %: envelope " << mn / mx << " .. 1.0 of its maximum");
    if (am == 35) {
      CHECK(std::fabs(mn / mx - 0.65) <= 0.01);
      // Modulation frequency from the rising crossings of the envelope through its mean.
      const double m = sum / static_cast<double>(env.size());
      std::vector<double> ups;
      for (std::size_t i = 1; i < env.size(); ++i)
        if (env[i - 1].a < m && env[i].a >= m)
          ups.push_back(env[i - 1].t + (m - env[i - 1].a) / (env[i].a - env[i - 1].a) * (env[i].t - env[i - 1].t));
      REQUIRE(ups.size() >= 5);
      const double fmod = static_cast<double>(ups.size() - 1) * fs / (ups.back() - ups.front());
      INFO("modulation " << fmod << " Hz");
      CHECK(std::fabs(fmod / kFastHigh - 1.0) <= 0.01);
    } else {
      CHECK(1.0 - mn / mx <= 0.01);
    }
  }
}

TEST_CASE("AC-E11.5 ROTARY ON: off = input bit for bit, on = 0.5 in + 0.7 wet_low + 0.7 wet_high, 1 ms", "[engine][rotary]") {
  const double fs = 48000.0;
  const std::size_t len = 9600;
  const int64_t pos = 1000;
  for (int stereo : {0, 1}) {
    for (int to : {0, 1}) {
      auto inst = makeTestInstrument(fs, {{Param::RO, 1 - to}, {Param::TrimDepthLow, 0}, {Param::TrimDepthHigh, 0},
                                          {Param::RotaryOutput, stereo}});
      TestAccess ta(*inst);
      int64_t j = 0;
      while (ta.frameBoundary(j) < pos) ++j;
      const std::size_t b = static_cast<std::size_t>(ta.frameBoundary(j));
      ta.postAt(Command::setParam(Param::RO, to, Source::Test), pos);
      ta.inject(Point::RotaryIn, 0, sine(1.0, 200.0, fs, len));
      for (Point p : {Point::RotaryIn, Point::RotaryMix}) ta.capture(p, 0, len);
      for (Point p : {Point::RotaryOut, Point::WetLow, Point::WetHigh}) ta.captureAll(p, len);
      render(*inst, static_cast<int64_t>(len), 64);
      const std::vector<double>& in = ta.captured(Point::RotaryIn, 0);
      const std::vector<double>& r = ta.captured(Point::RotaryMix, 0);
      INFO((stereo ? "Stereo" : "Mono") << ", RO -> " << to);
      // 1 ms time constant: r covers 63.2 % of the change after 48 samples (+-5 %).
      CHECK(r[b - 1] == static_cast<double>(1 - to));
      const double level = to == 1 ? 1.0 - std::exp(-1.0) : std::exp(-1.0);
      const std::size_t at = firstReach(r, b, level, to == 1 ? 1.0 : -1.0);
      const double tau = static_cast<double>(at - b + 1) / fs;
      INFO("63.2 % after " << tau * 1e3 << " ms");
      CHECK(std::fabs(tau / 1e-3 - 1.0) <= 0.05);
      const std::size_t settled = b + static_cast<std::size_t>(0.020 * fs);
      CHECK(r[settled] == static_cast<double>(to));
      for (int c = 0; c < 2; ++c) {
        const std::vector<double>& out = ta.captured(Point::RotaryOut, c);
        if (to == 0) {
          CHECK(sameBits(out, in, settled, len));
        } else {
          std::vector<double> mix(len);
          const std::vector<double>& wl = ta.captured(Point::WetLow, stereo ? c : 0);
          const std::vector<double>& wh = ta.captured(Point::WetHigh, stereo ? c : 0);
          for (std::size_t i = 0; i < len; ++i) mix[i] = 0.5 * in[i] + 0.7 * wl[i] + 0.7 * wh[i];
          const double a = amplitudeAt(out, fs, 200.0, settled, len - settled);
          const double e = amplitudeAt(mix, fs, 200.0, settled, len - settled);
          INFO("channel " << c << ": out " << a << ", 0.5 in + 0.7 wet_low + 0.7 wet_high " << e);
          CHECK(std::fabs(db(a / e)) <= 0.1);
        }
      }
    }
  }
}

TEST_CASE("AC-E11.6 Mono: L = R; Stereo: L = the Mono render, R uses -tri in delays and AM", "[engine][rotary]") {
  const double fs = 48000.0;
  const std::size_t len = 48000;
  auto run = [&](int stereo) {
    auto inst = makeTestInstrument(fs, {{Param::RF, 1}, {Param::RO, 1}, {Param::RotaryOutput, stereo}});
    TestAccess ta(*inst);
    ta.inject(Point::RotaryIn, 0, whiteNoise(0.5, len));
    ta.captureAll(Point::RotaryOut, len);
    ta.captureAll(Point::BbdDelay, len);
    Stereo s = render(*inst, static_cast<int64_t>(len), 64);
    return std::make_pair(std::move(s), std::move(inst));
  };
  auto mono = run(0);
  auto stereo = run(1);
  const Stereo& m = mono.first;
  const Stereo& s = stereo.first;
  CHECK(std::memcmp(m.L.data(), m.R.data(), len * sizeof(float)) == 0);
  CHECK(std::memcmp(s.L.data(), m.L.data(), len * sizeof(float)) == 0);
  CHECK(std::memcmp(s.L.data(), s.R.data(), len * sizeof(float)) != 0);
  TestAccess tm(*mono.second), ts(*stereo.second);
  CHECK(sameBits(tm.captured(Point::RotaryOut, 0), tm.captured(Point::RotaryOut, 1), 0, len));
  CHECK(sameBits(ts.captured(Point::RotaryOut, 0), tm.captured(Point::RotaryOut, 0), 0, len));

  // The right delay lines follow -tri: d_R = 256 / (f_c (1 - m tri)), tri from the rotor phase v t.
  for (int rotor = 0; rotor < 2; ++rotor) {
    const double v = rotor == 0 ? kFastLow : kFastHigh;
    const std::vector<double>& dl = ts.captured(Point::BbdDelay, rotor * 2);
    const std::vector<double>& dr = ts.captured(Point::BbdDelay, rotor * 2 + 1);
    double worst = 0.0;
    for (std::size_t i = 0; i < len; i += 7) {
      const double tri = triOf(phaseAt(v, static_cast<double>(i) / fs));
      worst = std::max(worst, std::fabs(dr[i] - delayFormula(rotor, 1.0, -tri)));
      worst = std::max(worst, std::fabs(dl[i] - delayFormula(rotor, 1.0, tri)));
    }
    INFO("rotor " << rotor << " worst delay trace error " << worst << " s");
    CHECK(worst <= 1e-9);
  }

  // Measured right-channel delays from an impulse train follow the -tri formula.
  {
    const std::size_t first = 480, spacing = 960, n = 2 * 48000;
    auto inst = impulseTrainRun({{Param::RF, 1}, {Param::RotaryOutput, 1}}, n, first, spacing);
    TestAccess ta(*inst);
    for (int rotor = 0; rotor < 2; ++rotor) {
      const DelayStats st = impulseDelays(ta, rotor == 0 ? Point::WetLow : Point::WetHigh, 1, rotor,
                                          rotor == 0 ? kFastLow : kFastHigh, 1.0, -1.0, first, spacing,
                                          (n - first) / spacing);
      INFO("right channel rotor " << rotor << ": worst error " << st.worstErr * 1e3 << " ms");
      CHECK(st.worstErr <= 0.05e-3);
    }
  }

  // The right AM is 1 - A (1 + tri) / 2, the left 1 - A (1 - tri) / 2 (2 kHz sine, envelope of wet_high).
  {
    auto inst = makeTestInstrument(fs, {{Param::RF, 1}, {Param::RotaryOutput, 1}});
    TestAccess ta(*inst);
    const std::size_t preroll = static_cast<std::size_t>(fs), n = preroll + kFftSize;
    ta.inject(Point::RotaryIn, 0, sine(1.0, 2000.0, fs, n));
    ta.captureAll(Point::WetHigh, n);
    render(*inst, static_cast<int64_t>(n), 512);
    for (int c = 0; c < 2; ++c) {
      const std::vector<EnvelopePoint> env = peakEnvelope(ta.captured(Point::WetHigh, c), preroll, n);
      double mx = 0.0;
      for (const EnvelopePoint& p : env) mx = std::max(mx, p.a);
      double worst = 0.0;
      for (const EnvelopePoint& p : env) {
        const double tri = (c == 0 ? 1.0 : -1.0) * triOf(phaseAt(kFastHigh, p.t / fs));
        worst = std::max(worst, std::fabs(p.a / mx - (1.0 - 0.35 * (1.0 - tri) / 2.0)));
      }
      INFO("channel " << c << ": worst AM deviation " << worst);
      CHECK(worst <= 0.01);
    }
  }

  // Mono -> Stereo while sounding takes effect at the next frame boundary; delay lines are not cleared.
  {
    auto inst = makeTestInstrument(fs, {{Param::RF, 1}, {Param::RO, 1}});
    TestAccess ta(*inst);
    const int64_t pos = 20000;
    int64_t j = 0;
    while (ta.frameBoundary(j) < pos) ++j;
    const std::size_t b = static_cast<std::size_t>(ta.frameBoundary(j));
    ta.postAt(Command::setParam(Param::RotaryOutput, 1, Source::Test), pos);
    ta.inject(Point::RotaryIn, 0, whiteNoise(0.5, len));
    const Stereo sw = render(*inst, static_cast<int64_t>(len), 64);
    CHECK(std::memcmp(sw.R.data(), sw.L.data(), b * sizeof(float)) == 0);
    CHECK(std::memcmp(sw.R.data() + b, s.R.data() + b, (len - b) * sizeof(float)) == 0);
    CHECK(std::memcmp(sw.L.data(), s.L.data(), len * sizeof(float)) == 0);
  }
}
