#include "plugin_support.h"

#include <catch2/catch_session.hpp>

namespace vcx3plugtest {

void runFor(vcx3plug::Processor& p, double seconds, int block, double rate) {
  const int64_t total = static_cast<int64_t>(seconds * rate);
  juce::AudioBuffer<float> buf(2, block);
  juce::MidiBuffer midi;
  for (int64_t done = 0; done < total; done += block) {
    buf.clear();
    midi.clear();
    p.processBlock(buf, midi);
    p.pump();
  }
}

void pumpIdle(vcx3plug::Processor& p, int times) {
  for (int i = 0; i < times; ++i) p.pump();
}

std::vector<uint8_t> stateOf(vcx3plug::Processor& p) {
  juce::MemoryBlock mb;
  p.getStateInformation(mb);
  const auto* d = static_cast<const uint8_t*>(mb.getData());
  return std::vector<uint8_t>(d, d + mb.getSize());
}

juce::File freshTempDir(const juce::String& name) {
  juce::File d = juce::File::getSpecialLocation(juce::File::tempDirectory)
                     .getChildFile("vcx3-plugin-tests")
                     .getChildFile(name + "-" + juce::String(juce::Random::getSystemRandom().nextInt64() & 0x7fffffff));
  d.deleteRecursively();
  d.createDirectory();
  return d;
}

}  // namespace vcx3plugtest

// The message manager must exist for the AudioProcessor, timers and the editor classes; the tests run on
// its thread and drive the processor's timer body directly.
int main(int argc, char* argv[]) {
  juce::ScopedJuceInitialiser_GUI juceInit;
  return Catch::Session().run(argc, argv);
}
