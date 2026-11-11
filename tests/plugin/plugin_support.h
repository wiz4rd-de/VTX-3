// Helpers for vcx3_plugin_tests: a counting host (AudioProcessorListener), simulated host writes, and a
// deterministic run loop that alternates audio blocks with the processor's message-thread work (the 60 Hz
// timer body), so time advances by rendered samples rather than by the wall clock.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "Processor.h"
#include "vcx3/params.h"

namespace vcx3plugtest {

// True while the test itself writes a parameter as the host would (hostWrite): what the processor's
// listeners see then is the host's own write, not a report to the host.
inline bool& inHostWrite() {
  static thread_local bool v = false;
  return v;
}

// Records what the processor reports to its host.
struct CountingHost final : juce::AudioProcessorListener {
  std::array<int, vcx3::kNumHostParams> notified{};
  std::array<int, vcx3::kNumHostParams> lastValue{};   // last notified stored integer
  std::array<int, vcx3::kNumHostParams> gestureBegins{};
  std::array<int, vcx3::kNumHostParams> gestureEnds{};
  int programChanges = 0;
  vcx3plug::Processor* proc = nullptr;

  explicit CountingHost(vcx3plug::Processor& p) : proc(&p) { p.addListener(this); }
  ~CountingHost() override { proc->removeListener(this); }

  void audioProcessorParameterChanged(juce::AudioProcessor*, int index, float value) override {
    if (inHostWrite() || index < 0 || index >= vcx3::kNumHostParams) return;
    ++notified[static_cast<std::size_t>(index)];
    lastValue[static_cast<std::size_t>(index)] = proc->hostParams().toInt(index, value);
  }
  void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& d) override {
    if (d.programChanged) ++programChanges;
  }
  void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int index) override {
    if (index >= 0 && index < vcx3::kNumHostParams) ++gestureBegins[static_cast<std::size_t>(index)];
  }
  void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int index) override {
    if (index >= 0 && index < vcx3::kNumHostParams) ++gestureEnds[static_cast<std::size_t>(index)];
  }

  int totalNotified() const {
    int n = 0;
    for (int v : notified) n += v;
    return n;
  }
  void reset() {
    notified.fill(0);
    gestureBegins.fill(0);
    gestureEnds.fill(0);
    programChanges = 0;
  }
};

// A host automation write, as the plugin wrappers deliver it: the parameter value is set and the
// parameter's listeners are told (the processor's host notification is not involved).
inline void hostWrite(vcx3plug::Processor& p, int index, int value) {
  auto& param = static_cast<juce::AudioProcessorParameter&>(p.hostParams().at(index));
  const float norm = p.hostParams().toNormalised(index, value);
  inHostWrite() = true;
  param.setValue(norm);
  param.sendValueChangedMessageToListeners(norm);
  inHostWrite() = false;
}

// Renders `seconds` of audio in blocks of `block` at the prepared rate, running the message-thread work
// after every block (a block of 512 samples at 48 kHz is ~10.7 ms, faster than the 60 Hz timer).
void runFor(vcx3plug::Processor& p, double seconds, int block = 512, double rate = 48000.0);

// Message-thread work only (no audio), `times` ticks.
void pumpIdle(vcx3plug::Processor& p, int times = 3);

// The core's current state as a decoded blob (via getStateInformation).
std::vector<uint8_t> stateOf(vcx3plug::Processor& p);

// Simple deterministic generator (identical on every platform).
struct Lcg {
  uint32_t s;
  explicit Lcg(uint32_t seed) : s(seed) {}
  uint32_t next() {
    s = s * 1664525u + 1013904223u;
    return s >> 8;
  }
  int range(int lo, int hi) { return lo + static_cast<int>(next() % static_cast<uint32_t>(hi - lo + 1)); }
};

// A unique empty directory below the system temp folder.
juce::File freshTempDir(const juce::String& name);

}  // namespace vcx3plugtest
