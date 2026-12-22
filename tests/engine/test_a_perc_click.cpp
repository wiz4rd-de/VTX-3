// R-E8 percussion, R-E9 key click and their R-E1 ramps: AC-E1.4 (KC and U3), AC-E8.1, AC-E8.2, AC-E8.3,
// AC-E8.4, AC-E9.1 (gate/burst length and spectrum; the output-node level with the calibrated CLICK_AMP_V is its
// own test case, tagged [calibration]), AC-E9.2, AC-E9.3.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "test_a_reference.h"
#include "vtx3/command.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using atest::kN;
using test::Point;
using test::TestAccess;

namespace {

// R-E8 tau for PD (computed here from the §7 parts and law).
double tauOf(int pd) {
  const double x = pd / 127.0;
  const double a = (std::pow(10.0, 2.0 * x) - 1.0) / 99.0;
  return 22e-6 * (4.7e3 + 500e3 * a);
}

// Index (fractional, linear interpolation) where a decreasing trace first reaches `level`; sample k of the
// trace is at time k / fv. -1 if never.
double fallTime(const std::vector<double>& v, double level) {
  for (std::size_t k = 1; k < v.size(); ++k)
    if (v[k] <= level) return static_cast<double>(k - 1) + (v[k - 1] - level) / (v[k - 1] - v[k]);
  return -1.0;
}

}  // namespace

TEST_CASE("AC-E1.4 KC 0 -> 127 and U3 0 -> 8 at one frame boundary reach their targets linearly in 5 ms +-1 sample",
          "[engine][ramps]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  render(*inst, 1000, 64);
  atest::alignToFrame(*inst);
  const int64_t b = ta.hostPosition();
  ta.postAt(Command::setParam(Param::KC, 127, Source::Test), b);
  ta.postAt(Command::setParam(Param::U3, 8, Source::Test), b);
  ta.capture(Point::ClickGain, 0, 4000);
  ta.capture(Point::DrawbarGain, 2, 4000);
  render(*inst, 1000, 64);
  const int n = static_cast<int>(std::lround(0.005 * ta.voiceRate()));   // 5 ms at the voice rate
  REQUIRE(n == 960);
  for (Point p : {Point::ClickGain, Point::DrawbarGain}) {
    const std::vector<double>& g = ta.captured(p, p == Point::ClickGain ? 0 : 2);
    REQUIRE(g.size() == 4000);
    // Sample k after the boundary carries the gain after k + 1 ramp steps.
    std::size_t reach = 0;
    while (reach < g.size() && g[reach] != 1.0) ++reach;
    const int samples = static_cast<int>(reach) + 1;
    double maxDev = 0.0;
    for (std::size_t k = 0; k < reach; ++k)
      maxDev = std::max(maxDev, std::fabs(g[k] - static_cast<double>(k + 1) / n));
    bool stays = true;
    for (std::size_t k = reach; k < g.size(); ++k) stays = stays && g[k] == 1.0;
    INFO((p == Point::ClickGain ? "KC/127" : "g(U3)") << " reaches 1 after " << samples << " voice samples (5 ms = " << n
                                                       << "), max deviation from linear " << maxDev);
    CHECK(std::abs(samples - n) <= 1);
    CHECK(maxDev <= 1e-12);
    CHECK(stays);
    CHECK(g[0] > 0.0);   // the ramp starts at the frame boundary
  }
  CHECK(ta.value(Point::ClickGain) == 1.0);
  CHECK(ta.value(Point::DrawbarGain, 2) == 1.0);
}

