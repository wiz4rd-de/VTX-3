// R-M2 stream robustness (AC-M2.1) and the note part of R-M1 (routing, note range, velocity 0, note-off on
// whichever manual). The controller/program-change rows of R-M1 (AC-M1.x) are tested by slice S6.
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "common/harness.h"
#include "vcx3/test_access.h"

using namespace vcx3;
using namespace vcx3test;
using test::TestAccess;

namespace {
void sendBytes(Instrument& inst, std::vector<uint8_t> b, int offset = 0) {
  inst.midi(b.data(), static_cast<int>(b.size()), offset);
}
int keyOf(int note) { return note - 35; }
}  // namespace

TEST_CASE("AC-M2.1 running-status notes with interleaved F8 all play", "[engine][midi]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  // Note-on 36, then running status 40, 43, 48, 60, 96 with timing clocks between every byte.
  sendBytes(*inst, {0x90, 0xF8, 36, 0xF8, 100, 0xF8, 40, 0xF8, 90, 43, 0xF8, 80, 0xF8, 48, 70, 60, 0xF8, 1, 96, 127, 0xF8});
  render(*inst, 300, 64);
  for (int note : {36, 40, 43, 48, 60, 96}) {
    INFO("note " << note);
    CHECK(ta.keyLatched(0, keyOf(note)));
  }
  int down = 0;
  for (int k = 1; k <= 61; ++k) down += ta.keyLatched(0, k) ? 1 : 0;
  CHECK(down == 6);
  // Running-status note-offs (velocity 0) with realtime bytes interleaved release them all.
  sendBytes(*inst, {0x90, 36, 0, 0xFE, 40, 0, 0xFA, 43, 0, 48, 0xF8, 0, 60, 0, 0xFF, 96, 0});
  render(*inst, 300, 64);
  for (int k = 1; k <= 61; ++k) CHECK_FALSE(ta.keyLatched(0, k));
}

TEST_CASE("R-M2 SysEx of any length is skipped; system common data bytes do not play", "[engine][midi]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  std::vector<uint8_t> b = {0xF0};
  for (int i = 0; i < 300; ++i) b.push_back(static_cast<uint8_t>(i % 2 ? 60 : 0x10));   // looks like note data
  b.push_back(0xF8);   // realtime inside SysEx
  b.push_back(0xF7);
  b.insert(b.end(), {0xF2, 61, 62});   // song position pointer: two data bytes
  b.insert(b.end(), {0xF3, 63});       // song select: one data byte
  b.insert(b.end(), {64, 100});        // stray data (no running status after system common): ignored
  b.insert(b.end(), {0x90, 65, 100});  // a real note
  sendBytes(*inst, b);
  render(*inst, 300, 64);
  for (int k = 1; k <= 61; ++k) CHECK(ta.keyLatched(0, k) == (k == keyOf(65)));
  // A SysEx interrupted by a status byte ends there; that message is processed.
  sendBytes(*inst, {0xF0, 1, 2, 3, 0x90, 67, 100});
  render(*inst, 300, 64);
  CHECK(ta.keyLatched(0, keyOf(67)));
}

TEST_CASE("R-M2 a message split across midi() calls completes in the second call", "[engine][midi]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  sendBytes(*inst, {0x91, 70});
  render(*inst, 1, 1);
  sendBytes(*inst, {100});
  render(*inst, 300, 64);
  CHECK(ta.keyLatched(0, keyOf(70)));
}

TEST_CASE("R-M1 notes 36..96 only; velocity is ignored; velocity 0 is a note-off", "[engine][midi]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  noteOn(*inst, 35, 0);
  noteOn(*inst, 97, 0);
  noteOn(*inst, 36, 0, 1, 1);
  noteOn(*inst, 96, 0, 1, 127);
  render(*inst, 300, 64);
  int down = 0;
  for (int k = 1; k <= 61; ++k) down += ta.keyLatched(0, k) ? 1 : 0;
  CHECK(down == 2);
  CHECK(ta.keyLatched(0, 1));
  CHECK(ta.keyLatched(0, 61));
  noteOn(*inst, 36, 0, 1, 0);   // velocity 0
  noteOff(*inst, 97, 0);        // ignored
  render(*inst, 300, 64);
  CHECK_FALSE(ta.keyLatched(0, 1));
  CHECK(ta.keyLatched(0, 61));
}

TEST_CASE("R-M1 routing: Single mode upper channel ALL or one channel", "[engine][midi]") {
  SECTION("ALL") {
    auto inst = makeTestInstrument(48000.0);
    TestAccess ta(*inst);
    noteOn(*inst, 60, 0, 1);
    noteOn(*inst, 62, 0, 3);
    noteOn(*inst, 64, 0, 16);
    render(*inst, 300, 64);
    CHECK(ta.keyLatched(0, keyOf(60)));
    CHECK(ta.keyLatched(0, keyOf(62)));
    CHECK(ta.keyLatched(0, keyOf(64)));
  }
  SECTION("channel 3; Single mode ignores the lower channel") {
    auto inst = makeTestInstrument(48000.0, {{Param::UpperChannel, 3}, {Param::LowerChannel, 1}});
    TestAccess ta(*inst);
    noteOn(*inst, 60, 0, 1);
    noteOn(*inst, 62, 0, 3);
    render(*inst, 300, 64);
    CHECK_FALSE(ta.keyLatched(0, keyOf(60)));
    CHECK_FALSE(ta.keyLatched(1, keyOf(60)));
    CHECK(ta.keyLatched(0, keyOf(62)));
  }
}

