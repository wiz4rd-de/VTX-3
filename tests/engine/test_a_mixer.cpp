// R-E7 drawbars, presets, selector and mixer; R-E13 Dual mode: AC-E7.1, AC-E7.2, AC-E7.3, AC-E7.4, AC-E13.1.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "test_a_reference.h"
#include "vcx3/command.h"
#include "vcx3/test_access.h"

using namespace vcx3;
using namespace vcx3test;
using atest::kN;
using test::Point;
using test::TestAccess;

namespace {

bool bitIdentical(const std::vector<double>& a, const std::vector<double>& b) {
  return a.size() == b.size() && !a.empty() && std::memcmp(a.data(), b.data(), a.size() * sizeof(double)) == 0;
}

uint64_t keyMask(std::initializer_list<int> keys) {
  uint64_t m = 0;
  for (int k : keys) m |= uint64_t{1} << (k - 1);
  return m;
}

std::vector<ParamValue> drawbars(const char* pattern, bool lower = false) {
  std::vector<ParamValue> v;
  for (int f = 0; f < 9; ++f) v.emplace_back(lower ? lowerDrawbar(f) : upperDrawbar(f), pattern[f] - '0');
  return v;
}

std::unique_ptr<Instrument> makeWith(const std::vector<ParamValue>& extra) {
  auto inst = makeTestInstrument(48000.0);
  applyParamsIdle(*inst, extra);
  inst->prepare(48000.0, 512);   // set before prepare(): no ramp is running (SPEC §13)
  drainEvents(*inst);
  return inst;
}

}  // namespace

TEST_CASE("AC-E7.1 8' drawbar 0..8 at X: -inf, -21 .. 0 dB in 3 dB steps; law trim 2.0: -14 .. 0 dB", "[engine][mixer]") {
  auto inst = makeTestInstrument(48000.0, {{Param::U3, 8}});
  TestAccess ta(*inst);
  const double fv = ta.voiceRate();
  const double f0 = atest::toneHz(atest::harpTone(2, 25));
  noteOn(*inst, noteOfKey(25), 0);
  render(*inst, 48000, 512);   // 1 s pre-roll
  for (int law : {30, 20}) {
    double ref = 0.0;
    for (int p = 8; p >= 0; --p) {
      atest::alignToFrame(*inst);
      if (p == 8) ta.postAt(Command::setParam(Param::TrimDrawbarLaw, law, Source::Test), ta.hostPosition());
      ta.postAt(Command::setParam(Param::U3, p, Source::Test), ta.hostPosition());
      render(*inst, 960, 512);   // 20 ms: the 5 ms ramp has ended
      const double g = p == 0 ? 0.0 : std::pow(10.0, -(law / 10.0) * (8 - p) / 20.0);
      CHECK(std::fabs(ta.value(Point::DrawbarGain, 2) - g) <= 1e-12);
      if (p == 8 || p == 0) CHECK(ta.value(Point::DrawbarGain, 2) == g);   // g(8) = 1, g(0) = 0 exactly
      ta.capture(Point::MixerX, 0, kN);
      render(*inst, static_cast<int64_t>(kN / 4), 512);
      const std::vector<double>& x = ta.captured(Point::MixerX, 0);
      REQUIRE(x.size() == kN);
      const double a = std::abs(atest::windowedDft(x, fv, f0, 0, kN));
      if (p == 8) {
        ref = a;
        CHECK(a > 0.01);
        continue;
      }
      if (p == 0) {
        INFO("law " << law / 10.0 << " position 0: peak " << peak(x));
        CHECK(peak(x) == 0.0);   // -inf dB
        continue;
      }
      const double rel = db(a / ref);
      const double expected = -(law / 10.0) * (8 - p);
      INFO("law " << law / 10.0 << " dB/step, position " << p << ": " << rel << " dB, expected " << expected);
      CHECK(std::fabs(rel - expected) <= 0.1);
    }
  }
}