TEST_CASE("AC-E8.1 percussion envelope: e = 1 at the trigger frame, 1/e after 0.103 s, 1.12 s, 11.1 s (PD 0, 64, 127)",
          "[engine][percussion]") {
  struct Case {
    int pd;
    double tau;   // SPEC R-E8
  };
  for (const Case& c : {Case{0, 0.103}, Case{64, 1.12}, Case{127, 11.1}}) {
    auto inst = makeTestInstrument(48000.0, {{Param::P4, 1}, {Param::PD, c.pd}});
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    render(*inst, 2400, 512);
    atest::alignToFrame(*inst);
    const int64_t j = ta.framesApplied();
    const std::size_t cap = static_cast<std::size_t>(1.05 * c.tau * fv) + 4096;
    ta.capture(Point::PercEnvelope, 0, cap);
    noteOn(*inst, noteOfKey(25), 0);
    render(*inst, static_cast<int64_t>(cap / 4), 4096);
    const std::vector<double>& e = ta.captured(Point::PercEnvelope, 0);
    REQUIRE(e.size() == cap);
    CHECK(ta.lastAnyKeyTriggerFrame() == j);
    CHECK(e[0] == 1.0);
    const double t = fallTime(e, std::exp(-1.0)) / fv;
    INFO("PD " << c.pd << ": time to 1/e " << t << " s, spec " << c.tau << " s, R-E8 formula " << tauOf(c.pd) << " s");
    CHECK(std::fabs(t / c.tau - 1.0) <= 0.02);
  }
}

TEST_CASE("AC-E8.2 4' percussion plus drawbar 4' is 6.0 x drawbar 4' alone in the first 5 ms (PV 127)",
          "[engine][percussion]") {
  double level[2] = {0.0, 0.0};
  for (int p4 : {1, 0}) {
    auto inst = makeTestInstrument(48000.0, {{Param::U4, 8}, {Param::P4, p4}, {Param::PV, 127}});
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    const std::size_t len = static_cast<std::size_t>(std::lround(0.005 * fv));
    ta.capture(Point::MixerX, 0, len);
    noteOn(*inst, noteOfKey(25), 0);
    render(*inst, 480, 64);
    const std::vector<double>& x = ta.captured(Point::MixerX, 0);
    REQUIRE(x.size() == len);
    level[p4] = amplitudeAt(x, fv, atest::toneHz(atest::harpTone(3, 25)), 0, len);
  }
  const double ratio = level[1] / level[0];
  INFO("4' fundamental in the first 5 ms: with P4 " << level[1] << " V, without " << level[0] << " V, ratio " << ratio);
  CHECK(level[0] > 1e-3);
  CHECK(std::fabs(ratio / 6.0 - 1.0) <= 0.02);
}