TEST_CASE("R-M1 routing: Dual mode lower channel goes to the lower manual", "[engine][midi]") {
  SECTION("upper ALL, lower 2") {
    auto inst = makeTestInstrument(48000.0, {{Param::Mode, 1}});
    TestAccess ta(*inst);
    noteOn(*inst, 60, 0, 1);
    noteOn(*inst, 62, 0, 2);
    render(*inst, 300, 64);
    CHECK(ta.keyLatched(0, keyOf(60)));
    CHECK_FALSE(ta.keyLatched(1, keyOf(60)));
    CHECK(ta.keyLatched(1, keyOf(62)));
    CHECK_FALSE(ta.keyLatched(0, keyOf(62)));
  }
  SECTION("upper 2, lower 2: channel 2 -> lower, channel 1 -> nothing") {
    auto inst = makeTestInstrument(48000.0, {{Param::Mode, 1}, {Param::UpperChannel, 2}, {Param::LowerChannel, 2}});
    TestAccess ta(*inst);
    noteOn(*inst, 60, 0, 1);
    noteOn(*inst, 62, 0, 2);
    render(*inst, 300, 64);
    CHECK_FALSE(ta.keyLatched(0, keyOf(60)));
    CHECK_FALSE(ta.keyLatched(1, keyOf(60)));
    CHECK(ta.keyLatched(1, keyOf(62)));
    CHECK_FALSE(ta.keyLatched(0, keyOf(62)));
  }
}

TEST_CASE("R-M1 a note-off releases its channel's hold on whichever manual holds it", "[engine][midi]") {
  // Single, lower channel 2: a channel-2 key is held on the upper manual; after Single -> Dual its note-off
  // still releases it there (SPEC §8).
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  noteOn(*inst, 60, 0, 2);
  render(*inst, 300, 64);
  REQUIRE(ta.keyLatched(0, keyOf(60)));
  inst->post(Command::setParam(Param::Mode, 1));
  render(*inst, 300, 64);
  CHECK(ta.keyLatched(0, keyOf(60)));        // stays on the upper manual
  CHECK_FALSE(ta.keyLatched(1, keyOf(60)));
  noteOff(*inst, 60, 0, 2);
  render(*inst, 300, 64);
  CHECK_FALSE(ta.keyLatched(0, keyOf(60)));
  // A new channel-2 note-on now goes to the lower manual.
  noteOn(*inst, 60, 0, 2);
  render(*inst, 300, 64);
  CHECK(ta.keyLatched(1, keyOf(60)));
}

TEST_CASE("R-M1 receive-channel change releases MIDI holds; keyboard holds stay", "[engine][midi]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  noteOn(*inst, 60, 0, 1);
  inst->post(Command::keyboardNote(64, true));
  render(*inst, 300, 64);
  REQUIRE(ta.keyLatched(0, keyOf(60)));
  REQUIRE(ta.keyLatched(0, keyOf(64)));
  inst->post(Command::setParam(Param::UpperChannel, 5));
  render(*inst, 300, 64);
  CHECK_FALSE(ta.keyLatched(0, keyOf(60)));
  CHECK(ta.keyLatched(0, keyOf(64)));
  // A MIDI input disappearing (ReleaseMidiKeys) and the editor closing (ReleaseKeyboardKeys).
  noteOn(*inst, 62, 0, 5);
  render(*inst, 300, 64);
  REQUIRE(ta.keyLatched(0, keyOf(62)));
  inst->post(Command::simple(CommandType::ReleaseMidiKeys));
  render(*inst, 300, 64);
  CHECK_FALSE(ta.keyLatched(0, keyOf(62)));
  CHECK(ta.keyLatched(0, keyOf(64)));
  inst->post(Command::simple(CommandType::ReleaseKeyboardKeys));
  render(*inst, 300, 64);
  CHECK_FALSE(ta.keyLatched(0, keyOf(64)));
}

TEST_CASE("R-E13 Dual -> Single releases every lower key at once (F-6)", "[engine][midi]") {
  auto inst = makeTestInstrument(48000.0, {{Param::Mode, 1}});
  TestAccess ta(*inst);
  noteOn(*inst, 60, 0, 2);
  noteOn(*inst, 72, 0, 1);
  render(*inst, 300, 64);
  REQUIRE(ta.keyLatched(1, keyOf(60)));
  inst->post(Command::setParam(Param::Mode, 0));
  render(*inst, 300, 64);
  CHECK_FALSE(ta.keyLatched(1, keyOf(60)));
  CHECK(ta.keyLatched(0, keyOf(72)));
  inst->post(Command::setParam(Param::Mode, 1));   // Single -> Dual: the lower manual starts with no keys down
  render(*inst, 300, 64);
  CHECK_FALSE(ta.keyLatched(1, keyOf(60)));
  CHECK(ta.keyLatched(0, keyOf(72)));
}
