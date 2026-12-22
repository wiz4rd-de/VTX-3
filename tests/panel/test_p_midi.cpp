// R-M1 receive: channel routing, the controller / program-change table, CC64, CC120/CC123 and
// receive-channel releases (AC-M1.1 ... AC-M1.7).
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "test_p_common.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3ptest;
using vtx3test::controlChange;
using vtx3test::noteOff;
using vtx3test::noteOn;
using vtx3test::programChange;

namespace {

int keyOf(int note) { return note - 35; }

std::vector<Event> cc(Instrument& inst, int number, int value, int channel = 1) {
  controlChange(inst, number, value, 0, channel);
  renderFrames(inst, 2);
  return events(inst);
}

void set(Instrument& inst, Param p, int v) { applyRender(inst, {Command::setParam(p, v, Source::Panel)}, 2); }

// round(v * 8 / 127) computed independently of the core.
int drawbarLaw(int v) {
  const double x = v * 8.0 / 127.0;
  return static_cast<int>(x + 0.5);
}

}  // namespace

TEST_CASE("AC-M1.1 Single: upper channel ALL receives channels 1 and 3; channel 3 receives only 3", "[panel][midi]") {
  auto inst = firstRun();
  test::TestAccess ta(*inst);
  noteOn(*inst, 60, 0, 1);
  noteOn(*inst, 64, 0, 3);
  renderFrames(*inst);
  CHECK(ta.keyLatched(0, keyOf(60)));
  CHECK(ta.keyLatched(0, keyOf(64)));
  const vtx3test::Stereo both = vtx3test::render(*inst, 2000);
  bool sound = false;
  for (float x : both.L) sound = sound || x != 0.0f;
  CHECK(sound);

  set(*inst, Param::UpperChannel, 3);   // also releases every MIDI hold (R-M1)
  CHECK_FALSE(ta.keyLatched(0, keyOf(60)));
  CHECK_FALSE(ta.keyLatched(0, keyOf(64)));
  noteOn(*inst, 62, 0, 1);
  noteOn(*inst, 65, 0, 3);
  renderFrames(*inst);
  CHECK_FALSE(ta.keyLatched(0, keyOf(62)));
  CHECK(ta.keyLatched(0, keyOf(65)));
  CHECK_FALSE(ta.keyLatched(1, keyOf(62)));
}

TEST_CASE("AC-M1.2 Dual: lower channel to the lower manual; equal channels give the lower manual", "[panel][midi]") {
  auto inst = firstRun();
  test::TestAccess ta(*inst);
  set(*inst, Param::Mode, 1);
  noteOn(*inst, 60, 0, 1);
  noteOn(*inst, 62, 0, 2);
  renderFrames(*inst);
  CHECK(ta.keyLatched(0, keyOf(60)));
  CHECK_FALSE(ta.keyLatched(1, keyOf(60)));
  CHECK(ta.keyLatched(1, keyOf(62)));
  CHECK_FALSE(ta.keyLatched(0, keyOf(62)));

  set(*inst, Param::UpperChannel, 2);   // upper 2, lower 2
  noteOn(*inst, 64, 0, 2);
  noteOn(*inst, 65, 0, 1);
  renderFrames(*inst);
  CHECK(ta.keyLatched(1, keyOf(64)));
  CHECK_FALSE(ta.keyLatched(0, keyOf(64)));
  CHECK_FALSE(ta.keyLatched(0, keyOf(65)));
  CHECK_FALSE(ta.keyLatched(1, keyOf(65)));
}