TEST_CASE("AC-E8.3 legato keys share one decaying percussion; release re-arms; drawbar sound unchanged by percussion",
          "[engine][percussion]") {
  SECTION("single trigger, decayed level, re-trigger after release") {
    auto inst = makeTestInstrument(48000.0, {{Param::P4, 1}, {Param::P3, 1}});
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    const std::size_t cap = 4 * 48000;
    ta.capture(Point::PercEnvelope, 0, cap);
    ta.capture(Point::Perc, 0, cap);
    ta.capture(Point::POut, 3, cap);
    ta.capture(Point::POut, 4, cap);
    noteOn(*inst, noteOfKey(25), 0);
    render(*inst, 14400, 64);   // 300 ms
    atest::alignToFrame(*inst);
    const std::size_t at29 = static_cast<std::size_t>(4 * ta.hostPosition());
    const double eBefore = ta.value(Point::PercEnvelope);
    noteOn(*inst, noteOfKey(29), 0);
    render(*inst, 9600, 64);    // 200 ms with both keys
    CHECK(ta.keyLatched(0, 29));
    CHECK(ta.anyKeyTriggers() == 1);   // no re-trigger
    const std::vector<double>& e = ta.captured(Point::PercEnvelope, 0);
    REQUIRE(e.size() > at29 + 4 * 9600 - 1);
    const double expected = std::exp(-static_cast<double>(at29) / (tauOf(64) * fv));
    INFO("envelope when key 29 latches: " << e[at29] << " (decayed from 1 after " << at29 / fv << " s: " << expected << ")");
    CHECK(e[at29] == eBefore);
    CHECK(e[at29] < 1.0);
    CHECK(std::fabs(e[at29] / expected - 1.0) <= 0.01);
    // The percussion term follows every held key at the decayed level: PERC = -0.33 x 5 x 1 x e x (P4' + P2 2/3').
    const std::vector<double>& perc = ta.captured(Point::Perc, 0);
    const std::vector<double>& p4 = ta.captured(Point::POut, 3);
    const std::vector<double>& p3 = ta.captured(Point::POut, 4);
    double maxErr = 0.0, maxPerc = 0.0;
    for (std::size_t i = at29; i < at29 + 4 * 9600; ++i) {
      maxErr = std::max(maxErr, std::fabs(perc[i] - (-0.33 * 5.0 * e[i] * (p4[i] + p3[i]))));
      maxPerc = std::max(maxPerc, std::fabs(perc[i]));
    }
    CHECK(maxPerc > 0.01);
    CHECK(maxErr <= 1e-12);
    // Release both keys, then key 25 again: a new trigger with e = 1.
    noteOff(*inst, noteOfKey(25), 0);
    noteOff(*inst, noteOfKey(29), 0);
    render(*inst, 960, 64);
    CHECK_FALSE(ta.keyLatched(0, 25));
    atest::alignToFrame(*inst);
    const int64_t j = ta.framesApplied();
    const std::size_t again = static_cast<std::size_t>(4 * ta.hostPosition());
    noteOn(*inst, noteOfKey(25), 0);
    render(*inst, 960, 64);
    CHECK(ta.anyKeyTriggers() == 2);
    CHECK(ta.lastAnyKeyTriggerFrame() == j);
    REQUIRE(e.size() > again);
    CHECK(e[again] == 1.0);
  }
  SECTION("difference of renders with and without percussion is the PERC term only") {
    std::vector<double> x[2], m[2], perc;
    for (int on : {1, 0}) {
      auto inst = makeTestInstrument(48000.0, {{Param::U1, 8}, {Param::U2, 8}, {Param::U3, 8}, {Param::U4, 8},
                                               {Param::U5, 8}, {Param::U6, 8}, {Param::U7, 8}, {Param::U8, 8},
                                               {Param::U9, 8}, {Param::P4, on}, {Param::P3, on}});
      TestAccess ta(*inst);
      const std::size_t cap = 4 * 24000;
      ta.capture(Point::MixerX, 0, cap);
      ta.capture(Point::ManualOut, 0, cap);
      ta.capture(Point::Perc, 0, cap);
      noteOn(*inst, noteOfKey(25), 0);
      render(*inst, 14400, 64);
      noteOn(*inst, noteOfKey(29), 0);
      render(*inst, 9600, 64);
      x[on] = ta.captured(Point::MixerX, 0);
      m[on] = ta.captured(Point::ManualOut, 0);
      if (on) perc = ta.captured(Point::Perc, 0);
    }
    REQUIRE(m[1].size() == m[0].size());
    CHECK(std::memcmp(m[1].data(), m[0].data(), m[0].size() * sizeof(double)) == 0);   // no drawbar is muted
    double maxErr = 0.0;
    for (std::size_t i = 0; i < x[0].size(); ++i) maxErr = std::max(maxErr, std::fabs((x[1][i] - x[0][i]) - perc[i]));
    INFO("max |(X_on - X_off) - PERC| = " << maxErr << ", peak PERC " << peak(perc));
    CHECK(peak(perc) > 0.01);
    CHECK(maxErr <= 1e-12);
  }
}

TEST_CASE("AC-E8.4 Dual: a lower key alone fires no percussion trigger and no percussion sound", "[engine][percussion]") {
  auto inst = makeTestInstrument(48000.0, {{Param::Mode, 1}, {Param::P4, 1}, {Param::P3, 1}, {Param::U4, 8},
                                           {Param::L4, 8}});
  TestAccess ta(*inst);
  const std::size_t cap = 4 * 9600;
  ta.capture(Point::Perc, 0, cap);
  ta.capture(Point::PercEnvelope, 0, cap);
  ta.capture(Point::ManualOut, 1, cap);
  noteOn(*inst, noteOfKey(25), 0, 2);   // lower receive channel 2
  render(*inst, 9600, 64);
  CHECK(ta.keyLatched(1, 25));
  CHECK_FALSE(ta.keyLatched(0, 25));
  CHECK(ta.anyKeyTriggers() == 0);
  CHECK(ta.keyDownTriggers() == 1);
  CHECK(peak(ta.captured(Point::ManualOut, 1)) > 0.01);   // the lower key sounds on the lower manual
  INFO("peak PERC " << peak(ta.captured(Point::Perc, 0)) << ", peak e " << peak(ta.captured(Point::PercEnvelope, 0)));
  CHECK(peak(ta.captured(Point::Perc, 0)) <= 1e-15);
  CHECK(peak(ta.captured(Point::PercEnvelope, 0)) <= 1e-12);
}

