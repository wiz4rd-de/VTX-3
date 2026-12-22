// Foundation checks of the core API (§9.4): construction, rendering, the command/event queues, idle(),
// snapshots, frame scheduling and the test interface. Not tied to one AC; the AC tests build on these.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

#include "common/harness.h"
#include "vtx3/instrument.h"
#include "vtx3/state_codec.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;
using test::TestAccess;

TEST_CASE("Foundation: construct, render silence, n = 0 is a no-op", "[engine][foundation]") {
  auto inst = makeTestInstrument();
  TestAccess ta(*inst);
  CHECK(ta.hostPosition() == 0);
  float l[16], r[16];
  inst->render(l, r, 0);
  CHECK(ta.hostPosition() == 0);
  CHECK(ta.framesApplied() == 0);
  const Stereo s = render(*inst, 1000, 64);
  CHECK(ta.hostPosition() == 1000);
  for (std::size_t i = 0; i < s.L.size(); ++i) {
    REQUIRE(s.L[i] == 0.0f);
    REQUIRE(s.R[i] == 0.0f);
  }
  CHECK(inst->latencySamples() >= 0);
}

TEST_CASE("Foundation: commands apply through idle() before the first render, with one event per change",
          "[engine][foundation]") {
  Instrument inst(48000.0, 256);
  drainEvents(inst);
  REQUIRE(inst.post(Command::setParam(Param::U4, 5)));
  REQUIRE(inst.post(Command::setParam(Param::U4, 5)));   // unchanged value: no second event
  REQUIRE(inst.post(Command::setParam(Param::Volume, 300)));   // clamped to 127
  inst.idle();
  std::vector<Event> ev;
  Event e;
  while (inst.pollEvent(e)) ev.push_back(e);
  int u4 = 0, vol = 0;
  for (const Event& x : ev) {
    if (x.type == EventType::ParamChanged && x.param == Param::U4) {
      ++u4;
      CHECK(x.value == 5);
      CHECK(x.source == Source::Panel);
    }
    if (x.type == EventType::ParamChanged && x.param == Param::Volume) {
      ++vol;
      CHECK(x.value == 127);
    }
  }
  CHECK(u4 == 1);
  CHECK(vol == 1);
}

TEST_CASE("Foundation: snapshot burst describes the complete state", "[engine][foundation]") {
  Instrument inst(48000.0, 256);
  drainEvents(inst);
  inst.post(Command::simple(CommandType::RequestSnapshot));
  inst.idle();
  Event e;
  int params = 0, names = 0;
  bool begin = false, end = false, panelName = false;
  while (inst.pollEvent(e)) {
    if (e.type == EventType::SnapshotBegin) begin = true;
    if (e.type == EventType::SnapshotEnd) end = true;
    if (e.type == EventType::ParamChanged && e.source == Source::Snapshot) ++params;
    if (e.type == EventType::SlotName) ++names;
    if (e.type == EventType::PanelName) panelName = true;
  }
  CHECK(begin);
  CHECK(end);
  CHECK(params == kNumParams);
  CHECK(names == kNumSlots);
  CHECK(panelName);
}

TEST_CASE("Foundation: commands posted while rendering apply at the first frame boundary after the block start",
          "[engine][foundation]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  render(*inst, 10, 10);                  // frame 0 at sample 0 has been processed
  REQUIRE(ta.framesApplied() == 1);
  inst->post(Command::setParam(Param::Tune, 70));
  // Block starting at sample 10: the command is stamped 10 and takes effect at B_1 = ceil(13*48000/5000) = 125.
  CHECK(ta.frameBoundary(1) == 125);
  render(*inst, 100, 100);                // samples 10..109: no boundary
  drainEvents(*inst);
  render(*inst, 20, 20);                  // samples 110..129: boundary at 125
  Event e;
  bool tune = false;
  while (inst->pollEvent(e))
    if (e.type == EventType::ParamChanged && e.param == Param::Tune && e.value == 70) tune = true;
  CHECK(tune);
}

TEST_CASE("Foundation: frame boundaries follow B_j = ceil(j*13*fs/5000)", "[engine][foundation]") {
  for (double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    const int64_t f = static_cast<int64_t>(fs);
    for (int64_t j : {int64_t{0}, int64_t{1}, int64_t{2}, int64_t{3}, int64_t{1000}, int64_t{23077}}) {
      const int64_t want = (j * 13 * f + 4999) / 5000;
      CHECK(ta.frameBoundary(j) == want);
    }
  }
}

TEST_CASE("Foundation: test registration is applied before prepare()", "[engine][foundation]") {
  auto inst = makeTestInstrument(48000.0, {{Param::U3, 8}});
  StateBlob blob;
  inst->saveState(blob);   // the S7 codec is not filled yet: only checks that the call is safe
  CHECK(inst->loadState(blob));
  TestAccess ta(*inst);
  CHECK(ta.hostRate() == 48000);
  CHECK(ta.voiceRate() == 192000);
}

TEST_CASE("Foundation: probe captures every tone at the voice rate", "[engine][foundation]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  ta.captureAll(Point::Tone, 4000);
  render(*inst, 1000, 64);
  for (int t = 0; t < 97; ++t) {
    const std::vector<double>& c = ta.captured(Point::Tone, t);
    REQUIRE(c.size() == 4000);
    for (double v : c) REQUIRE(std::fabs(v) <= 1.0 + 1e-12);
  }
  CHECK(test::pointInfo(Point::Tone).count == 97);
}
