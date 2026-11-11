// R-E14 for the Engine A stages: fixed filters, footage summers, drawbar/preset mixer (Dual), percussion and
// key click with ramps, selector crossfades and a law-trim change, hashed as raw doubles. The hash is the same
// natively and under WASM (and must be on every OS): coefficients come from dmath only.
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "vcx3/command.h"
#include "vcx3/test_access.h"

using namespace vcx3;
using namespace vcx3test;
using test::Point;
using test::TestAccess;

TEST_CASE("R-E14 Engine A stages (filters, summers, mixer, percussion, click) are bit-identical across builds (golden hash)",
          "[engine][determinism]") {
  auto inst = makeTestInstrument(44100.0, {{Param::Mode, 1}, {Param::U1, 5}, {Param::U3, 8}, {Param::U4, 6},
                                           {Param::U5, 3}, {Param::U9, 7}, {Param::L2, 8}, {Param::L3, 4},
                                           {Param::L8, 8}, {Param::P4, 1}, {Param::P3, 1}, {Param::PD, 20},
                                           {Param::PV, 90}, {Param::KC, 100}});
  TestAccess ta(*inst);
  const std::size_t n = 4 * 9000;
  for (int b = 0; b < 90; ++b) ta.capture(Point::FilterOut, b, n);
  for (int f = 0; f < 18; ++f) ta.capture(Point::POut, f, n);
  for (int m = 0; m < 2; ++m) ta.capture(Point::ManualOut, m, n);
  ta.capture(Point::Perc, 0, n);
  ta.capture(Point::Click, 0, n);
  ta.capture(Point::MixerX, 0, n);
  ta.postAt(Command::setParam(Param::US, 2, Source::Test), 2000);
  ta.postAt(Command::setParam(Param::KC, 40, Source::Test), 2500);
  ta.postAt(Command::setParam(Param::TrimDrawbarLaw, 37, Source::Test), 3000);
  ta.postAt(Command::setParam(Param::US, 0, Source::Test), 4000);
  ta.postAt(Command::setParam(Param::LS, 3, Source::Test), 4400);
  ta.postAt(Command::setParam(Param::PV, 127, Source::Test), 5000);
  noteOn(*inst, 60, 0);
  noteOn(*inst, 67, 37);
  noteOn(*inst, 48, 10, 2);
  render(*inst, 3000, 64);
  noteOn(*inst, 72, 5);
  noteOn(*inst, 84, 5, 2);
  noteOn(*inst, 96, 5);
  render(*inst, 3000, 64);
  noteOff(*inst, 60, 0);
  noteOff(*inst, 67, 0);
  noteOff(*inst, 72, 0);
  noteOff(*inst, 96, 0);
  render(*inst, 1000, 64);
  noteOn(*inst, 61, 0);
  render(*inst, 2000, 64);
  std::vector<double> all;
  auto add = [&](Point p, int idx) {
    const std::vector<double>& c = ta.captured(p, idx);
    REQUIRE(c.size() == n);
    all.insert(all.end(), c.begin(), c.end());
  };
  for (int b = 0; b < 90; ++b) add(Point::FilterOut, b);
  for (int f = 0; f < 18; ++f) add(Point::POut, f);
  for (int m = 0; m < 2; ++m) add(Point::ManualOut, m);
  add(Point::Perc, 0);
  add(Point::Click, 0);
  add(Point::MixerX, 0);
  CHECK(ta.anyKeyTriggers() == 2);
  CHECK(peak(ta.captured(Point::Click, 0)) > 0.0);
  const std::string h = sha256Hex(all.data(), all.size() * sizeof(double));
  INFO("engine A hash " << h);
  CHECK(h == "6fd36afc68069d6f86ebe1ca66cb5484fbf08bd65e0f93b6b04906b28ed4986a");
}