TEST_CASE("AC-E9.1 click gate and burst at X last round(0.004 x 4 fs) voice samples; averaged spectrum flat +-3 dB 500 Hz-15 kHz",
          "[engine][click]") {
  SECTION("gate and burst length at 44.1, 48 and 96 kHz") {
    for (double fs : {44100.0, 48000.0, 96000.0}) {
      auto inst = makeTestInstrument(fs, {{Param::KC, 127}});
      TestAccess ta(*inst);
      const int g = static_cast<int>(std::lround(0.004 * 4.0 * fs));
      const int64_t period = static_cast<int64_t>(fs / 10.0);   // one key-down per 100 ms
      const std::size_t cap = static_cast<std::size_t>(4 * 5 * period);
      ta.capture(Point::ClickGate, 0, cap);
      ta.capture(Point::MixerX, 0, cap);
      std::vector<int64_t> starts;
      for (int i = 0; i < 5; ++i) {
        noteOn(*inst, noteOfKey(25 + i), 0);
        const int64_t before = ta.keyDownTriggers();
        render(*inst, period / 2, 64);
        REQUIRE(ta.keyDownTriggers() == before + 1);
        starts.push_back(4 * ta.frameBoundary(ta.lastKeyDownTriggerFrame()));
        noteOff(*inst, noteOfKey(25 + i), 0);
        render(*inst, period - period / 2, 64);
      }
      const std::vector<double>& gate = ta.captured(Point::ClickGate, 0);
      const std::vector<double>& x = ta.captured(Point::MixerX, 0);
      REQUIRE(gate.size() == cap);
      CHECK(atest::risingEdges(gate) == 5);
      for (std::size_t i = 0; i < starts.size(); ++i) {
        const std::size_t s = static_cast<std::size_t>(starts[i]);
        const std::size_t end = i + 1 < starts.size() ? static_cast<std::size_t>(starts[i + 1]) : cap;
        std::size_t open = 0, first = SIZE_MAX, last = 0;
        bool gateContiguous = true;
        for (std::size_t k = s; k < end; ++k) {
          if (gate[k] > 0.5) {
            ++open;
            gateContiguous = gateContiguous && k - s < static_cast<std::size_t>(g);
          }
          if (x[k] != 0.0) {
            first = std::min(first, k);
            last = k;
          }
        }
        INFO("fs " << fs << " burst " << i << ": gate " << open << " samples, X nonzero over " << (last - first + 1)
                   << " samples from " << first << " (boundary " << s << "), expected " << g);
        CHECK(open == static_cast<std::size_t>(g));
        CHECK(gateContiguous);
        CHECK(first == s);
        CHECK(last - first + 1 == static_cast<std::size_t>(g));
      }
    }
  }
  SECTION("averaged spectrum at X flat +-3 dB from 500 Hz to 15 kHz") {
    auto inst = makeTestInstrument(48000.0, {{Param::KC, 127}});
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    const int segments = 8;
    const int64_t preroll = 48000;                       // 1 s
    const int64_t total = preroll + segments * static_cast<int64_t>(kN / 4);
    ta.capture(Point::MixerX, 0, static_cast<std::size_t>(4 * total));
    for (int64_t t = 0, i = 0; t < total; t += 4800, ++i) {   // one key-down per 100 ms
      const int key = 25 + static_cast<int>(i % 12);
      const int64_t down = std::min<int64_t>(2400, total - t);
      noteOn(*inst, noteOfKey(key), 0);
      render(*inst, down, 512);
      noteOff(*inst, noteOfKey(key), 0);
      render(*inst, std::min<int64_t>(2400, total - t - down), 512);
    }
    const std::vector<double>& x = ta.captured(Point::MixerX, 0);
    REQUIRE(x.size() >= static_cast<std::size_t>(4 * total));
    const std::vector<double> w = window(Window::Hann, kN);
    std::vector<double> power(kN / 2 + 1, 0.0);
    for (int s = 0; s < segments; ++s) {
      const std::size_t start = static_cast<std::size_t>(4 * preroll) + static_cast<std::size_t>(s) * kN;
      std::vector<std::complex<double>> a(kN);
      for (std::size_t i = 0; i < kN; ++i) a[i] = x[start + i] * w[i];
      fft(a);
      for (std::size_t k = 0; k <= kN / 2; ++k) power[k] += std::norm(a[k]) / segments;
    }
    // Third-octave bands from 500 Hz to 15 kHz (band power = mean over its bins).
    std::vector<double> bandDb;
    for (double fc = 500.0; fc <= 15000.0 * 1.0001; fc *= std::pow(2.0, 1.0 / 3.0)) {
      const double lo = fc * std::pow(2.0, -1.0 / 6.0), hi = std::min(fc * std::pow(2.0, 1.0 / 6.0), 15000.0);
      double sum = 0.0;
      int count = 0;
      for (std::size_t k = static_cast<std::size_t>(std::ceil(lo * kN / fv)); k * fv / kN < hi; ++k) {
        sum += power[k];
        ++count;
      }
      REQUIRE(count > 0);
      bandDb.push_back(10.0 * std::log10(sum / count));
    }
    double meanDb = 0.0;
    for (double b : bandDb) meanDb += b / static_cast<double>(bandDb.size());
    double lo = 1e9, hi = -1e9;
    for (double b : bandDb) {
      lo = std::min(lo, b - meanDb);
      hi = std::max(hi, b - meanDb);
    }
    INFO(bandDb.size() << " third-octave bands, deviation from their mean " << lo << " .. " << hi << " dB");
    CHECK(lo >= -3.0);
    CHECK(hi <= 3.0);
  }
}

