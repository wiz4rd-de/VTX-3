// R-E14 determinism of the Engine B stages: a render through overdrive, tone control, decimator, rotary
// and output (signal injected at the overdrive input, so nothing upstream contributes), with ramps, a rotor
// speed change and a ROTARY ON change in flight, hashes to the same SHA-256 natively and under WASM. The
// hashes were produced by this build natively and confirmed identical under emcc 6.0.13 / Node; a
// deliberate change to an Engine B stage updates them.
#include <catch2/catch_test_macros.hpp>

#include <string>

#include "common/dsp.h"
#include "common/harness.h"
#include "vtx3/command.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;

TEST_CASE("R-E14 Engine B stages render bit-identically natively and under WASM (pinned hashes)", "[engine][parity]") {
  const struct {
    double fs;
    const char* sha;
  } expected[] = {
      {44100.0, "6cd39a8b16d7a80e929110b94f9d14e10a01a25f6a87bad4ea6762ad20923df3"},
      {48000.0, "dc4819bd53363a4247b1c41272ecd754100d0b9148260ee7221b6fb4749fb5c8"},
      {96000.0, "3e1366c880957d50b41b07516d392fc179e9f0683a6a569594bdcccda409f7e7"},
  };
  for (const auto& e : expected) {
    auto inst = makeTestInstrument(e.fs, {{Param::OD, 100}, {Param::BA, 90}, {Param::TR, 30}, {Param::RO, 1},
                                          {Param::RF, 1}, {Param::RotaryOutput, 1}, {Param::Volume, 110}});
    test::TestAccess ta(*inst);
    ta.inject(Point::MixerX, 0, whiteNoise(2.0, 4 * 40000, 7u));
    ta.postAt(Command::setParam(Param::OD, 20, Source::Test), 9000);
    ta.postAt(Command::setParam(Param::TR, 100, Source::Test), 12000);
    ta.postAt(Command::setParam(Param::RF, 0, Source::Test), 15000);
    ta.postAt(Command::setParam(Param::RO, 0, Source::Test), 30000);
    const Stereo s = render(*inst, 40000, 61);
    INFO("fs " << e.fs);
    CHECK(sha256Interleaved(s.L, s.R) == std::string(e.sha));
  }
}
