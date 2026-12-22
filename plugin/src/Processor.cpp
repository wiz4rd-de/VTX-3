#include "Processor.h"

#include <cmath>
#include <cstring>
#include <limits>

#include "Editor.h"
#include "vtx3/files.h"
#include "vtx3/state_codec.h"
#include "vtx3/text.h"

namespace vtx3plug {

using vtx3::Command;
using vtx3::CommandType;
using vtx3::Event;
using vtx3::EventType;
using vtx3::Param;
using vtx3::Source;

namespace {

// Set while this thread reports a core-originated value to the host: the parameter listener ignores the
// write, so a reported change is never applied back to the core (R-S3).
thread_local bool tReportingToHost = false;

struct ReportingScope {
  ReportingScope() { tReportingToHost = true; }
  ~ReportingScope() { tReportingToHost = false; }
};

juce::String fromUtf8(const char* s, int len) { return juce::String::fromUTF8(s, len); }

juce::String nameOf(const vtx3::NamedRegistration& r) {
  return fromUtf8(r.name, static_cast<int>(r.nameLen));
}

// Host writes are forwarded by the message thread only while no audio runs.
constexpr uint32_t kAudioStoppedAfterMs = 200;

}  // namespace

Processor::Processor(Kind kind)
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      standalone_(kind == Kind::Standalone ||
                  (kind == Kind::FromWrapper && wrapperType == juce::AudioProcessor::wrapperType_Standalone)) {
  for (auto& p : hostParams_.create()) addParameter(p.release());
  for (int i = 0; i < vtx3::kNumHostParams; ++i) {
    pendingHost_[static_cast<std::size_t>(i)].store(-1);
    hostParams_.at(i).addListener(this);
  }
  inst_ = std::make_unique<vtx3::Instrument>(rate_, maxBlock_);
  vtx3::BridgeHost& bridgeHost = *this;
  bridge_ = std::make_unique<vtx3::Bridge>(*inst_, standalone_ ? vtx3::Platform::Standalone : vtx3::Platform::Plugin,
                                           bridgeHost);
  scratchL_.assign(static_cast<std::size_t>(maxBlock_), 0.0f);
  scratchR_.assign(static_cast<std::size_t>(maxBlock_), 0.0f);

  // §4.4: computer-keyboard play defaults to off in the plugin, on in the standalone (AC-K2.2).
  inst_->post(Command::simple(CommandType::ConfigurePlatform, standalone_ ? 1 : 0, 0, Source::Platform));
  inst_->idle();
  vtx3::CoreState first;
  vtx3::firstRunState(first, standalone_);
  adoptState(first, true);

  setLatencySamples(inst_->latencySamples());
  startTimerHz(60);
}

Processor::~Processor() {
  stopTimer();
  chooser_.reset();
  for (int i = 0; i < vtx3::kNumHostParams; ++i) hostParams_.at(i).removeListener(this);
  bridge_.reset();
  inst_.reset();
}

// ---------------------------------------------------------------------------------------------------------
// Audio

bool Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
  // No audio input; stereo output, or mono if the host asks (the left channel, §9.3).
  const juce::AudioChannelSet out = layouts.getMainOutputChannelSet();
  if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
  return layouts.getMainInputChannelSet().isDisabled();
}

void Processor::prepareToPlay(double sampleRate, int maximumExpectedSamplesPerBlock) {
  processing_.store(false);
  rate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
  maxBlock_ = maximumExpectedSamplesPerBlock > 0 ? maximumExpectedSamplesPerBlock : 512;
  inst_->prepare(rate_, maxBlock_);
  scratchL_.assign(static_cast<std::size_t>(maxBlock_), 0.0f);
  scratchR_.assign(static_cast<std::size_t>(maxBlock_), 0.0f);
  setLatencySamples(inst_->latencySamples());
}

void Processor::releaseResources() { processing_.store(false); }

bool Processor::audioRunning() const {
  if (!processing_.load()) return false;
  return juce::Time::getMillisecondCounter() - lastProcessMs_.load() < kAudioStoppedAfterMs;
}

void Processor::renderInto(float* l, float* r, int n) {
  // Without a right (or any) output channel the engine still renders both channels, into scratch memory
  // in chunks of the prepared size; MIDI positions are absolute, so chunking changes nothing.
  int done = 0;
  while (done < n) {
    const int chunk = std::min(n - done, static_cast<int>(scratchR_.size()));
    float* dl = l != nullptr ? l + done : scratchL_.data();
    float* dr = r != nullptr ? r + done : scratchR_.data();
    inst_->render(dl, dr, chunk);
    done += chunk;
  }
}

void Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
  lastProcessMs_.store(juce::Time::getMillisecondCounter());
  processing_.store(true);
  blocksProcessed_.fetch_add(1, std::memory_order_relaxed);
  const int n = buffer.getNumSamples();
  forwardHostWrites(true);
  for (const juce::MidiMessageMetadata m : midi)
    inst_->midi(m.data, m.numBytes, juce::jlimit(0, juce::jmax(0, n - 1), m.samplePosition));
  midi.clear();  // VTX-3 transmits nothing (R-M1)

  const int channels = buffer.getNumChannels();
  float* l = channels > 0 ? buffer.getWritePointer(0) : nullptr;
  float* r = channels > 1 ? buffer.getWritePointer(1) : nullptr;
  if (l != nullptr && r != nullptr) inst_->render(l, r, n);
  else renderInto(l, r, n);
  for (int ch = 2; ch < channels; ++ch) buffer.clear(ch, 0, n);

  // The core keeps its state out of the subnormal range (R-E14); a float conversion of a tiny value may
  // still produce one, which hosts and validators reject.
  constexpr float tiny = std::numeric_limits<float>::min();
  for (int ch = 0; ch < std::min(channels, 2); ++ch) {
    float* d = buffer.getWritePointer(ch);
    for (int i = 0; i < n; ++i)
      if (std::fabs(d[i]) < tiny) d[i] = 0.0f;
  }
}

// ---------------------------------------------------------------------------------------------------------
// Host parameters and programs (§4.6, R-S3)

void Processor::parameterValueChanged(int index, float newValue) {
  if (tReportingToHost || index < 0 || index >= vtx3::kNumHostParams) return;
  const auto i = static_cast<std::size_t>(index);
  const int v = hostParams_.toInt(index, newValue);
  // A host write of an unchanged value has no effect (§4.6); this also absorbs a host echoing a value the
  // processor reported.
  if (lastValue_[i].exchange(v) == v) return;
  pendingHost_[i].store(v);
}

void Processor::forwardHostWrites(bool fromAudio) {
  for (int k = 0; k < vtx3::kNumHostParams; ++k) {
    auto& slot = pendingHost_[static_cast<std::size_t>(k)];
    const int v = slot.exchange(-1);
    if (v < 0) continue;
    const Command c = Command::setParam(vtx3::paramAt(k), v, Source::Host);
    if (fromAudio ? inst_->postFromAudio(c) : inst_->post(c)) {
      hostWritesForwarded_.fetch_add(1);
    } else {
      int expected = -1;
      slot.compare_exchange_strong(expected, v);  // retry next time unless a newer write arrived
    }
  }
  const int program = pendingProgram_.exchange(-1);
  if (program >= 0) {
    // F-3 with source Host: the core does nothing when it is the current slot (§4.6).
    const Command c = Command::simple(CommandType::SelectSlot, program + 1, 0, Source::Host);
    if (!(fromAudio ? inst_->postFromAudio(c) : inst_->post(c))) {
      int expected = -1;
      pendingProgram_.compare_exchange_strong(expected, program);
    }
  }
}

int Processor::getCurrentProgram() { return currentProgram_.load(); }

void Processor::setCurrentProgram(int index) {
  if (index < 0 || index >= vtx3::kNumSlots) return;
  currentProgram_.store(index);
  pendingProgram_.store(index);
}

const juce::String Processor::getProgramName(int index) {
  if (index < 0 || index >= vtx3::kNumSlots) return {};
  const juce::ScopedLock sl(namesLock_);
  return programNames_[static_cast<std::size_t>(index)];
}

void Processor::notifyHost(int index, int value) {
  const ReportingScope scope;
  hostParams_.at(index).setValueNotifyingHost(hostParams_.toNormalised(index, value));
}

void Processor::syncHostParam(int index, int value, Source source) {
  // Host-originated changes are not reported back (R-S3); their value was recorded when the host wrote it.
  if (source == Source::Host) return;
  lastValue_[static_cast<std::size_t>(index)].store(value);
  // One notification per changed host parameter; a snapshot or a reload that changes nothing reports nothing.
  if (hostParams_.currentInt(index) != value) notifyHost(index, value);
}