TEST_CASE("AC-M1.3 each R-M1 controller row has its effect", "[panel][midi]") {
  auto inst = firstRun();
  SECTION("drawbars CC16-24 and CC70-78: round(v x 8 / 127)") {
    cc(*inst, 16, 127);
    cc(*inst, 18, 64);
    CoreState s = stateOf(*inst);
    CHECK(s.get(Param::U1) == 8);
    CHECK(s.get(Param::U3) == 4);
    for (int i = 0; i < 9; ++i) {
      for (int v : {0, 7, 8, 15, 16, 63, 64, 100, 111, 112, 127}) {
        cc(*inst, 16 + i, v);
        cc(*inst, 70 + i, 127 - v);
        s = stateOf(*inst);
        INFO("footage " << i << " v " << v);
        CHECK(s.get(upperDrawbar(i)) == drawbarLaw(v));
        CHECK(s.get(lowerDrawbar(i)) == drawbarLaw(127 - v));
      }
    }
  }
  SECTION("selectors CC80/CC81") {
    cc(*inst, 80, 70);
    CHECK(stateOf(*inst).get(Param::US) == 2);   // II
    const int table[][2] = {{0, 0}, {31, 0}, {32, 1}, {63, 1}, {64, 2}, {95, 2}, {96, 3}, {127, 3}};
    for (const auto& t : table) {
      cc(*inst, 80, t[0]);
      cc(*inst, 81, t[0]);
      INFO(t[0]);
      CHECK(stateOf(*inst).get(Param::US) == t[1]);
      CHECK(stateOf(*inst).get(Param::LS) == t[1]);
    }
  }
  SECTION("switches CC82, CC83, CC90 (>= 64 on) and CC1 (>= 64 FAST)") {
    const struct { int cc; Param p; } sw[] = {{82, Param::P4}, {83, Param::P3}, {90, Param::RO}, {1, Param::RF}};
    for (const auto& x : sw) {
      cc(*inst, x.cc, 64);
      CHECK(stateOf(*inst).get(x.p) == 1);
      cc(*inst, x.cc, 63);
      CHECK(stateOf(*inst).get(x.p) == 0);
      cc(*inst, x.cc, 127);
      CHECK(stateOf(*inst).get(x.p) == 1);
      cc(*inst, x.cc, 0);
      CHECK(stateOf(*inst).get(x.p) == 0);
    }
  }
  SECTION("knobs CC84-89 and volume CC7 take the value") {
    const struct { int cc; Param p; } kn[] = {{84, Param::PV}, {85, Param::PD}, {86, Param::KC}, {87, Param::OD},
                                              {88, Param::BA}, {89, Param::TR}, {7, Param::Volume}};
    for (const auto& x : kn) {
      for (int v : {0, 1, 63, 64, 126, 127}) {
        cc(*inst, x.cc, v);
        INFO(x.cc << " " << v);
        CHECK(stateOf(*inst).get(x.p) == v);
      }
    }
  }
  SECTION("CC11 expression (not saved, reported as a change)") {
    std::vector<Event> ev = cc(*inst, 11, 50);
    REQUIRE(lastParam(ev, Param::Expression) != nullptr);
    CHECK(lastParam(ev, Param::Expression)->value == 50);
    CHECK(lastParam(ev, Param::Expression)->source == Source::Midi);
    CHECK(countType(ev, EventType::EditedChanged) == 0);
    ev = cc(*inst, 11, 50);
    CHECK(countParam(ev, Param::Expression) == 0);
  }
  SECTION("notes 35 and 97 ignored; velocity 1 and 127 render identically") {
    test::TestAccess ta(*inst);
    noteOn(*inst, 35);
    noteOn(*inst, 97);
    renderFrames(*inst);
    for (int k = 1; k <= 61; ++k) CHECK_FALSE(ta.keyLatched(0, k));
    auto a = firstRun();
    auto b = firstRun();
    noteOn(*a, 60, 0, 1, 1);
    noteOn(*b, 60, 0, 1, 127);
    const vtx3test::Stereo ra = vtx3test::render(*a, 4800);
    const vtx3test::Stereo rb = vtx3test::render(*b, 4800);
    CHECK(ra.L == rb.L);
    CHECK(ra.R == rb.R);
    bool sound = false;
    for (float x : ra.L) sound = sound || x != 0.0f;
    CHECK(sound);
  }
  SECTION("an unlisted CC, pitch bend, aftertouch and a 30-byte SysEx change nothing") {
    renderFrames(*inst);
    events(*inst);
    const std::vector<uint8_t> before = blobOf(*inst);
    test::TestAccess ta(*inst);
    std::vector<uint8_t> bytes = {0xB0, 2, 100, 0xB0, 91, 127, 0xB0, 121, 127, 0xB0, 127, 3, 0xB0, 65, 127,
                                  0xE0, 0x00, 0x7F, 0xD0, 100, 0xA0, 60, 100, 0xF8};
    std::vector<uint8_t> sysex = {0xF0};
    for (int i = 0; i < 28; ++i) sysex.push_back(static_cast<uint8_t>(i == 0 ? 0x42 : (16 + i) & 0x7F));
    sysex.push_back(0xF7);
    REQUIRE(sysex.size() == 30);
    bytes.insert(bytes.end(), sysex.begin(), sysex.end());
    inst->midi(bytes.data(), static_cast<int>(bytes.size()), 0);
    renderFrames(*inst);
    const std::vector<Event> ev = events(*inst);
    CHECK(countType(ev, EventType::ParamChanged) == 0);
    CHECK(countType(ev, EventType::EditedChanged) == 0);
    CHECK(blobOf(*inst) == before);
    for (int k = 1; k <= 61; ++k) CHECK_FALSE(ta.keyLatched(0, k));
  }
  SECTION("messages on no accepted channel are ignored") {
    set(*inst, Param::UpperChannel, 3);
    events(*inst);
    cc(*inst, 16, 0, 1);
    programChange(*inst, 5, 0, 1);
    renderFrames(*inst);
    CHECK(stateOf(*inst).get(Param::U1) == 8);
    CHECK(stateOf(*inst).currentSlot == 1);
    cc(*inst, 16, 0, 3);
    CHECK(stateOf(*inst).get(Param::U1) == 0);
  }
  SECTION("CCs on the lower channel (Dual) follow the same table") {
    set(*inst, Param::Mode, 1);
    cc(*inst, 70, 0, 2);
    cc(*inst, 16, 0, 2);
    CHECK(stateOf(*inst).get(Param::L1) == 0);
    CHECK(stateOf(*inst).get(Param::U1) == 0);
  }
}

