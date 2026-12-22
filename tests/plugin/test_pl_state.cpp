// AC-PL3 (host state round trip during playback, host program = current slot while EDITED), AC-K2.2 (the
// plugin build reports keyboard play off), and the UI connection of the plugin/standalone platform layer.
#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <thread>

#include "plugin_support.h"
#include "vtx3/state_codec.h"

using vtx3::Command;
using vtx3::CommandType;
using vtx3::Param;
using vtx3::Source;
using vtx3plug::Processor;
using namespace vtx3plugtest;

namespace {

bool contains(const std::vector<std::string>& msgs, const std::string& needle) {
  for (const auto& m : msgs)
    if (m.find(needle) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST_CASE("AC-PL3 getStateInformation during playback restores into a new instance; the current program keeps EDITED",
          "[plugin]") {
  Processor a(Processor::Kind::Plugin);
  a.prepareToPlay(48000.0, 256);
  // A non-default state: slot 7, then edits (EDITED), a trim and a setting.
  a.setCurrentProgram(6);
  runFor(a, 0.05, 256);
  a.postCommand(Command::setParam(Param::U4, 6, Source::Panel));
  a.postCommand(Command::setParam(Param::OD, 90, Source::Panel));
  a.postCommand(Command::setParam(Param::TrimAmDepth, 50, Source::Panel));
  a.postCommand(Command::setParam(Param::Mode, 1, Source::Panel));
  runFor(a, 0.05, 256);
  REQUIRE(a.getCurrentProgram() == 6);

  // Playback on another thread (notes held) while the host saves.
  std::atomic<bool> stop{false};
  std::thread audio([&] {
    juce::AudioBuffer<float> buf(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);
    while (!stop.load()) {
      a.processBlock(buf, midi);
      midi.clear();
    }
  });
  juce::MemoryBlock saved;
  for (int i = 0; i < 20; ++i) a.getStateInformation(saved);
  stop.store(true);
  audio.join();
  REQUIRE(saved.getSize() > 0);

  Processor b(Processor::Kind::Plugin);
  b.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
  pumpIdle(b);
  juce::MemoryBlock restored;
  b.getStateInformation(restored);
  CHECK(restored == saved);
  CHECK(b.getCurrentProgram() == 6);
  CHECK(b.coreValue(Param::U4) == 6);
  CHECK(b.coreValue(Param::OD) == 90);
  CHECK(b.hostParams().currentInt(vtx3::index(Param::OD)) == 90);  // host parameters follow the loaded state

  // The host selects the program that equals the current slot: nothing happens, EDITED is kept (§4.6).
  b.setCurrentProgram(b.getCurrentProgram());
  pumpIdle(b);
  b.prepareToPlay(48000.0, 256);
  b.setCurrentProgram(6);
  runFor(b, 0.1, 256);
  juce::MemoryBlock after;
  b.getStateInformation(after);
  CHECK(after == saved);
  CHECK(b.coreValue(Param::U4) == 6);
}

TEST_CASE("AC-PL3 an empty or corrupt host state gives the first-run state", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  p.postCommand(Command::setParam(Param::U4, 6, Source::Panel));
  pumpIdle(p);
  p.setStateInformation(nullptr, 0);
  pumpIdle(p);
  CHECK(p.coreValue(Param::U4) == 0);
  const char junk[] = "not a VTX-3 state";
  p.postCommand(Command::setParam(Param::U4, 5, Source::Panel));
  pumpIdle(p);
  p.setStateInformation(junk, sizeof junk);
  pumpIdle(p);
  CHECK(p.coreValue(Param::U4) == 0);
  CHECK(p.hostParams().currentInt(vtx3::index(Param::U4)) == 0);
}

TEST_CASE("AC-K2.2 the plugin build reports keyboard play off on first open; the standalone reports it on", "[plugin]") {
  Processor plugin(Processor::Kind::Plugin);
  std::vector<std::string> ui;
  plugin.onUiMessage = [&ui](const std::string& m) { ui.push_back(m); };
  pumpIdle(plugin);
  CHECK(plugin.coreValue(Param::KeyboardPlay) == 0);
  plugin.handleUiMessage(R"({"t":"hello","v":1})");
  pumpIdle(plugin);
  CHECK(contains(ui, R"("platform":"plugin")"));
  CHECK(contains(ui, R"("kbd_play":{"value":0)"));
  // M in the UI turns play on: the UI sends the setting.
  plugin.handleUiMessage(R"({"t":"set","field":"kbd_play","value":1})");
  pumpIdle(plugin);
  CHECK(plugin.coreValue(Param::KeyboardPlay) == 1);

  Processor standalone(Processor::Kind::Standalone);
  std::vector<std::string> sui;
  standalone.onUiMessage = [&sui](const std::string& m) { sui.push_back(m); };
  pumpIdle(standalone);
  CHECK(standalone.coreValue(Param::KeyboardPlay) == 1);
  standalone.handleUiMessage(R"({"t":"hello","v":1})");
  pumpIdle(standalone);
  CHECK(contains(sui, R"("platform":"standalone")"));
}

TEST_CASE("AC-S3.1 a UI that connects first receives the complete state, then changes", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  p.prepareToPlay(48000.0, 512);
  std::vector<std::string> ui;
  p.onUiMessage = [&ui](const std::string& m) { ui.push_back(m); };
  p.handleUiMessage(R"({"t":"hello","v":1})");
  runFor(p, 0.05);
  REQUIRE(!ui.empty());
  CHECK(ui.front().find(R"("t":"snapshot")") != std::string::npos);
  ui.clear();
  // A CC from the host's MIDI reaches the UI as a param message (R-S3: within 100 ms).
  juce::AudioBuffer<float> buf(2, 512);
  juce::MidiBuffer midi;
  midi.addEvent(juce::MidiMessage::controllerEvent(1, 18, 64), 0);  // U3 8 -> 4 (INIT is 8)
  p.processBlock(buf, midi);
  p.pump();
  CHECK(contains(ui, R"("field":"u_8","value":4)"));
  CHECK(p.hostParams().currentInt(vtx3::index(Param::U3)) == 4);  // and to the host (R-S3)
}

TEST_CASE("AC-F1.1 a notice raised while no UI is connected is shown when the UI connects", "[plugin]") {
  Processor p(Processor::Kind::Standalone);
  const char junk[] = "corrupt";
  CHECK_FALSE(p.loadStateBytes(junk, sizeof junk));
  pumpIdle(p);
  std::vector<std::string> ui;
  p.onUiMessage = [&ui](const std::string& m) { ui.push_back(m); };
  p.handleUiMessage(R"({"t":"hello","v":1})");
  pumpIdle(p);
  CHECK(contains(ui, "State was reset."));
}
