// R-E1 / R-E14 determinism at the instrument level:
//   AC-E1.2 (full stream): notes, every R-M1 controller (CC16-24, 70-78, 80-90, CC1, CC64, CC7, CC11, CC120,
//     CC123), program changes and posted commands at fixed absolute positions render bit-identically with
//     host block sizes 1, 7, 64, 513 and 8192; block size 0 renders nothing.
//   AC-E14.3: prepare() with a chord held releases the keys, keeps registration and settings, sets the rotor
//     phases to 0; afterwards every engine state value and the following render equal a new instance's, and
//     the next click burst repeats the session's first burst bit for bit.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "vcx3/command.h"
#include "vcx3/state.h"
#include "vcx3/state_codec.h"
#include "vcx3/test_access.h"

using namespace vcx3;
using namespace vcx3test;
using test::Point;
using test::TestAccess;

namespace {

bool bitIdentical(const std::vector<float>& a, const std::vector<float>& b) {
  return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

// --- AC-E1.2 full stream ---------------------------------------------------------------------------------

constexpr int64_t kStreamSamples = 150000;

std::vector<TimedMidi> fullMidiStream() {
  std::vector<TimedMidi> m;
  auto msg = [&](int64_t pos, std::vector<uint8_t> bytes) { m.push_back({pos, std::move(bytes)}); };
  auto on = [&](int64_t p, int note, int ch) { msg(p, {static_cast<uint8_t>(0x90 | (ch - 1)), static_cast<uint8_t>(note), 100}); };
  auto off = [&](int64_t p, int note, int ch) { msg(p, {static_cast<uint8_t>(0x80 | (ch - 1)), static_cast<uint8_t>(note), 0}); };
  auto cc = [&](int64_t p, int c, int v, int ch = 1) {
    msg(p, {static_cast<uint8_t>(0xB0 | (ch - 1)), static_cast<uint8_t>(c), static_cast<uint8_t>(v)});
  };
  // Notes on the upper (channel 1) and lower (channel 2) manuals, some on and off inside one frame.
  on(0, 60, 1);
  on(0, 48, 2);
  on(37, 64, 1);
  on(125, 67, 1);
  off(126, 60, 1);
  on(200, 72, 1);
  off(240, 72, 1);
  on(1000, 55, 2);
  msg(1500, {0x91, 59, 0});                                     // note-on velocity 0 on channel 2 = note-off
  for (int i = 0; i < 30; ++i) on(3000 + i * 2011, 36 + (i * 11) % 61, 1 + (i % 2));
  for (int i = 0; i < 30; ++i) off(4100 + i * 2011, 36 + (i * 11) % 61, 1 + (i % 2));
  msg(20000, {0x90, 81, 100, 84, 100, 88, 100});                // running-status chord
  msg(20001, {0xF8});                                           // realtime byte between messages
  msg(20002, {0xF0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,
              27, 28, 0xF7});                                    // 30-byte SysEx
  msg(20003, {0xE0, 0, 100});                                   // pitch bend: ignored
  // Every R-M1 controller, at varied positions and values (upper channel 1, lower channel 2).
  int64_t p = 5000;
  for (int c = 16; c <= 24; ++c, p += 1717) cc(p, c, (c * 23) % 128);
  for (int c = 70; c <= 78; ++c, p += 1301) cc(p, c, (c * 41) % 128, 2);
  const int knobs[][2] = {{80, 70}, {81, 100}, {82, 127}, {83, 64}, {84, 90}, {85, 20}, {86, 110},
                          {87, 50}, {88, 100}, {89, 30}, {90, 127}, {1, 100}, {7, 90}, {11, 100}};
  for (const auto& k : knobs) {
    cc(p, k[0], k[1]);
    p += 2003;
  }
  for (int v : {0, 127, 0, 127, 30, 90}) {                      // CC64 footswitch toggles
    cc(p, 64, v);
    p += 997;
  }
  cc(p, 1, 10);
  cc(p + 400, 11, 127);
  cc(p + 800, 2, 99);                                           // an unlisted controller: ignored
  on(90000, 62, 1);
  on(90000, 50, 2);
  cc(91000, 123, 0, 2);                                         // releases the lower manual's MIDI keys
  on(92000, 52, 2);
  cc(95000, 120, 0, 1);                                         // releases the upper manual's MIDI keys
  on(96000, 65, 1);
  // Program changes: slots 3 and 7, then 64 (ignored).
  msg(100000, {0xC0, 2});
  msg(110000, {0xC0, 6});
  msg(112000, {0xC0, 64});
  on(113000, 70, 1);
  off(140000, 70, 1);
  std::stable_sort(m.begin(), m.end(), [](const TimedMidi& a, const TimedMidi& b) { return a.pos < b.pos; });
  return m;
}

std::vector<TimedCommand> fullCommandStream() {
  NamedRegistration reg = initRegistration();
  reg.reg.field[index(Param::U2)] = 7;
  reg.reg.field[index(Param::OD)] = 90;
  reg.reg.field[index(Param::RO)] = 1;
  Command load = Command::simple(CommandType::LoadRegistration);
  load.payload.reg = reg;
  return {
      {300, Command::keyboardNote(62, true)},
      {301, Command::keyboardNote(62, false)},
      {2600, Command::keyboardNote(69, true)},
      {9001, Command::keyboardNote(69, false)},
      {12000, Command::setParam(Param::RotaryOutput, 0)},
      {18000, Command::setParam(Param::Tune, 80)},
      {26000, Command::setParam(Param::TrimDepthHigh, 160)},
      {30000, Command::setParam(Param::TrimDrawbarLaw, 25)},
      {41000, Command::simple(CommandType::KeyboardFootswitch)},
      {47000, Command::setParam(Param::Mode, 0)},                // Dual -> Single releases the lower keys
      {52000, Command::setParam(Param::Mode, 1)},
      {60000, Command::setParam(Param::RotaryOutput, 1)},
      {64000, Command::simple(CommandType::StoreHere, 12)},
      {70000, Command::simple(CommandType::SelectSlot, 5)},
      {76000, load},
      {82000, Command::simple(CommandType::ResetAllTrims)},
      {86000, Command::simple(CommandType::SelectSlot, 12)},
      {120000, Command::setParam(Param::TrimSlowLow, 150)},
      {125000, Command::simple(CommandType::ReleaseMidiKeys)},
      {130000, Command::setParam(Param::Volume, 127)},
  };
}

Stereo renderFull(double fs, int block) {
  auto inst = makeTestInstrument(fs, {{Param::Mode, 1}, {Param::U1, 6}, {Param::U3, 8}, {Param::U4, 5}, {Param::U6, 3},
                                      {Param::U9, 2}, {Param::L2, 4}, {Param::L3, 8}, {Param::P4, 1}, {Param::PD, 30},
                                      {Param::KC, 90}, {Param::OD, 40}, {Param::BA, 80}, {Param::TR, 50}, {Param::RO, 1},
                                      {Param::RF, 1}, {Param::Volume, 100}, {Param::RotaryOutput, 1},
                                      {Param::LowerChannel, 2}});
  return renderStream(*inst, fullMidiStream(), kStreamSamples, block, fullCommandStream());
}

// --- AC-E14.3 --------------------------------------------------------------------------------------------

const std::vector<ParamValue> kSession = {
    {Param::Mode, 1}, {Param::U1, 8}, {Param::U3, 8}, {Param::U5, 4}, {Param::L3, 8}, {Param::L4, 6}, {Param::P4, 1},
    {Param::P3, 1}, {Param::PD, 40}, {Param::KC, 100}, {Param::OD, 30}, {Param::BA, 80}, {Param::TR, 70},
    {Param::RO, 1}, {Param::RF, 1}, {Param::RotaryOutput, 1}, {Param::Tune, 70}, {Param::Volume, 110},
    {Param::TrimDepthLow, 140}, {Param::TrimAmDepth, 50}};

void chord(Instrument& inst, bool on) {
  for (int k : {13, 25, 29, 32}) (on ? noteOn(inst, noteOfKey(k), 0, 1) : noteOff(inst, noteOfKey(k), 0, 1));
  for (int k : {20, 27}) (on ? noteOn(inst, noteOfKey(k), 0, 2) : noteOff(inst, noteOfKey(k), 0, 2));
}

// Every engine state value, without the signal buffers between the stages (scratch that every render
// writes before it reads it, so prepare() leaves it alone).
std::vector<double> allState(const TestAccess& ta, std::vector<std::string>* names = nullptr) {
  std::vector<double> v;
  ta.forEachState([&](const char* name, double x) {
    if (std::strncmp(name, "buffer.", 7) == 0) return;
    v.push_back(x);
    if (names != nullptr) names->push_back(name);
  });
  return v;
}

bool sameBits(const std::vector<double>& a, const std::vector<double>& b) {
  return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(double)) == 0;
}

// The first state value whose bits differ, for the failure message.
std::string firstDifference(const TestAccess& ta, const TestAccess& tb) {
  std::vector<std::string> names;
  const std::vector<double> a = allState(ta, &names), b = allState(tb);
  if (a.size() != b.size()) return "different number of values";
  for (std::size_t i = 0; i < a.size(); ++i)
    if (std::memcmp(&a[i], &b[i], sizeof(double)) != 0)
      return names[i] + " " + std::to_string(a[i]) + " vs " + std::to_string(b[i]);
  return "none";
}

// The first click burst in a capture of the click term: gate-length samples from its first nonzero sample.
std::vector<double> firstBurst(const std::vector<double>& click, std::size_t gate) {
  std::size_t i = 0;
  while (i < click.size() && click[i] == 0.0) ++i;
  if (i + gate > click.size()) return {};
  return std::vector<double>(click.begin() + static_cast<std::ptrdiff_t>(i),
                             click.begin() + static_cast<std::ptrdiff_t>(i + gate));
}

bool sameBlob(const StateBlob& a, const StateBlob& b) {
  return a.size == b.size && std::memcmp(a.data, b.data, a.size) == 0;
}

}  // namespace