TEST_CASE("AC-M1.4 CC64 toggles on each rise to >= 64; CC1 sets SLOW/FAST", "[panel][midi]") {
  auto inst = firstRun();
  REQUIRE(stateOf(*inst).get(Param::RF) == 0);
  const int expect[] = {0, 1, 1, 0};
  const int values[] = {0, 127, 0, 127};
  for (int i = 0; i < 4; ++i) {
    cc(*inst, 64, values[i]);
    INFO("step " << i);
    CHECK(stateOf(*inst).get(Param::RF) == expect[i]);
  }
  cc(*inst, 1, 100);
  CHECK(stateOf(*inst).get(Param::RF) == 1);
  cc(*inst, 1, 10);
  CHECK(stateOf(*inst).get(Param::RF) == 0);

  // One last-CC64 value for all channels: a rise on channel 1 then 127 on channel 2 toggles once.
  cc(*inst, 64, 0, 1);
  cc(*inst, 64, 127, 1);
  CHECK(stateOf(*inst).get(Param::RF) == 1);
  cc(*inst, 64, 127, 2);
  CHECK(stateOf(*inst).get(Param::RF) == 1);
  cc(*inst, 64, 63, 2);
  cc(*inst, 64, 64, 1);
  CHECK(stateOf(*inst).get(Param::RF) == 0);
  // prepare() resets the last value to 0: 127 held across prepare toggles again.
  inst->prepare(48000.0, 512);
  events(*inst);
  cc(*inst, 64, 127, 1);
  CHECK(stateOf(*inst).get(Param::RF) == 1);
  // CC64 is an external registration change: EDITED, slot unchanged (R-S2).
  CHECK(stateOf(*inst).edited == 1);
  CHECK(stateOf(*inst).currentSlot == 1);
}

