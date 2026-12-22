// R-E12 volume and output (AC-E12.1) and the R-E1 5 ms ramps of the Engine B gains: overdrive pot R_p,
// bass/treble shelf dB, volume, expression.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "vtx3/command.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;
using test::TestAccess;

namespace {

// Gain from the rotary output `out` to the engine output (left channel), 1 kHz sine at the rotary input.
double outputGain(int volume, int expression, double amplitude = 1.0, double* peakOut = nullptr) {
  const double fs = 48000.0;
  auto inst = makeTestInstrument(fs, {{Param::Volume, volume}});
  TestAccess ta(*inst);
  // Expression is 127 after prepare() (§4.2); it is set at frame boundary 0 and measured after its ramp.
  ta.postAt(Command::setParam(Param::Expression, expression, Source::Test), 0);
  const std::size_t settle = 960, n = 9600;
  ta.inject(Point::RotaryIn, 0, sine(amplitude, 1000.0, fs, settle + n));
  ta.capture(Point::RotaryOut, 0, settle + n);
  const Stereo s = render(*inst, static_cast<int64_t>(settle + n), 64);
  const std::vector<double> l(s.L.begin(), s.L.end());
  if (peakOut != nullptr) *peakOut = std::max(peak(l), peak(std::vector<double>(s.R.begin(), s.R.end())));
  return amplitudeAt(l, fs, 1000.0, settle, n) / amplitudeAt(ta.captured(Point::RotaryOut, 0), fs, 1000.0, settle, n);
}

// Ramp check: `trace` starts at `from`, leaves it at the frame boundary `b` (relative to the trace start)
// and moves linearly to `to`, reached exactly at sample b + N - 1 (the N-th sample after the boundary).
void checkRamp(const std::vector<double>& trace, std::size_t b, double from, double to, double rate) {
  const long n = std::lround(0.005 * rate);
  REQUIRE(trace.size() > b + static_cast<std::size_t>(n) + 10);
  CHECK(trace[b - 1] == from);
  // Linear: the k-th sample after the boundary is from + (to - from) k / N.
  double worst = 0.0;
  for (long k = 1; k <= n; ++k) {
    const double expect = from + (to - from) * static_cast<double>(k) / static_cast<double>(n);
    worst = std::max(worst, std::fabs(trace[b + static_cast<std::size_t>(k) - 1] - expect));
  }
  CHECK(worst <= 1e-9 * std::max(std::fabs(from), std::fabs(to)) + 1e-12);
  // Reaches the target in 5 ms +- 1 sample and stays there.
  std::size_t reached = trace.size();
  for (std::size_t i = b; i < trace.size(); ++i)
    if (trace[i] == to) {
      reached = i;
      break;
    }
  const long steps = static_cast<long>(reached - b) + 1;
  INFO("ramp reached its target after " << steps << " samples, expected " << n);
  CHECK(std::labs(steps - n) <= 1);
  for (std::size_t i = reached; i < trace.size(); ++i) REQUIRE(trace[i] == to);
}

}  // namespace

TEST_CASE("AC-E12.1 volume and expression gains from the rotary output to the engine output", "[engine][output]") {
  const double half = 0.25;   // kOutputPerVolt (R-E12, v1.4)
  CHECK(outputGain(0, 127) == 0.0);
  CHECK(std::fabs(db(outputGain(64, 127) / (64.0 / 127.0 * half))) <= 0.01);
  CHECK(std::fabs(db(outputGain(127, 127) / half)) <= 0.01);
  CHECK(std::fabs(db(outputGain(127, 64) / (half * (64.0 / 127.0) * (64.0 / 127.0)))) <= 0.01);
  // The engine output never exceeds +-1.0: a 10 V sine at volume 127 clips.
  double pk = 0.0;
  outputGain(127, 127, 10.0, &pk);
  CHECK(pk == 1.0);
}