// The values of a state that is being loaded, adopted at once so that a host reading parameters or program
// names right after setStateInformation sees them; the core's events for the same load then change nothing.
void Processor::adoptState(const vtx3::CoreState& s, bool updateKnown) {
  const bool messageThread = juce::MessageManager::existsAndIsCurrentThread();
  hostParams_.setDrawbarLaw(s.get(Param::TrimDrawbarLaw));
  for (int i = 0; i < vtx3::kNumHostParams; ++i) {
    const int v = s.get(vtx3::paramAt(i));
    pendingHost_[static_cast<std::size_t>(i)].store(-1);
    lastValue_[static_cast<std::size_t>(i)].store(v);
    if (hostParams_.currentInt(i) == v) continue;
    const ReportingScope scope;
    const float norm = hostParams_.toNormalised(i, v);
    if (messageThread) hostParams_.at(i).setValueNotifyingHost(norm);
    else static_cast<juce::AudioProcessorParameter&>(hostParams_.at(i)).setValue(norm);
  }
  {
    const juce::ScopedLock sl(namesLock_);
    for (int slot = 0; slot < vtx3::kNumSlots; ++slot)
      programNames_[static_cast<std::size_t>(slot)] = nameOf(s.bank[slot]);
  }
  pendingProgram_.store(-1);
  currentProgram_.store(juce::jlimit(1, vtx3::kNumSlots, static_cast<int>(s.currentSlot)) - 1);
  programsDirty_.store(true);
  if (updateKnown)
    for (int i = 0; i < vtx3::kNumParams; ++i) known_[static_cast<std::size_t>(i)] = s.get(vtx3::paramAt(i));
}

// ---------------------------------------------------------------------------------------------------------
// State (§4.7, R-D1)

void Processor::getStateInformation(juce::MemoryBlock& destData) {
  const std::lock_guard<std::mutex> lock(stateMutex_);
  inst_->idle();
  auto blob = std::make_unique<vtx3::StateBlob>();
  inst_->saveState(*blob);
  destData.replaceAll(blob->data, blob->size);
}

void Processor::setStateInformation(const void* data, int sizeInBytes) {
  loadStateBytes(data, sizeInBytes > 0 ? static_cast<std::size_t>(sizeInBytes) : 0);
}

bool Processor::loadStateBytes(const void* data, std::size_t size) {
  const std::lock_guard<std::mutex> lock(stateMutex_);
  auto blob = std::make_unique<vtx3::StateBlob>();
  // A blob longer than the core can hold is truncated, which fails its CRC: unreadable (§4.7).
  blob->size = static_cast<uint32_t>(std::min<std::size_t>(size, vtx3::StateBlob::kCapacity));
  if (blob->size > 0 && data != nullptr) std::memcpy(blob->data, data, blob->size);
  auto decoded = std::make_unique<vtx3::CoreState>();
  const vtx3::LoadResult r = vtx3::decodeState(*blob, *decoded);
  if (r == vtx3::LoadResult::Empty || r == vtx3::LoadResult::Corrupt) vtx3::firstRunState(*decoded, standalone_);
  adoptState(*decoded, juce::MessageManager::existsAndIsCurrentThread());
  return inst_->loadState(*blob);
}

std::vector<uint8_t> Processor::saveStateBytes() {
  const std::lock_guard<std::mutex> lock(stateMutex_);
  inst_->idle();
  auto blob = std::make_unique<vtx3::StateBlob>();
  inst_->saveState(*blob);
  return std::vector<uint8_t>(blob->data, blob->data + blob->size);
}

void Processor::quiesce() {
  processing_.store(false);
  // prepare() applies inputs already scheduled and restarts the timeline; with no render since, idle()
  // applies everything still queued at once.
  inst_->prepare(rate_, maxBlock_);
  pump();
}

// ---------------------------------------------------------------------------------------------------------
// Message thread: events, UI, platform

void Processor::postCommand(const Command& c) {
  if (!retry_.empty() || !inst_->post(c)) retry_.push_back(c);
}

void Processor::pump() {
  while (!retry_.empty() && inst_->post(retry_.front())) retry_.pop_front();
  if (!audioRunning()) forwardHostWrites(false);
  inst_->idle();
  Event e;
  while (inst_->pollEvent(e)) handleEvent(e);
  bridge_->flush();  // everything queued this tick goes to the UI as one message or one batch (R-S3)
  if (programsDirty_.exchange(false)) updateHostDisplay(ChangeDetails().withProgramChanged(true));
  if (onPump) onPump();
}

