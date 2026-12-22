// SPEC v1.4 soft limits: the op-amp rail of R-E10 (overdrive and tone-control outputs, +-4.5 V, linear to
// 3.5 V) and the output knee of R-E12 (linear to 0.85, ceiling +-1.0). The shape is checked against its
// definition; the stages are checked through the test interface.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "organ/rail.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;
using test::TestAccess;

TEST_CASE("v1.4 soft limit: linear below the knee, C1, monotone, odd, ceiling reached and held", "[engine][rail]") {
  using organ::softLimit;
  const double a = 3.5, w = 1.0;
  for (double v = 0.0; v <= a; v += 0.01) {
    CHECK(softLimit(v, a, w) == v);
    CHECK(softLimit(-v, a, w) == -v);
  }
  double prev = softLimit(a, a, w), worstSlopeJump = 0.0, prevSlope = 1.0;
  const double h = 1e-4;
  for (double v = a + h; v <= a + 2.0 * w + 1.0; v += h) {
    const double y = softLimit(v, a, w);
    CHECK(y >= prev);                    // monotone
    CHECK(y <= a + w);                   // never above the ceiling
    CHECK(softLimit(-v, a, w) == -y);    // odd
    const double slope = (y - prev) / h;
    worstSlopeJump = std::max(worstSlopeJump, std::fabs(slope - prevSlope));
    prevSlope = slope;
    prev = y;
  }
  CHECK(worstSlopeJump < 1e-3);          // no corner: the slope moves smoothly from 1 to 0
  CHECK(softLimit(a + 2.0 * w, a, w) == a + w);
  CHECK(softLimit(1e6, a, w) == a + w);
  // The quadratic itself: halfway through the knee.
  CHECK(std::fabs(softLimit(a + w, a, w) - (a + w - 0.25 * w)) <= 1e-15);
  // The two instances.
  CHECK(organ::opAmpRail(3.5) == 3.5);
  CHECK(organ::opAmpRail(5.5) == 4.5);
  CHECK(organ::outputKnee(0.85) == 0.85);
  CHECK(organ::outputKnee(1.15) == 1.0);
}

TEST_CASE("v1.4 tone-control output: the op-amp rail holds +-4.5 V under +12 dB bass and leaves small signals alone",
          "[engine][rail][tone]") {
  const double fs = 48000.0;
  for (double amp : {0.2, 3.0}) {
    auto inst = makeTestInstrument(fs, {{Param::BA, 127}});
    TestAccess ta(*inst);
    const double fv = ta.voiceRate();
    const std::size_t n = static_cast<std::size_t>(fv * 0.2);
    ta.inject(Point::OverdriveOut, 0, sine(amp, 50.0, fv, n));
    ta.capture(Point::ToneOut, 0, n);
    render(*inst, static_cast<int64_t>(n / 4), 64);
    const std::vector<double>& t = ta.captured(Point::ToneOut, 0);
    const double pk = peak(t, n / 2);
    INFO("input " << amp << " V, tone output peak " << pk << " V");
    if (amp < 1.0) {
      CHECK(pk > 0.2 * 3.0);   // about +11.8 dB at 50 Hz, below the knee: linear
      CHECK(pk < 3.5);
    } else {
      CHECK(pk <= 4.5);        // a linear stage would reach about 11.6 V
      CHECK(pk > 4.4);
    }
  }
}

TEST_CASE("v1.4 output knee: linear to 0.85, then soft, ceiling 1.0", "[engine][rail][output]") {
  const double fs = 48000.0;
  // Volume 127: engine output = 0.25 x the rotary output.
  const struct {
    double node;    // peak volts at the rotary output
    double expect;  // expected engine output peak
  } cases[] = {{3.2, 0.8}, {4.2, 1.05 - 0.2 * 0.2 / 0.6}, {6.0, 1.0}};
  for (const auto& c : cases) {
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    const std::size_t n = 4800;
    // 250 Hz at 48 kHz: 192 samples per period, so the sine's peak (sample 48 of each period) is exact.
    ta.inject(Point::RotaryIn, 0, sine(c.node, 250.0, fs, n));
    const Stereo s = render(*inst, static_cast<int64_t>(n), 64);
    const std::vector<double> l(s.L.begin(), s.L.end());
    const double pk = peak(l, n / 2);
    INFO("node " << c.node << " V: output peak " << pk);
    CHECK(std::fabs(pk - c.expect) <= 1e-6);
  }
}