TEST_CASE("AC-E1.2 full stream: notes, every R-M1 CC, program changes and commands render bit-identically with "
          "block sizes 1, 7, 64, 513, 8192; 0 renders nothing",
          "[engine][timing]") {
  for (double fs : {48000.0, 44100.0}) {
    const Stereo ref = renderFull(fs, 64);
    REQUIRE(ref.L.size() == static_cast<std::size_t>(kStreamSamples));
    double energy = 0.0;
    for (float v : ref.L) energy += static_cast<double>(v) * v;
    CHECK(energy > 0.0);
    for (int block : {1, 7, 513, 8192}) {
      const Stereo s = renderFull(fs, block);
      INFO("fs " << fs << " block " << block);
      CHECK(bitIdentical(s.L, ref.L));
      CHECK(bitIdentical(s.R, ref.R));
    }
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    const Stereo z = renderStream(*inst, fullMidiStream(), kStreamSamples, 0, fullCommandStream());
    CHECK(z.L.empty());
    CHECK(ta.hostPosition() == 0);
    CHECK(ta.framesApplied() == 0);
  }
}

TEST_CASE("AC-E14.3 prepare() with a chord held: keys released, settings kept, rotor phases 0, render equals a new "
          "instance's, the next click burst repeats the first",
          "[engine][determinism]") {
  const double fs = 48000.0;
  auto a = makeTestInstrument(fs);
  applyParamsIdle(*a, kSession);
  a->prepare(fs, 512);
  drainEvents(*a);
  TestAccess ta(*a);
  const std::size_t gate = static_cast<std::size_t>(std::lround(0.004 * 4 * fs));
  ta.capture(Point::Click, 0, 4 * 4800);
  chord(*a, true);
  render(*a, 4800, 512);
  const std::vector<double> sessionBurst = firstBurst(ta.captured(Point::Click, 0), gate);
  REQUIRE(sessionBurst.size() == gate);
  // The session goes on: controllers move, the rotors turn, expression drops.
  controlChange(*a, 18, 64);
  controlChange(*a, 11, 80);
  controlChange(*a, 7, 120);
  render(*a, 72000, 512);
  CHECK(ta.value(Point::RotorPhase, 0) != 0.0);
  CHECK(ta.keyLatched(0, 13));
  StateBlob before;
  a->saveState(before);

  a->prepare(fs, 512);   // the chord is still held
  drainEvents(*a);
  bool anyDown = false;
  for (int m = 0; m < 2; ++m)
    for (int k = 1; k <= 61; ++k) anyDown = anyDown || ta.keyDown(m, k) || ta.keyLatched(m, k);
  CHECK_FALSE(anyDown);
  StateBlob after;
  a->saveState(after);
  CHECK(sameBlob(before, after));                // registration and settings kept
  CHECK(ta.value(Point::RotorPhase, 0) == 0.0);
  CHECK(ta.value(Point::RotorPhase, 1) == 0.0);
  CHECK(ta.value(Point::ExpressionGain) == 1.0);   // expression is 127 after prepare() (§4.2)
  CHECK(ta.hostPosition() == 0);

  // A new instance with the same registration and settings.
  std::unique_ptr<Instrument> b(new Instrument(fs, 512));
  REQUIRE(b->loadState(before));
  drainEvents(*b);
  b->prepare(fs, 512);
  drainEvents(*b);
  TestAccess tb(*b);
  INFO("first differing state value: " << firstDifference(ta, tb));
  CHECK(sameBits(allState(ta), allState(tb)));    // every engine state value, bit for bit

  ta.capture(Point::Click, 0, 4 * 4800);
  tb.capture(Point::Click, 0, 4 * 4800);
  const Stereo silentA = render(*a, 2000, 512);
  const Stereo silentB = render(*b, 2000, 512);
  CHECK(bitIdentical(silentA.L, silentB.L));
  CHECK(bitIdentical(silentA.R, silentB.R));
  chord(*a, true);
  chord(*b, true);
  const Stereo ra = render(*a, 48000, 333);
  const Stereo rb = render(*b, 48000, 333);
  CHECK(bitIdentical(ra.L, rb.L));
  CHECK(bitIdentical(ra.R, rb.R));
  const std::vector<double> nextBurst = firstBurst(ta.captured(Point::Click, 0), gate);
  REQUIRE(nextBurst.size() == gate);
  CHECK(std::memcmp(nextBurst.data(), sessionBurst.data(), gate * sizeof(double)) == 0);
  CHECK(sameBits(firstBurst(tb.captured(Point::Click, 0), gate), sessionBurst));
}