TEST_CASE("AC-M1.5 CC123 / CC120 and a receive-channel change release MIDI-held keys only", "[panel][midi]") {
  auto inst = firstRun();
  test::TestAccess ta(*inst);
  noteOn(*inst, 60, 0, 1);
  inst->post(Command::keyboardNote(64, true));
  renderFrames(*inst);
  REQUIRE(ta.keyLatched(0, keyOf(60)));
  REQUIRE(ta.keyLatched(0, keyOf(64)));
  // CC123 inside a frame: released at the next frame boundary, not before.
  const int64_t pos = ta.hostPosition();
  int64_t j = 0;
  while (ta.frameBoundary(j) <= pos + 10) ++j;
  const int64_t next = ta.frameBoundary(j);
  controlChange(*inst, 123, 0, 10, 1);
  vtx3test::render(*inst, next - pos, 64);   // up to, not including, the boundary
  CHECK(ta.keyLatched(0, keyOf(60)));
  vtx3test::render(*inst, 1, 1);             // the boundary
  CHECK_FALSE(ta.keyLatched(0, keyOf(60)));
  CHECK(ta.keyLatched(0, keyOf(64)));

  noteOn(*inst, 62, 0, 5);
  renderFrames(*inst);
  REQUIRE(ta.keyLatched(0, keyOf(62)));
  cc(*inst, 120, 0, 5);
  CHECK_FALSE(ta.keyLatched(0, keyOf(62)));
  CHECK(ta.keyLatched(0, keyOf(64)));

  noteOn(*inst, 65, 0, 1);
  renderFrames(*inst);
  REQUIRE(ta.keyLatched(0, keyOf(65)));
  set(*inst, Param::LowerChannel, 9);   // a receive-channel change
  CHECK_FALSE(ta.keyLatched(0, keyOf(65)));
  CHECK(ta.keyLatched(0, keyOf(64)));
  set(*inst, Param::LowerChannel, 9);   // unchanged: no change, nothing released
  noteOn(*inst, 66, 0, 1);
  renderFrames(*inst);
  set(*inst, Param::LowerChannel, 9);
  CHECK(ta.keyLatched(0, keyOf(66)));

  // Dual: CC123 on the lower channel releases the lower manual's MIDI keys only.
  set(*inst, Param::Mode, 1);
  noteOn(*inst, 67, 0, 9);
  renderFrames(*inst);
  REQUIRE(ta.keyLatched(1, keyOf(67)));
  cc(*inst, 123, 0, 9);
  CHECK_FALSE(ta.keyLatched(1, keyOf(67)));
  CHECK(ta.keyLatched(0, keyOf(66)));
  CHECK(ta.keyLatched(0, keyOf(64)));
}

TEST_CASE("AC-M1.6 program change 5 selects slot 6; 64 is ignored", "[panel][midi]") {
  auto inst = firstRun();
  programChange(*inst, 5);
  renderFrames(*inst);
  CoreState s = stateOf(*inst);
  CHECK(s.currentSlot == 6);
  CHECK(nameOf(s.panel) == nameOf(s.bank[5]));
  CHECK(sameRegistration(s.panel, s.bank[5]));
  CHECK(s.edited == 0);
  programChange(*inst, 64);
  programChange(*inst, 127);
  renderFrames(*inst);
  CHECK(stateOf(*inst).currentSlot == 6);
  // A program change of the current slot reloads it (discarding edits, F-3).
  set(*inst, Param::U9, 3);
  REQUIRE(stateOf(*inst).edited == 1);
  programChange(*inst, 5);
  renderFrames(*inst);
  s = stateOf(*inst);
  CHECK(s.edited == 0);
  CHECK(sameRegistration(s.panel, s.bank[5]));
}

TEST_CASE("AC-M1.7 a key held from the lower channel in Single is released on the upper manual after Dual",
          "[panel][midi]") {
  auto inst = firstRun();
  test::TestAccess ta(*inst);
  REQUIRE(stateOf(*inst).get(Param::LowerChannel) == 2);
  noteOn(*inst, 60, 0, 2);
  renderFrames(*inst);
  REQUIRE(ta.keyLatched(0, keyOf(60)));
  set(*inst, Param::Mode, 1);
  CHECK(ta.keyLatched(0, keyOf(60)));
  CHECK_FALSE(ta.keyLatched(1, keyOf(60)));
  noteOff(*inst, 60, 0, 2);
  renderFrames(*inst);
  CHECK_FALSE(ta.keyLatched(0, keyOf(60)));
  CHECK_FALSE(ta.keyLatched(1, keyOf(60)));
}
