// R-E3 key scan and keying: AC-E3.1, AC-E3.2, AC-E3.3, plus the trigger rules the percussion and click
// slices build on. Frame boundaries are computed here from R-E1 (B_j = ceil(j*13*fs/5000)).
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;
using test::TestAccess;

namespace {

int64_t specBoundary(int64_t j, int64_t fs) { return (j * 13 * fs + 4999) / 5000; }
int64_t firstBoundaryAtOrAfter(int64_t pos, int64_t fs) {
  int64_t j = (pos * 5000) / (13 * fs);
  while (specBoundary(j, fs) < pos) ++j;
  while (j > 0 && specBoundary(j - 1, fs) >= pos) --j;
  return specBoundary(j, fs);
}

// 16' bus of key k (bus b holds keys 12(b-1)+1 .. 12b; bus 5 keys 49..61) and its tone (k - 1).
int bus16(int key) { return (key - 1) / 12 < 4 ? (key - 1) / 12 : 4; }

}  // namespace

TEST_CASE("AC-E3.1 note-ons latch at the first frame boundary at or after their offset", "[engine][keyscan]") {
  const int64_t fs = 48000;
  auto inst = makeTestInstrument(static_cast<double>(fs));
  TestAccess ta(*inst);
  // Five keys on the five 16' buses, note-ons spread over 10 ms (480 samples), some on a boundary.
  const int keys[5] = {1, 13, 25, 37, 49};
  const int64_t pos[5] = {0, 124, 125, 126, 479};
  const std::size_t n = 4 * 1000;
  for (int i = 0; i < 5; ++i) ta.capture(Point::Bus, bus16(keys[i]), n);
  for (int i = 0; i < 5; ++i) ta.capture(Point::Tone, keys[i] - 1, n);
  std::vector<TimedMidi> midi;
  for (int i = 0; i < 5; ++i) midi.push_back({pos[i], {0x90, static_cast<uint8_t>(noteOfKey(keys[i])), 100}});
  renderStream(*inst, midi, 1000, 64);
  for (int i = 0; i < 5; ++i) {
    const std::vector<double>& bus = ta.captured(Point::Bus, bus16(keys[i]));
    const std::vector<double>& tone = ta.captured(Point::Tone, keys[i] - 1);
    const int64_t want = 4 * firstBoundaryAtOrAfter(pos[i], fs);
    INFO("key " << keys[i] << " note-on at " << pos[i] << ", expected onset at voice sample " << want);
    // Instantaneous onset: exactly zero before the boundary, exactly 0.25 V x the tone from it on.
    for (int64_t s = 0; s < want; ++s) REQUIRE(bus[static_cast<std::size_t>(s)] == 0.0);
    for (std::size_t s = static_cast<std::size_t>(want); s < n; ++s) REQUIRE(bus[s] == 0.25 * tone[s]);
    CHECK(peak(bus, static_cast<std::size_t>(want), 400) > 0.2);
  }

  // Instantaneous release at the boundary after each note-off.
  ta.clearCaptures();
  for (int i = 0; i < 5; ++i) ta.capture(Point::Bus, bus16(keys[i]), n);
  for (int i = 0; i < 5; ++i) ta.capture(Point::Tone, keys[i] - 1, n);
  const int64_t base = ta.hostPosition();   // 1000
  const int64_t off[5] = {1000, 1100, 1125, 1250, 1300};
  midi.clear();
  for (int i = 0; i < 5; ++i) midi.push_back({off[i], {0x80, static_cast<uint8_t>(noteOfKey(keys[i])), 0}});
  renderStream(*inst, midi, 1000, 7);
  for (int i = 0; i < 5; ++i) {
    const std::vector<double>& bus = ta.captured(Point::Bus, bus16(keys[i]));
    const std::vector<double>& tone = ta.captured(Point::Tone, keys[i] - 1);
    const int64_t rel = 4 * (firstBoundaryAtOrAfter(off[i], fs) - base);
    INFO("key " << keys[i] << " note-off at " << off[i]);
    for (int64_t s = 0; s < rel; ++s) REQUIRE(bus[static_cast<std::size_t>(s)] == 0.25 * tone[static_cast<std::size_t>(s)]);
    for (std::size_t s = static_cast<std::size_t>(rel); s < n; ++s) REQUIRE(bus[s] == 0.0);
  }

  // Frame boundaries are 2.6 ms apart +- 1 sample at every supported rate.
  for (int64_t rate : {44100, 48000, 96000, 192000}) {
    auto other = makeTestInstrument(static_cast<double>(rate));
    TestAccess t2(*other);
    for (int64_t j = 0; j < 2000; ++j) {
      const int64_t d = t2.frameBoundary(j + 1) - t2.frameBoundary(j);
      REQUIRE(std::fabs(static_cast<double>(d) - 0.0026 * static_cast<double>(rate)) <= 1.0);
      REQUIRE(t2.frameBoundary(j) == specBoundary(j, rate));
    }
  }
}