TEST_CASE("AC-E7.2 presets I, II, III are bit-identical to DRAWBAR 888000000, 808808008, 888888888 after the crossfade",
          "[engine][mixer]") {
  struct Case {
    int selector;
    const char* pattern;
  };
  for (const Case& c : {Case{1, "888000000"}, Case{2, "808808008"}, Case{3, "888888888"}}) {
    // A: DRAWBAR with the preset's footages at 8. B: other drawbars, the selector switched to the preset.
    auto a = makeWith(drawbars(c.pattern));
    auto b = makeWith(drawbars("123456781"));
    TestAccess ta(*a), tb(*b);
    for (Instrument* inst : {a.get(), b.get()})
      for (int k : {13, 25, 32}) noteOn(*inst, noteOfKey(k), 0);
    render(*a, 4800, 64);
    render(*b, 4800, 64);
    atest::alignToFrame(*a);
    atest::alignToFrame(*b);
    REQUIRE(ta.hostPosition() == tb.hostPosition());
    tb.postAt(Command::setParam(Param::US, c.selector, Source::Test), tb.hostPosition());
    render(*a, 960, 64);   // 20 ms: the 1 ms crossfade has settled
    render(*b, 960, 64);
    CHECK(tb.value(Point::SelectorGate, c.selector) == 1.0);
    CHECK(tb.value(Point::SelectorGate, 0) == 0.0);
    for (TestAccess* t : {&ta, &tb}) {
      t->capture(Point::MixerX, 0, 4 * 4800);
      t->capture(Point::ManualOut, 0, 4 * 4800);
    }
    render(*a, 4800, 64);
    render(*b, 4800, 64);
    INFO("selector " << c.selector << " vs DRAWBAR " << c.pattern);
    CHECK(peak(ta.captured(Point::MixerX, 0)) > 0.01);
    CHECK(bitIdentical(ta.captured(Point::ManualOut, 0), tb.captured(Point::ManualOut, 0)));
    CHECK(bitIdentical(ta.captured(Point::MixerX, 0), tb.captured(Point::MixerX, 0)));
  }
}

TEST_CASE("AC-E7.3 selector DRAWBAR -> I -> DRAWBAR: 1 ms gate time constant, no click burst, no percussion trigger",
          "[engine][mixer]") {
  auto inst = makeTestInstrument(48000.0, {{Param::U3, 8}, {Param::KC, 127}, {Param::P4, 1}});
  TestAccess ta(*inst);
  const double fv = ta.voiceRate();
  noteOn(*inst, noteOfKey(25), 0);
  render(*inst, 2400, 64);   // 50 ms: the key's click burst is over
  atest::alignToFrame(*inst);
  const int64_t j1 = ta.framesApplied();
  const int64_t j2 = j1 + 12;   // 31.2 ms later
  const int64_t b1 = ta.frameBoundary(j1), b2 = ta.frameBoundary(j2);
  const int64_t clicks = ta.keyDownTriggers(), percs = ta.anyKeyTriggers();
  CHECK(clicks == 1);
  CHECK(percs == 1);
  ta.postAt(Command::setParam(Param::US, 1, Source::Test), b1);
  ta.postAt(Command::setParam(Param::US, 0, Source::Test), b2);
  const std::size_t len = static_cast<std::size_t>(4 * (b2 - b1) + 4 * 1440);
  ta.capture(Point::SelectorGate, 0, len);
  ta.capture(Point::SelectorGate, 1, len);
  ta.capture(Point::ClickGate, 0, len);
  render(*inst, (b2 - b1) + 1440, 64);
  const std::vector<double>& g = ta.captured(Point::SelectorGate, 0);
  const std::vector<double>& gi = ta.captured(Point::SelectorGate, 1);
  REQUIRE(g.size() == len);
  // Sample k of the trace carries the gate after k + 1 updates from the boundary: time (k + 1) / fv.
  auto crossing = [&](std::size_t from, double level, bool falling) {
    for (std::size_t k = from; k < g.size(); ++k) {
      const double prev = k == from ? (falling ? 1.0 : 0.0) : g[k - 1];
      if (falling ? (g[k] <= level) : (g[k] >= level)) {
        const double frac = (prev - level) / (prev - g[k]);
        return (static_cast<double>(k - from) + frac) / fv;   // seconds after the boundary
      }
    }
    return -1.0;
  };
  const double tauFall = crossing(0, std::exp(-1.0), true);
  const std::size_t rise = static_cast<std::size_t>(4 * (b2 - b1));
  CHECK(g[rise - 1] == 0.0);   // settled (snapped) before the switch back
  CHECK(gi[rise - 1] == 1.0);
  const double tauRise = crossing(rise, 1.0 - std::exp(-1.0), false);
  INFO("DRAWBAR gate: fall to 1/e after " << tauFall * 1e3 << " ms, rise to 1 - 1/e after " << tauRise * 1e3 << " ms");
  CHECK(std::fabs(tauFall / 1e-3 - 1.0) <= 0.05);
  CHECK(std::fabs(tauRise / 1e-3 - 1.0) <= 0.05);
  CHECK(g.back() == 1.0);
  CHECK(gi.back() == 0.0);
  // No click burst and no percussion trigger from the selector changes.
  CHECK(peak(ta.captured(Point::ClickGate, 0)) == 0.0);
  CHECK(ta.keyDownTriggers() == clicks);
  CHECK(ta.anyKeyTriggers() == percs);
}

