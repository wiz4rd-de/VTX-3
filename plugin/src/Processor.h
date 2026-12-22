// The JUCE AudioProcessor of the plugin and the standalone app (SPEC §4.6, §9.3, §9.4, R-S1–R-S3).
//
// Threads (docs/ARCHITECTURE.md §4): the audio thread renders and enters host parameter writes and host
// program selections with Instrument::postFromAudio(); the message thread is the core's only producer
// (post) and consumer (pollEvent, idle): a 60 Hz timer polls the core's events, reports core-originated
// parameter changes to the host (setValueNotifyingHost, once per change) and hands every event to the UI
// bridge. Host writes may arrive on any thread; they are parked in one atomic slot per parameter and
// forwarded by the audio thread (or by the timer while no audio runs). Values the processor itself reports
// to the host are never forwarded back to the core.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "HostParams.h"
#include "vtx3/bridge.h"
#include "vtx3/instrument.h"

namespace vtx3plug {

class Editor;

class Processor final : public juce::AudioProcessor,
                        private juce::Timer,
                        private juce::AudioProcessorParameter::Listener,
                        private vtx3::BridgeHost {
public:
  enum class Kind { FromWrapper, Plugin, Standalone };

  explicit Processor(Kind kind = Kind::FromWrapper);
  ~Processor() override;

  // juce::AudioProcessor ------------------------------------------------------------------------------
  const juce::String getName() const override { return "VTX-3"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  bool isMidiEffect() const override { return false; }
  double getTailLengthSeconds() const override { return 0.0; }
  bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
  void prepareToPlay(double sampleRate, int maximumExpectedSamplesPerBlock) override;
  void releaseResources() override;
  void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
  using juce::AudioProcessor::processBlock;
  bool hasEditor() const override { return true; }
  juce::AudioProcessorEditor* createEditor() override;
  int getNumPrograms() override { return vtx3::kNumSlots; }
  int getCurrentProgram() override;
  void setCurrentProgram(int index) override;
  const juce::String getProgramName(int index) override;
  void changeProgramName(int, const juce::String&) override {}
  void getStateInformation(juce::MemoryBlock& destData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  // Message thread -------------------------------------------------------------------------------------
  bool isStandalone() const { return standalone_; }
  // The timer body: idle(), host writes while no audio runs, then every core event to the host and the UI.
  void pump();
  // A message from the UI (JSON string, docs/ARCHITECTURE.md §12).
  void handleUiMessage(const juce::String& json);
  // Posts a command from the platform layer (retried on the next tick if the queue is full).
  void postCommand(const vtx3::Command& c);
  void editorOpened(Editor& e);
  void editorClosed(Editor& e);
  // A param's value as last reported by the core.
  int coreValue(vtx3::Param p) const { return known_[static_cast<std::size_t>(vtx3::index(p))]; }
  vtx3::Bridge& bridge() { return *bridge_; }
  vtx3::Instrument& instrument() { return *inst_; }
  HostParams& hostParams() { return hostParams_; }

  // State bytes (§4.7). loadStateBytes returns false when they fail §4.7 (the core then starts from the
  // first-run state with the notice "State was reset.").
  bool loadStateBytes(const void* data, std::size_t size);
  std::vector<uint8_t> saveStateBytes();
  // Audio has stopped for good (standalone quit): applies every pending input so the final save sees it.
  void quiesce();

  // Standalone hooks (message thread).
  std::function<void()> onStateChanged;        // the core's StateChanged event (F-7 save scheduling)
  std::function<void()> onPump;                // end of every pump (save timer)
  std::function<void()> onOpenDeviceSettings;  // Settings "Audio/MIDI devices…"
  // Observers (message thread): every core event as it is handled, every message sent to the UI.
  std::function<void(const vtx3::Event&)> onCoreEvent;
  std::function<void(const std::string&)> onUiMessage;

  // Probes (tests, the standalone's launch check).
  int hostWritesForwarded() const { return hostWritesForwarded_.load(); }
  uint64_t blocksProcessed() const { return blocksProcessed_.load(); }

private:
  // juce::Timer
  void timerCallback() override { pump(); }
  // juce::AudioProcessorParameter::Listener (any thread): host writes.
  void parameterValueChanged(int parameterIndex, float newValue) override;
  void parameterGestureChanged(int, bool) override {}
  // vtx3::BridgeHost
  void sendToUi(std::string_view json) override;
  void saveFile(const std::string& proposedName, const std::string& content) override;
  void openFileDialog() override;
  void openDeviceSettings() override;

  void handleEvent(const vtx3::Event& e);
  void syncHostParam(int index, int value, vtx3::Source source);
  void notifyHost(int index, int value);
  void forwardHostWrites(bool fromAudio);
  bool audioRunning() const;
  void adoptState(const vtx3::CoreState& s, bool updateKnown);
  void importFromDisk(const juce::File& f);
  void renderInto(float* l, float* r, int n);

  const bool standalone_;
  HostParams hostParams_;
  std::unique_ptr<vtx3::Instrument> inst_;
  std::unique_ptr<vtx3::Bridge> bridge_;

  // Host parameter sync (R-S3).
  std::array<std::atomic<int>, vtx3::kNumHostParams> pendingHost_;  // -1 = none
  std::array<std::atomic<int>, vtx3::kNumHostParams> lastValue_;    // last value both sides agreed on
  std::array<bool, vtx3::kNumHostParams> gestureOpen_{};
  std::atomic<int> hostWritesForwarded_{0};

  // Host programs (§4.6).
  std::atomic<int> pendingProgram_{-1};
  std::atomic<int> currentProgram_{0};
  std::atomic<bool> programsDirty_{false};
  juce::CriticalSection namesLock_;
  std::array<juce::String, vtx3::kNumSlots> programNames_;

  // Message-thread view of the core's params.
  std::array<int, vtx3::kNumParams> known_{};

  // Audio thread.
  std::vector<float> scratchL_, scratchR_;
  std::atomic<bool> processing_{false};
  std::atomic<uint32_t> lastProcessMs_{0};
  std::atomic<uint64_t> blocksProcessed_{0};
  double rate_ = 48000.0;
  int maxBlock_ = 512;

  std::mutex stateMutex_;   // saveState/loadState are never concurrent (host role)
  Editor* editor_ = nullptr;
  std::unique_ptr<juce::FileChooser> chooser_;
  std::deque<vtx3::Command> retry_;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};

}  // namespace vtx3plug