TEST_CASE("AC-E3.1 frame boundaries do not drift over 60 s", "[engine][keyscan]") {
  const int64_t fs = 44100;   // 114.66 samples per frame: the rounding of B_j matters
  auto inst = makeTestInstrument(static_cast<double>(fs));
  TestAccess ta(*inst);
  const int64_t sixty = 60 * fs;
  ta.renderDiscard(sixty, 4096);
  // Every boundary B_j <= 60 s has been processed, and no other.
  int64_t frames = 0;
  while (specBoundary(frames, fs) < sixty) ++frames;
  CHECK(ta.framesApplied() == frames);
  // A note-on just after 60 s latches exactly at the boundary given by the formula.
  const int64_t p = sixty + 37;
  const int64_t want = firstBoundaryAtOrAfter(p, fs);
  CHECK(std::fabs(static_cast<double>(want - specBoundary(frames - 1, fs)) - 0.0026 * 44100.0 * 2) <= 2.0);
  ta.capture(Point::Bus, 0, 4 * 400);
  ta.capture(Point::Tone, 0, 4 * 400);
  noteOn(*inst, noteOfKey(1), 37);
  render(*inst, 400, 400);
  const std::vector<double>& bus = ta.captured(Point::Bus, 0);
  const std::vector<double>& tone = ta.captured(Point::Tone, 0);
  const std::size_t onset = static_cast<std::size_t>(4 * (want - sixty));
  for (std::size_t s = 0; s < onset; ++s) REQUIRE(bus[s] == 0.0);
  for (std::size_t s = onset; s < bus.size(); ++s) REQUIRE(bus[s] == 0.25 * tone[s]);
}

TEST_CASE("AC-E3.2 a note-on and its note-off inside one frame never latch", "[engine][keyscan]") {
  auto inst = makeTestInstrument(48000.0, {{Param::KC, 127}, {Param::P4, 1}, {Param::U4, 8}});
  TestAccess ta(*inst);
  ta.captureAll(Point::Bus, 4 * 2000);
  // Pairs inside frame 1 (1..125), across no boundary; inside frame 2 (126..250); a chord inside frame 4.
  const std::vector<TimedMidi> midi = {
      {10, {0x90, 60, 100}},  {100, {0x80, 60, 0}},     // both take effect at B_1 = 125
      {126, {0x90, 72, 100}}, {250, {0x90, 72, 0}},     // note-on, then note-on velocity 0, both at B_2 = 250
      {376, {0x90, 40, 1}},   {377, {0x90, 41, 127}},   {499, {0x80, 40, 0}}, {500, {0x80, 41, 0}},
  };
  renderStream(*inst, midi, 2000, 64);
  for (int b = 0; b < 45; ++b) {
    const std::vector<double>& c = ta.captured(Point::Bus, b);
    for (double v : c) REQUIRE(v == 0.0);
  }
  CHECK(ta.anyKeyTriggers() == 0);    // no percussion trigger
  CHECK(ta.keyDownTriggers() == 0);   // no click
  for (int k = 1; k <= 61; ++k) CHECK_FALSE(ta.keyLatched(0, k));
}