TEST_CASE("AC-E7.4 8' at 8, key 25: X equals 0.25 V square x filter x summer x 0.33 within 0.2 dB", "[engine][mixer]") {
  auto inst = makeTestInstrument(48000.0, {{Param::U3, 8}});
  TestAccess ta(*inst);
  const double fv = ta.voiceRate();
  const int footage = 2, key = 25;
  const int bus = atest::harpBus(footage, key);
  const double f0 = atest::toneHz(atest::harpTone(footage, key));
  noteOn(*inst, noteOfKey(key), 0);
  render(*inst, 48000, 512);   // 1 s pre-roll
  ta.capture(Point::MixerX, 0, kN);
  render(*inst, static_cast<int64_t>(kN / 4), 512);
  const std::vector<double>& x = ta.captured(Point::MixerX, 0);
  REQUIRE(x.size() == kN);
  auto analytic = [&](int h) {
    const double hz = h * f0;
    return atest::kBusVolts * 4.0 / (atest::kPi * h) * std::abs(atest::filterResponse(footage, bus, hz)) *
           std::abs(atest::summerResponse(footage, bus, hz)) * atest::kMixGain;
  };
  const double fundamental = analytic(1);
  double worst = 0.0;
  int checked = 0;
  for (int h = 1; h * f0 < 16000.0; h += 2) {
    const double expected = analytic(h);
    if (expected < fundamental * 1e-3) continue;   // within 60 dB of the fundamental
    const double measured = std::abs(atest::windowedDft(x, fv, h * f0, 0, kN));
    const double err = db(measured / expected);
    INFO("harmonic " << h << " at " << h * f0 << " Hz: " << measured << " V, analytic " << expected << " V, " << err
                     << " dB");
    CHECK(std::fabs(err) <= 0.2);
    worst = std::max(worst, std::fabs(err));
    ++checked;
  }
  INFO("fundamental " << fundamental << " V; worst harmonic deviation " << worst << " dB over " << checked
                      << " harmonics (limit 0.2 dB)");
  CHECK(checked >= 3);
  CHECK(worst <= 0.2);
}

TEST_CASE("AC-E13.1 Dual: lower (P) outputs equal upper bit for bit and M_lower joins X; Single renders no lower signal",
          "[engine][dual]") {
  const uint64_t keys = keyMask({1, 13, 25, 32, 46, 49, 50, 58, 61});
  const std::size_t len = 4 * 9600;   // 200 ms
  SECTION("Dual") {
    std::vector<ParamValue> regs = drawbars("876543218");
    for (const ParamValue& v : drawbars("876543218", true)) regs.push_back(v);
    regs.emplace_back(Param::Mode, 1);
    auto inst = makeWith(regs);
    TestAccess ta(*inst);
    ta.forceKeys(0, keys, 0);
    ta.forceKeys(1, keys, 0);
    for (int i = 0; i < 18; ++i) ta.capture(Point::POut, i, len);
    ta.capture(Point::ManualOut, 0, len);
    ta.capture(Point::ManualOut, 1, len);
    ta.capture(Point::MixerX, 0, len);
    render(*inst, static_cast<int64_t>(len / 4), 64);
    for (int f = 0; f < 9; ++f) {
      INFO("footage " << f);
      CHECK(peak(ta.captured(Point::POut, f)) > 1e-3);
      CHECK(bitIdentical(ta.captured(Point::POut, f), ta.captured(Point::POut, 9 + f)));
    }
    const std::vector<double>& mu = ta.captured(Point::ManualOut, 0);
    const std::vector<double>& ml = ta.captured(Point::ManualOut, 1);
    const std::vector<double>& x = ta.captured(Point::MixerX, 0);
    CHECK(bitIdentical(mu, ml));
    CHECK(peak(ml) > 0.01);
    bool joins = x.size() == len;
    for (std::size_t i = 0; joins && i < len; ++i) joins = x[i] == mu[i] + ml[i];
    CHECK(joins);   // X = M_upper + M_lower (PERC and CLICK are 0 here)
  }
  SECTION("Single with lower fields set") {
    std::vector<ParamValue> regs = drawbars("876543218");
    for (const ParamValue& v : drawbars("888888888", true)) regs.push_back(v);
    regs.emplace_back(Param::LS, 3);
    auto inst = makeWith(regs);
    TestAccess ta(*inst);
    ta.forceKeys(0, keys, 0);
    ta.forceKeys(1, keys, 0);
    for (int i = 0; i < 18; ++i) ta.capture(Point::POut, i, len);
    ta.capture(Point::ManualOut, 0, len);
    ta.capture(Point::ManualOut, 1, len);
    ta.capture(Point::MixerX, 0, len);
    render(*inst, static_cast<int64_t>(len / 4), 64);
    for (int f = 0; f < 9; ++f) {
      INFO("footage " << f);
      CHECK(ta.captured(Point::POut, 9 + f).size() == len);
      CHECK(peak(ta.captured(Point::POut, 9 + f)) == 0.0);
    }
    CHECK(peak(ta.captured(Point::ManualOut, 1)) == 0.0);
    const std::vector<double>& mu = ta.captured(Point::ManualOut, 0);
    const std::vector<double>& x = ta.captured(Point::MixerX, 0);
    CHECK(peak(mu) > 0.01);
    bool upperOnly = x.size() == len;
    for (std::size_t i = 0; upperOnly && i < len; ++i) upperOnly = x[i] == mu[i];
    CHECK(upperOnly);
  }
}