TEST_CASE("R-E1 ramps of R_p, bass/treble dB, volume and expression are linear and last 5 ms", "[engine][output]") {
  const double fs = 48000.0;
  auto inst = makeTestInstrument(fs, {{Param::Volume, 100}, {Param::Expression, 127}});
  TestAccess ta(*inst);
  const int64_t pos = 1000;
  const int64_t b = ta.frameBoundary(9);   // the first frame boundary at or after 1000 (B_8 = 999 at 48 kHz)
  REQUIRE(ta.frameBoundary(8) < pos);
  REQUIRE(b >= pos);
  ta.postAt(Command::setParam(Param::OD, 127, Source::Test), pos);
  ta.postAt(Command::setParam(Param::BA, 0, Source::Test), pos);
  ta.postAt(Command::setParam(Param::TR, 127, Source::Test), pos);
  ta.postAt(Command::setParam(Param::Volume, 40, Source::Test), pos);
  ta.postAt(Command::setParam(Param::Expression, 64, Source::Test), pos);
  const std::size_t hostLen = 3000;
  for (Point p : {Point::OverdriveRp, Point::BassDb, Point::TrebleDb}) ta.capture(p, 0, 4 * hostLen);
  for (Point p : {Point::VolumeGain, Point::ExpressionGain}) ta.capture(p, 0, hostLen);
  render(*inst, static_cast<int64_t>(hostLen), 7);
  const double fv = ta.voiceRate();
  const std::size_t bv = static_cast<std::size_t>(4 * b);
  {
    INFO("R_p");
    checkRamp(ta.captured(Point::OverdriveRp, 0), bv, 1e6, 0.0, fv);
  }
  {
    INFO("bass dB");
    checkRamp(ta.captured(Point::BassDb, 0), bv, 0.0, -12.0, fv);
  }
  {
    INFO("treble dB");
    checkRamp(ta.captured(Point::TrebleDb, 0), bv, 0.0, 12.0, fv);
  }
  {
    INFO("volume");
    checkRamp(ta.captured(Point::VolumeGain, 0), static_cast<std::size_t>(b), 100.0 / 127.0, 40.0 / 127.0, fs);
  }
  {
    INFO("expression");
    checkRamp(ta.captured(Point::ExpressionGain, 0), static_cast<std::size_t>(b), 1.0, 64.0 / 127.0, fs);
  }
  CHECK(ta.value(Point::OverdriveRp) == 0.0);
  CHECK(ta.value(Point::BassDb) == -12.0);
  CHECK(ta.value(Point::TrebleDb) == 12.0);
}

TEST_CASE("R-E14 prepare() restarts every Engine B stage: the render equals a new instance's", "[engine][output]") {
  const double fs = 48000.0;
  const std::initializer_list<ParamValue> params = {{Param::OD, 100}, {Param::BA, 90}, {Param::TR, 30},
                                                    {Param::RO, 1},   {Param::RF, 1},  {Param::RotaryOutput, 1},
                                                    {Param::Volume, 100}};
  const std::size_t n = 24000;
  const std::vector<double> x = whiteNoise(1.5, 4 * n, 99u);
  auto a = makeTestInstrument(fs, params);
  TestAccess ta(*a);
  ta.inject(Point::MixerX, 0, x);
  const Stereo first = render(*a, static_cast<int64_t>(n), 64);
  // A ramp in flight and a moving rotor when prepare() is called again.
  ta.postAt(Command::setParam(Param::BA, 10, Source::Test), ta.hostPosition());
  ta.postAt(Command::setParam(Param::RF, 0, Source::Test), ta.hostPosition());
  render(*a, 300, 64);
  CHECK(ta.value(Point::RotorPhase, 0) > 0.0);
  a->prepare(fs, 512);
  CHECK(ta.value(Point::RotorPhase, 0) == 0.0);
  CHECK(ta.value(Point::RotorPhase, 1) == 0.0);
  ta.clearInjections();
  ta.inject(Point::MixerX, 0, x);
  const Stereo again = render(*a, static_cast<int64_t>(n), 64);
  auto b = makeTestInstrument(fs, params);
  TestAccess tb(*b);
  tb.postAt(Command::setParam(Param::BA, 10, Source::Test), 0);
  tb.postAt(Command::setParam(Param::RF, 0, Source::Test), 0);
  b->prepare(fs, 512);
  tb.inject(Point::MixerX, 0, x);
  const Stereo fresh = render(*b, static_cast<int64_t>(n), 64);
  CHECK(std::memcmp(again.L.data(), fresh.L.data(), n * sizeof(float)) == 0);
  CHECK(std::memcmp(again.R.data(), fresh.R.data(), n * sizeof(float)) == 0);
  double energy = 0.0;
  for (float v : first.L) energy += static_cast<double>(v) * v;
  CHECK(energy > 0.0);
}