void Processor::handleEvent(const Event& e) {
  if (e.type == EventType::ParamChanged) {
    const int idx = vtx3::index(e.param);
    if (idx >= 0 && idx < vtx3::kNumParams) {
      known_[static_cast<std::size_t>(idx)] = e.value;
      if (e.param == Param::TrimDrawbarLaw) hostParams_.setDrawbarLaw(e.value);
      if (vtx3::isHostParam(e.param)) syncHostParam(idx, e.value, e.source);
      if (editor_ != nullptr) {
        if (e.param == Param::Mode) editor_->modeChanged();
        if (e.param == Param::Zoom && e.source == Source::Panel) editor_->zoomSelected(e.value);
        if (e.param == Param::WindowScale && e.source == Source::State) editor_->applyScale(e.value);
      }
    }
  } else if (e.type == EventType::CurrentSlot) {
    if (currentProgram_.exchange(e.value - 1) != e.value - 1) programsDirty_.store(true);
  } else if (e.type == EventType::SlotName) {
    if (e.value >= 1 && e.value <= vtx3::kNumSlots) {
      const juce::String name = fromUtf8(e.text, static_cast<int>(e.textLen));
      const juce::ScopedLock sl(namesLock_);
      auto& slot = programNames_[static_cast<std::size_t>(e.value - 1)];
      if (slot != name) {
        slot = name;
        programsDirty_.store(true);  // renames and imports update the host's program names (§4.6)
      }
    }
  } else if (e.type == EventType::GestureBegin || e.type == EventType::GestureEnd) {
    if (vtx3::isHostParam(e.param)) {
      // Panel drags report begin/end gestures to the host (R-S3).
      const int idx = vtx3::index(e.param);
      bool& open = gestureOpen_[static_cast<std::size_t>(idx)];
      const bool begin = e.type == EventType::GestureBegin;
      if (begin != open) {
        open = begin;
        if (begin) hostParams_.at(idx).beginChangeGesture();
        else hostParams_.at(idx).endChangeGesture();
      }
    }
  } else if (e.type == EventType::StateChanged) {
    if (onStateChanged) onStateChanged();
  }
  if (onCoreEvent) onCoreEvent(e);
  bridge_->handleEvent(e);
}

void Processor::handleUiMessage(const juce::String& json) {
  const std::string utf8 = json.toStdString();
  bridge_->handleUiMessage(utf8);
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

void Processor::editorOpened(Editor& e) { editor_ = &e; }

void Processor::editorClosed(Editor& e) {
  if (editor_ == &e) editor_ = nullptr;
  // R-K2 / F-7: closing the editor releases computer-keyboard notes; the engine keeps running.
  postCommand(Command::simple(CommandType::ReleaseKeyboardKeys));
  bridge_->uiDisconnected();
}

void Processor::sendToUi(std::string_view json) {
  if (onUiMessage) onUiMessage(std::string(json));
  if (editor_ != nullptr) editor_->sendToUi(json);
}

void Processor::saveFile(const std::string& proposedName, const std::string& content) {
  const juce::File initial = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                 .getChildFile(juce::String::fromUTF8(proposedName.c_str()));
  const juce::String pattern = "*" + initial.getFileExtension();
  chooser_ = std::make_unique<juce::FileChooser>("Export", initial, pattern, true, false, editor_);
  auto text = std::make_shared<std::string>(content);
  chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                            juce::FileBrowserComponent::warnAboutOverwriting,
                        [this, text](const juce::FileChooser& fc) {
                          const juce::File f = fc.getResult();
                          if (f == juce::File()) return;  // Cancel changes nothing (§5.4)
                          if (!f.replaceWithData(text->data(), text->size()))
                            bridge_->notice(vtx3::text::couldNotWrite(f.getFullPathName().toStdString()));
                        });
}

void Processor::openFileDialog() {
  const juce::File initial = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
  chooser_ = std::make_unique<juce::FileChooser>("Load file", initial, "*.vtx3;*.vtx3bank", true, false, editor_);
  chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                        [this](const juce::FileChooser& fc) {
                          const juce::File f = fc.getResult();
                          if (f != juce::File()) importFromDisk(f);
                        });
}

// Reads the chosen file on the message thread (never the audio thread) and hands its bytes to the core's
// file functions through the bridge (§4.5, F-5). One byte more than the limit is read so the core rejects
// a larger file itself.
void Processor::importFromDisk(const juce::File& f) {
  const std::string name = f.getFileName().toStdString();
  juce::FileInputStream in(f);
  juce::MemoryBlock data;
  if (in.openedOk()) in.readIntoMemoryBlock(data, static_cast<juce::pointer_sized_int>(vtx3::files::kMaxFileBytes + 1));
  if (!in.openedOk() || in.getStatus().failed()) {
    bridge_->fileReadError(name);  // the core raises "Could not read <file name>" (§5.4)
    return;
  }
  bridge_->importFile(name, static_cast<const uint8_t*>(data.getData()), data.getSize());
}

void Processor::openDeviceSettings() {
  if (onOpenDeviceSettings) onOpenDeviceSettings();
}

}  // namespace vtx3plug

// The plugin's entry point for the JUCE wrappers.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new vtx3plug::Processor(); }