TEST_CASE("AC-E9.1 click calibration: mean peak-to-peak of the first 200 bursts at the output node 0.60 V +-0.02 V",
          "[engine][click][calibration]") {
  // KC 127, OD 0, tone flat, rotary off, volume 127, 48 kHz (the test registration), one key-down per 100 ms.
  auto inst = makeTestInstrument(48000.0, {{Param::KC, 127}});
  TestAccess ta(*inst);
  const int64_t period = 4800;
  ta.capture(Point::OutputNode, 0, static_cast<std::size_t>(200 * period));
  std::vector<int64_t> starts;
  for (int i = 0; i < 200; ++i) {
    noteOn(*inst, noteOfKey(25 + i % 12), 0);
    render(*inst, period / 2, 512);
    starts.push_back(ta.frameBoundary(ta.lastKeyDownTriggerFrame()));
    noteOff(*inst, noteOfKey(25 + i % 12), 0);
    render(*inst, period / 2, 512);
  }
  REQUIRE(ta.keyDownTriggers() == 200);
  const std::vector<double>& out = ta.captured(Point::OutputNode, 0);
  REQUIRE(out.size() == static_cast<std::size_t>(200 * period));
  double sum = 0.0;
  for (std::size_t i = 0; i < starts.size(); ++i) {
    const std::size_t s = static_cast<std::size_t>(starts[i]);
    const std::size_t e = i + 1 < starts.size() ? static_cast<std::size_t>(starts[i + 1]) : out.size();
    sum += peakToPeak(out, s, e - s);
  }
  const double mean = sum / 200.0;
  INFO("mean peak-to-peak of the first 200 bursts: " << mean << " V (CLICK_AMP_V calibration target 0.60 V)");
  CHECK(std::fabs(mean - 0.60) <= 0.02);
}

