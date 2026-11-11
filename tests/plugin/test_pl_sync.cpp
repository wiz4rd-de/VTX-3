// R-S1 / R-S3 with the real AudioProcessor: AC-S1.1 (host path), AC-S3.1 (host round trip), plus the
// §4.6 rules for unchanged host writes and the panel's drag gestures.
#include <catch2/catch_test_macros.hpp>

#include <map>

#include "panel/test_p_sync_hook.h"
#include "plugin_support.h"
#include "vcx3/state_codec.h"

using vcx3::Command;
using vcx3::CommandType;
using vcx3::Event;
using vcx3::EventType;
using vcx3::Param;
using vcx3::Source;
using vcx3plug::Processor;
using namespace vcx3plugtest;

namespace {

struct EventLog {
  std::map<int, int> paramChanged;        // param index -> number of ParamChanged events
  std::map<int, int> paramChangedByHost;  // ... with source Host
  int editedChanged = 0;
  explicit EventLog(Processor& p) {
    p.onCoreEvent = [this](const Event& e) {
      if (e.type == EventType::ParamChanged && e.source != Source::Snapshot) {
        ++paramChanged[vcx3::index(e.param)];
        if (e.source == Source::Host) ++paramChangedByHost[vcx3::index(e.param)];
      }
      if (e.type == EventType::EditedChanged) ++editedChanged;
    };
  }
  int count(int i) const {
    const auto it = paramChanged.find(i);
    return it == paramChanged.end() ? 0 : it->second;
  }
  int countHost(int i) const {
    const auto it = paramChangedByHost.find(i);
    return it == paramChangedByHost.end() ? 0 : it->second;
  }
};

// Seed 1 random values for every registration field: the shared AC-S1.1 definition of the core tests
// (tests/panel/test_p_sync_hook.h), in §4.1 order = host parameter order.
std::vector<int> randomRegistration() {
  std::vector<int> v;
  for (const auto& f : vcx3test::acs11::randomFields()) v.push_back(f.value);
  return v;
}

}  // namespace

TEST_CASE("AC-S1.1 host path: the real AudioProcessor reaches the same core state as commands, one event per change",
          "[plugin]") {
  const std::vector<int> values = randomRegistration();
  REQUIRE(values.size() == static_cast<std::size_t>(vcx3::kNumRegistrationFields));
  auto init = std::make_unique<vcx3::CoreState>();
  vcx3::firstRunState(*init, false);

  Processor viaCommand(Processor::Kind::Plugin);
  Processor viaHost(Processor::Kind::Plugin);
  viaCommand.prepareToPlay(48000.0, 512);
  viaHost.prepareToPlay(48000.0, 512);
  CountingHost host(viaHost);
  EventLog log(viaHost);

  for (int i = 0; i < vcx3::kNumRegistrationFields; ++i)
    viaCommand.postCommand(Command::setParam(vcx3::paramAt(i), values[static_cast<std::size_t>(i)], Source::Test));
  for (int i = 0; i < vcx3::kNumRegistrationFields; ++i) hostWrite(viaHost, i, values[static_cast<std::size_t>(i)]);

  runFor(viaCommand, 0.1);
  runFor(viaHost, 0.1);

  CHECK(stateOf(viaHost) == stateOf(viaCommand));
  CHECK(stateOf(viaHost) == vcx3test::acs11::expectedBlob(false));  // the plugin's first run: keyboard play off
  int changes = 0;
  for (int i = 0; i < vcx3::kNumRegistrationFields; ++i) {
    INFO("field " << i);
    const int v = values[static_cast<std::size_t>(i)];
    CHECK(viaHost.coreValue(vcx3::paramAt(i)) == v);
    CHECK(viaCommand.coreValue(vcx3::paramAt(i)) == v);
    const bool changed = v != init->get(vcx3::paramAt(i));
    changes += changed ? 1 : 0;
    CHECK(log.count(i) == (changed ? 1 : 0));
    CHECK(log.count(i) == vcx3test::acs11::expectedEvents(vcx3::paramAt(i)));
    CHECK(log.countHost(i) == (changed ? 1 : 0));
  }
  REQUIRE(changes > 0);
  CHECK(log.editedChanged == 1);           // CLEAN -> EDITED once (R-S2)
  CHECK(host.totalNotified() == 0);        // host-originated changes are not reported back (R-S3)
  CHECK(viaHost.getCurrentProgram() == 0); // external changes never change the current slot (R-S2)
}