TEST_CASE("AC-E3.3 the same key from two sources is released after both note-offs", "[engine][keyscan]") {
  auto check = [](bool keyboardSecond) {
    auto inst = makeTestInstrument(48000.0);
    TestAccess ta(*inst);
    const int key = 25, note = noteOfKey(key);
    noteOn(*inst, note, 0, 1);
    if (keyboardSecond) inst->post(Command::keyboardNote(note, true));
    else noteOn(*inst, note, 0, 2);
    render(*inst, 200, 50);                 // latched at B_0 = 0
    REQUIRE(ta.keyLatched(0, key));
    REQUIRE(ta.keyDownTriggers() == 1);
    noteOff(*inst, note, 0, 1);             // the first source releases
    render(*inst, 400, 50);
    CHECK(ta.keyLatched(0, key));           // still down: the other source holds it
    CHECK(ta.keyDownTriggers() == 1);       // no retrigger, no second click
    if (keyboardSecond) inst->post(Command::keyboardNote(note, false));
    else noteOff(*inst, note, 0, 2);
    render(*inst, 400, 50);
    CHECK_FALSE(ta.keyLatched(0, key));
  };
  SECTION("MIDI channel 1 and MIDI channel 2") { check(false); }
  SECTION("MIDI channel 1 and the computer keyboard") { check(true); }
}

TEST_CASE("R-E3 a repeated note-on from one source is one hold; its first note-off releases", "[engine][keyscan]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  noteOn(*inst, 60, 0, 1);
  noteOn(*inst, 60, 10, 1);
  render(*inst, 300, 64);
  REQUIRE(ta.keyLatched(0, 25));
  noteOff(*inst, 60, 0, 1);
  render(*inst, 300, 64);
  CHECK_FALSE(ta.keyLatched(0, 25));
}

TEST_CASE("R-E3 triggers: any-key (upper, first key) and key-down (any newly latched key)", "[engine][keyscan]") {
  auto inst = makeTestInstrument(48000.0, {{Param::Mode, 1}, {Param::UpperChannel, 1}, {Param::LowerChannel, 2}});
  TestAccess ta(*inst);
  // Two keys inside one frame: they latch together, one key-down trigger, one any-key trigger.
  noteOn(*inst, 60, 5, 1);
  noteOn(*inst, 64, 50, 1);
  render(*inst, 250, 25);
  CHECK(ta.anyKeyTriggers() == 1);
  CHECK(ta.keyDownTriggers() == 1);
  const int64_t firstFrame = ta.lastKeyDownTriggerFrame();
  CHECK(firstFrame == 1);
  CHECK(ta.lastAnyKeyTriggerFrame() == 1);
  // Legato: another key while one is held: key-down trigger, no any-key trigger.
  noteOn(*inst, 67, 0, 1);
  render(*inst, 250, 25);
  CHECK(ta.anyKeyTriggers() == 1);
  CHECK(ta.keyDownTriggers() == 2);
  // A lower-manual key fires the key-down trigger but not the any-key trigger.
  noteOn(*inst, 48, 0, 2);
  render(*inst, 250, 25);
  CHECK(ta.keyLatched(1, 13));
  CHECK(ta.keyDownTriggers() == 3);
  CHECK(ta.anyKeyTriggers() == 1);
  // Release all upper keys; after a frame with none latched the next key fires the any-key trigger again.
  noteOff(*inst, 60, 0, 1);
  noteOff(*inst, 64, 0, 1);
  noteOff(*inst, 67, 0, 1);
  render(*inst, 250, 25);
  noteOn(*inst, 72, 0, 1);
  render(*inst, 250, 25);
  CHECK(ta.anyKeyTriggers() == 2);
  // Releases never fire a trigger.
  const int64_t kd = ta.keyDownTriggers();
  noteOff(*inst, 72, 0, 1);
  render(*inst, 250, 25);
  CHECK(ta.keyDownTriggers() == kd);
}

TEST_CASE("R-E3 forced key states from a given frame (test interface)", "[engine][keyscan]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  ta.forceKeys(0, (uint64_t{1} << 24) | (uint64_t{1} << 0), 3);   // keys 25 and 1 from frame 3
  ta.capture(Point::Bus, bus16(25), 4 * 1000);
  render(*inst, 1000, 64);
  CHECK(ta.keyLatched(0, 25));
  CHECK(ta.keyLatched(0, 1));
  const std::vector<double>& bus = ta.captured(Point::Bus, bus16(25));
  CHECK(firstAbove(bus, 0.0) == 4 * ta.frameBoundary(3));
  ta.releaseForcedKeys(0, ta.framesApplied());
  render(*inst, 200, 64);
  CHECK_FALSE(ta.keyLatched(0, 25));
}