TEST_CASE("AC-E9.2 one burst per frame and none inside an open gate; a key-down after the gate fires; lower keys fire",
          "[engine][click]") {
  auto run = [](std::unique_ptr<Instrument> inst, const std::vector<std::pair<int64_t, int>>& keys, int channel) {
    TestAccess ta(*inst);
    render(*inst, 1000, 64);
    atest::alignToFrame(*inst);
    const int64_t t0 = ta.hostPosition();
    const int64_t triggers0 = ta.keyDownTriggers();
    ta.capture(Point::ClickGate, 0, 4 * 4800);
    ta.capture(Point::Click, 0, 4 * 4800);
    std::vector<TimedMidi> midi;
    for (const auto& k : keys)
      midi.push_back({t0 + k.first, {static_cast<uint8_t>(0x90 | (channel - 1)), static_cast<uint8_t>(noteOfKey(k.second)), 100}});
    // Feed each message to the block that contains it (blocks of 1 sample keep the offsets exact).
    std::size_t next = 0;
    for (int64_t pos = t0; pos < t0 + 4800; ++pos) {
      while (next < midi.size() && midi[next].pos == pos) {
        inst->midi(midi[next].bytes.data(), static_cast<int>(midi[next].bytes.size()), 0);
        ++next;
      }
      float l = 0.0f, r = 0.0f;
      inst->render(&l, &r, 1);
    }
    struct Result {
      int bursts;
      int64_t triggers;
      double clickPeak;
    };
    return Result{atest::risingEdges(ta.captured(Point::ClickGate, 0)), ta.keyDownTriggers() - triggers0,
                  peak(ta.captured(Point::Click, 0))};
  };
  const double fs = 48000.0;
  const int64_t ms = 48;   // host samples per ms
  SECTION("three key-downs inside one frame: one burst") {
    const auto r = run(makeTestInstrument(fs, {{Param::KC, 127}}), {{10, 25}, {50, 29}, {100, 32}}, 1);
    CHECK(r.triggers == 1);
    CHECK(r.bursts == 1);
    CHECK(r.clickPeak > 0.01);
  }
  SECTION("a key-down 2 ms after another: no second burst") {
    const auto r = run(makeTestInstrument(fs, {{Param::KC, 127}}), {{0, 25}, {2 * ms, 29}}, 1);
    CHECK(r.triggers == 2);   // two frames with a new key-down ...
    CHECK(r.bursts == 1);     // ... but the second falls inside the open gate
  }
  SECTION("a key-down 6 ms after another: a second burst") {
    const auto r = run(makeTestInstrument(fs, {{Param::KC, 127}}), {{0, 25}, {6 * ms, 29}}, 1);
    CHECK(r.triggers == 2);
    CHECK(r.bursts == 2);
  }
  SECTION("Dual: a lower-manual key-down fires the click") {
    const auto r = run(makeTestInstrument(fs, {{Param::KC, 127}, {Param::Mode, 1}}), {{0, 25}}, 2);
    CHECK(r.triggers == 1);
    CHECK(r.bursts == 1);
    CHECK(r.clickPeak > 0.01);
  }
}

TEST_CASE("AC-E9.3 KC 64: the first burst after prepare() at X is 64/127 of the KC 127 burst +-1 %", "[engine][click]") {
  double level[2] = {0.0, 0.0};
  int idx = 0;
  for (int kc : {64, 127}) {
    auto inst = makeTestInstrument(48000.0, {{Param::KC, kc}});
    TestAccess ta(*inst);
    const std::size_t len = 4 * 480;
    ta.capture(Point::MixerX, 0, len);
    noteOn(*inst, noteOfKey(25), 0);
    render(*inst, 480, 64);
    REQUIRE(ta.captured(Point::MixerX, 0).size() == len);
    level[idx++] = rms(ta.captured(Point::MixerX, 0));
  }
  const double ratio = level[0] / level[1];
  INFO("first-burst RMS at X: KC 64 " << level[0] << " V, KC 127 " << level[1] << " V, ratio " << ratio << " (64/127 = "
                                      << 64.0 / 127.0 << ")");
  CHECK(level[1] > 0.01);
  CHECK(std::fabs(ratio / (64.0 / 127.0) - 1.0) <= 0.01);
}
