// R-E1 event timing: AC-E1.2 for a note-only stream (the full stream with CCs and program changes is added
// by slice S8). The registration uses percussion, click, overdrive, tone and the rotary effect so the test
// guards block-size independence of the whole chain as the other slices fill in their blocks.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstring>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "vcx3/test_access.h"

using namespace vcx3;
using namespace vcx3test;
using test::TestAccess;

namespace {

std::vector<TimedMidi> noteStream() {
  std::vector<TimedMidi> m;
  auto on = [&](int64_t p, int note, int ch = 1) {
    m.push_back({p, {static_cast<uint8_t>(0x90 | (ch - 1)), static_cast<uint8_t>(note), 100}});
  };
  auto off = [&](int64_t p, int note, int ch = 1) {
    m.push_back({p, {static_cast<uint8_t>(0x80 | (ch - 1)), static_cast<uint8_t>(note), 0}});
  };
  on(0, 60);                                   // on the first boundary
  on(37, 64);
  on(125, 67);                                 // exactly on B_1 (48 kHz)
  off(126, 60);
  on(200, 72);
  off(240, 72);                                // on and off inside one frame: never latched
  on(1000, 48, 2);                             // channel 2 (upper ALL in Single)
  off(4321, 64);
  on(4321, 76);                                // same position as a note-off
  for (int i = 0; i < 24; ++i) on(6000 + i * 997, 36 + (i * 7) % 61);   // a run of notes across many frames
  for (int i = 0; i < 24; ++i) off(6500 + i * 997, 36 + (i * 7) % 61);
  m.push_back({30000, {0x90, 81, 100, 84, 100, 88, 100}});             // a running-status chord
  m.push_back({30001, {0xF8}});
  off(40000, 81);
  off(40000, 84);
  off(47999, 88);
  off(50000, 67);
  off(50000, 76);
  off(50001, 48, 2);
  std::stable_sort(m.begin(), m.end(), [](const TimedMidi& a, const TimedMidi& b) { return a.pos < b.pos; });
  return m;
}

std::vector<TimedCommand> keyboardStream() {
  return {
      {300, Command::keyboardNote(62, true)},
      {301, Command::keyboardNote(62, false)},   // same frame: never latched
      {2600, Command::keyboardNote(69, true)},
      {9001, Command::keyboardNote(69, false)},
  };
}

Stereo renderWith(double fs, int block) {
  auto inst = makeTestInstrument(fs, {{Param::U1, 6},
                                      {Param::U3, 8},
                                      {Param::U4, 5},
                                      {Param::U6, 3},
                                      {Param::U9, 2},
                                      {Param::P4, 1},
                                      {Param::PD, 30},
                                      {Param::KC, 90},
                                      {Param::OD, 40},
                                      {Param::BA, 80},
                                      {Param::TR, 50},
                                      {Param::RO, 1},
                                      {Param::RF, 1},
                                      {Param::Volume, 100},
                                      {Param::RotaryOutput, 1}});
  return renderStream(*inst, noteStream(), 60000, block, keyboardStream());
}

bool bitIdentical(const std::vector<float>& a, const std::vector<float>& b) {
  return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

}  // namespace

TEST_CASE("AC-E1.2 note-only stream: block sizes 1, 7, 64, 513, 8192 render bit-identically; 0 renders nothing",
          "[engine][timing]") {
  for (double fs : {48000.0, 44100.0}) {
    const Stereo ref = renderWith(fs, 64);
    REQUIRE(ref.L.size() == 60000);
    double energy = 0.0;
    for (float v : ref.L) energy += static_cast<double>(v) * v;
    CHECK(energy > 0.0);   // the stream sounds
    for (int block : {1, 7, 513, 8192}) {
      const Stereo s = renderWith(fs, block);
      INFO("fs " << fs << " block " << block);
      CHECK(bitIdentical(s.L, ref.L));
      CHECK(bitIdentical(s.R, ref.R));
    }
    // n = 0: render() is a no-op; nothing is rendered and the timeline does not move.
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    const Stereo z = renderStream(*inst, noteStream(), 60000, 0);
    CHECK(z.L.empty());
    CHECK(ta.hostPosition() == 0);
    CHECK(ta.framesApplied() == 0);
  }
}

TEST_CASE("R-E1 blocks larger than the prepared maximum are processed in chunks", "[engine][timing]") {
  auto a = makeTestInstrument(48000.0, {{Param::U3, 8}}, 16);
  auto b = makeTestInstrument(48000.0, {{Param::U3, 8}}, 4096);
  noteOn(*a, 60);
  noteOn(*b, 60);
  const Stereo sa = render(*a, 20000, 8192);
  const Stereo sb = render(*b, 20000, 8192);
  CHECK(bitIdentical(sa.L, sb.L));
  CHECK(bitIdentical(sa.R, sb.R));
}