TEST_CASE("AC-S3.1 a slot selection notifies each changed host parameter once and nothing is re-applied", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  p.prepareToPlay(48000.0, 512);
  CountingHost host(p);

  // Slot 2 gets a registration that differs from slot 1 (INIT) in five host parameters.
  const std::vector<std::pair<Param, int>> slot2 = {
      {Param::U1, 3}, {Param::US, 2}, {Param::PV, 17}, {Param::RO, 1}, {Param::P4, 1}};
  for (const auto& [prm, v] : slot2) p.postCommand(Command::setParam(prm, v, Source::Panel));
  p.postCommand(Command::simple(CommandType::StoreHere, 2));
  p.postCommand(Command::simple(CommandType::SelectSlot, 1));
  runFor(p, 0.2);
  REQUIRE(p.getCurrentProgram() == 0);
  REQUIRE(p.coreValue(Param::U1) == 8);

  // The host echoes every reported value back as if it were automation (a strict host), one tick later.
  std::vector<std::pair<int, int>> echoes;
  struct Echo final : juce::AudioProcessorListener {
    std::vector<std::pair<int, int>>* out;
    Processor* proc;
    void audioProcessorParameterChanged(juce::AudioProcessor*, int i, float v) override {
      if (inHostWrite()) return;
      out->push_back({i, proc->hostParams().toInt(i, v)});
    }
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
  } echo;
  echo.out = &echoes;
  echo.proc = &p;
  p.addListener(&echo);

  host.reset();
  const int forwardedBefore = p.hostWritesForwarded();
  p.postCommand(Command::simple(CommandType::SelectSlot, 2, 0, Source::Panel));

  // 2.2 s of audio with the message-thread work after every block and the host's echoes in between.
  juce::AudioBuffer<float> buf(2, 512);
  juce::MidiBuffer midi;
  for (int64_t done = 0; done < static_cast<int64_t>(2.2 * 48000.0); done += 512) {
    p.processBlock(buf, midi);
    p.pump();
    for (const auto& [i, v] : echoes) hostWrite(p, i, v);
    echoes.clear();
  }
  p.removeListener(&echo);

  CHECK(p.getCurrentProgram() == 1);
  for (int i = 0; i < vcx3::kNumHostParams; ++i) {
    INFO("host parameter " << i);
    bool changed = false;
    for (const auto& [prm, v] : slot2)
      if (vcx3::index(prm) == i) {
        changed = true;
        CHECK(host.lastValue[static_cast<std::size_t>(i)] == v);
      }
    CHECK(host.notified[static_cast<std::size_t>(i)] == (changed ? 1 : 0));
  }
  CHECK(p.hostWritesForwarded() == forwardedBefore);  // nothing applied back to the core
}

TEST_CASE("AC-PL2 a host write of an unchanged value has no effect", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  p.prepareToPlay(48000.0, 512);
  EventLog log(p);
  runFor(p, 0.05);
  const auto before = stateOf(p);
  hostWrite(p, vcx3::index(Param::U3), p.coreValue(Param::U3));
  runFor(p, 0.05);
  CHECK(p.hostWritesForwarded() == 0);
  CHECK(log.count(vcx3::index(Param::U3)) == 0);
  CHECK(log.editedChanged == 0);
  CHECK(stateOf(p) == before);
}

TEST_CASE("AC-S3.1 panel drags report begin and end gestures to the host", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  p.prepareToPlay(48000.0, 512);
  CountingHost host(p);
  const int u8 = vcx3::index(Param::U3);
  p.postCommand([] {
    Command c;
    c.type = CommandType::GestureBegin;
    c.param = Param::U3;
    return c;
  }());
  p.postCommand(Command::setParam(Param::U3, 5));
  p.postCommand(Command::setParam(Param::U3, 6));
  p.postCommand([] {
    Command c;
    c.type = CommandType::GestureEnd;
    c.param = Param::U3;
    return c;
  }());
  runFor(p, 0.1);
  CHECK(host.gestureBegins[static_cast<std::size_t>(u8)] == 1);
  CHECK(host.gestureEnds[static_cast<std::size_t>(u8)] == 1);
  CHECK(host.notified[static_cast<std::size_t>(u8)] == 2);
  CHECK(host.lastValue[static_cast<std::size_t>(u8)] == 6);
}

TEST_CASE("AC-S1.1 host writes without audio reach the core through the message thread", "[plugin]") {
  Processor p(Processor::Kind::Plugin);  // never prepared: no audio runs
  hostWrite(p, vcx3::index(Param::PV), 12);
  pumpIdle(p);
  CHECK(p.coreValue(Param::PV) == 12);
  CHECK(p.hostWritesForwarded() == 1);
}
