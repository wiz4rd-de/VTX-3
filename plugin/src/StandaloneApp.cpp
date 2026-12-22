// The standalone app (SPEC §9.4 "Standalone window", F-1, F-7, §5.5, §5.6): a custom JUCE standalone
// application (JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP) whose window shows only the editor. Audio and MIDI
// devices are JUCE's AudioDeviceManager with JUCE's standard device selector; their settings live in the
// standalone properties file. VTX-3 saves its own state.bin (StateFile.h); JUCE's standalone state saving
// is not used.
#include <juce_core/system/juce_TargetPlatform.h>

#if JucePlugin_Build_Standalone

#include <juce_audio_utils/juce_audio_utils.h>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
juce::JUCEApplicationBase* juce_CreateApplication();

#include <juce_audio_plugin_client/detail/juce_CreatePluginFilter.h>

#include <cstdio>

#include "Editor.h"
#include "Processor.h"
#include "StateFile.h"
#include "Zoom.h"
#include "vtx3/text.h"

namespace vtx3plug {

namespace {

const juce::Colour kBody{0xff141110};
constexpr const char* kNoAudioOutput = "No audio output available.";  // §5.3 / §10 status message
constexpr const char* kKnownMidiInputs = "knownMidiInputs";

int64_t nowMs() { return static_cast<int64_t>(juce::Time::getMillisecondCounterHiRes()); }

// The window shows only the editor. Its resize limits are the editor's (fixed aspect ratio of the mode's
// canvas, 50 ... 200 %, §5.1), applied to the content area inside the native frame.
class MainWindow final : public juce::DocumentWindow {
public:
  MainWindow() : DocumentWindow("VTX-3", kBody, DocumentWindow::minimiseButton | DocumentWindow::closeButton) {
    setUsingNativeTitleBar(true);
    constrainer_.window = this;
    setConstrainer(&constrainer_);
    setResizable(true, false);
  }

  void setEditor(juce::AudioProcessorEditor* e) {
    constrainer_.editor = e;
    editor_ = dynamic_cast<Editor*>(e);
    setContentNonOwned(e, true);
  }

  void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }

  // The window follows the editor's size. When the editor grows by itself (Dual, F-6, or a zoom percentage), the
  // window moves left or up as far as needed to stay on its screen; a resize by hand never moves it.
  void childBoundsChanged(juce::Component* child) override {
    DocumentWindow::childBoundsChanged(child);
    if (editor_ == nullptr || child != editor_ || !editor_->applyingSize() || !isShowing()) return;
    const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds());
    if (d == nullptr) return;
    juce::BorderSize<int> frame;
    if (auto* peer = getPeer())
      if (const auto f = peer->getFrameSizeIfPresent()) frame = *f;
    const auto outer = frame.addedTo(getBounds());
    const auto moved = outer.constrainedWithin(d->userBounds.toNearestIntEdges());
    if (moved.getPosition() != outer.getPosition())
      setTopLeftPosition(getPosition() + (moved.getPosition() - outer.getPosition()));
  }

private:
  Editor* editor_ = nullptr;
  struct ContentConstrainer final : juce::BorderedComponentBoundsConstrainer {
    juce::ResizableWindow* window = nullptr;
    juce::AudioProcessorEditor* editor = nullptr;
    juce::ComponentBoundsConstrainer* getWrappedConstrainer() const override {
      return editor != nullptr ? editor->getConstrainer() : nullptr;
    }
    juce::BorderSize<int> getAdditionalBorder() const override {
      juce::BorderSize<int> frame;
      if (auto* peer = window->getPeer())
        if (const auto f = peer->getFrameSizeIfPresent()) frame = *f;
      return frame.addedTo(window->getContentComponentBorder());
    }
  };
  ContentConstrainer constrainer_;
};

class App final : public juce::JUCEApplication, private juce::ChangeListener {
public:
  const juce::String getApplicationName() override { return "VTX-3"; }
  const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
  bool moreThanOneInstanceAllowed() override { return true; }  // §3: several processes, last writer wins
  void anotherInstanceStarted(const juce::String&) override {}

  void initialise(const juce::String&) override {
    const std::filesystem::path dir = stateDirectory();
    openProperties(dir);

    // F-1: the processor and its saved state come first, so MIDI and notes work from the first render.
    auto created = juce::createPluginFilterOfType(juce::AudioProcessor::wrapperType_Standalone);
    processor_.reset(dynamic_cast<Processor*>(created.release()));
    jassert(processor_ != nullptr);
    Processor& proc = *processor_;

    StateKeeper::Hooks hooks;
    hooks.load = [&proc](const std::vector<uint8_t>& b) { return proc.loadStateBytes(b.data(), b.size()); };
    hooks.save = [&proc] { return proc.saveStateBytes(); };
    hooks.notice = [&proc](const std::string& t) { proc.bridge().notice(t); };
    hooks.status = [&proc](bool on, const std::string& t) {
      proc.bridge().setStatus(vtx3::StatusKind::CouldNotSaveState, on, t);
    };
    keeper_ = std::make_unique<StateKeeper>(StateFile(dir), std::move(hooks));
    keeper_->startup();
    proc.onStateChanged = [this] { keeper_->changed(nowMs()); };
    proc.onPump = [this] { keeper_->tick(nowMs()); };
    proc.onOpenDeviceSettings = [this] { showDeviceSelector(); };

    // Devices: no audio input, stereo output; the saved setup or the system default output.
    std::unique_ptr<juce::XmlElement> saved = properties_->getXmlValue("audioSetup");
    deviceManager_.initialise(0, 2, saved.get(), true);
    deviceManager_.addChangeListener(this);
    syncMidiInputs();
    midiListConnection_ = juce::MidiDeviceListConnection::make([this] { syncMidiInputs(); });
    deviceManager_.addMidiInputDeviceCallback({}, &player_);
    deviceManager_.addAudioCallback(&player_);
    player_.setProcessor(&proc);
    updateAudioStatus();

    window_ = std::make_unique<MainWindow>();
    editor_.reset(proc.createEditorAndMakeActive());
    window_->setEditor(editor_.get());
    window_->centreWithSize(window_->getWidth(), window_->getHeight());
    window_->setVisible(true);
    editor_->grabKeyboardFocus();

#if VTX3_STANDALONE_TEST_BUILD
    // Test builds: VTX3_LAUNCH_CHECK_MS=N logs the window, UI and audio status after N ms, then quits
    // cleanly (the launch check runs without any OS permission: no UI scripting, no screen capture).
    const int checkMs = juce::SystemStats::getEnvironmentVariable("VTX3_LAUNCH_CHECK_MS", {}).getIntValue();
    if (checkMs > 0) {
      launchCheckDir_ = dir;
      juce::Timer::callAfterDelay(checkMs, [this] { reportLaunchCheck(); });
    }
#endif
  }

  void shutdown() override {
    if (selector_ != nullptr) delete selector_.getComponent();
    if (window_ != nullptr) window_->clearContentComponent();
    editor_.reset();  // releases computer-keyboard notes (R-K2)
    window_.reset();
    midiListConnection_ = {};
    deviceManager_.removeChangeListener(this);
    player_.setProcessor(nullptr);
    deviceManager_.removeAudioCallback(&player_);
    deviceManager_.removeMidiInputDeviceCallback({}, &player_);
    deviceManager_.closeAudioDevice();
    saveDeviceSetup();
    if (processor_ != nullptr) {
      processor_->onPump = nullptr;
      processor_->onStateChanged = nullptr;
      processor_->onOpenDeviceSettings = nullptr;
      processor_->quiesce();       // every input that is still queued takes effect
      keeper_->quit(nowMs());      // F-7: saved on quit
    }
    keeper_.reset();
    processor_.reset();
    if (properties_ != nullptr) properties_->saveIfNeeded();
    properties_.reset();
#if VTX3_STANDALONE_TEST_BUILD
    if (!launchCheckDir_.empty()) {
      std::error_code ec;
      const auto size = std::filesystem::file_size(launchCheckDir_ / "state.bin", ec);
      std::printf("launch-check: shutdown complete; state.bin %s (%lld bytes)\n", ec ? "missing" : "written",
                  ec ? -1LL : static_cast<long long>(size));
      std::fflush(stdout);
    }
#endif
  }

  void systemRequestedQuit() override { quit(); }

private:
#if VTX3_STANDALONE_TEST_BUILD
  void reportLaunchCheck() {
    const bool windowShown = window_ != nullptr && window_->isOnDesktop() && window_->isShowing();
    const auto* ed = dynamic_cast<const Editor*>(editor_.get());
    juce::AudioIODevice* dev = deviceManager_.getCurrentAudioDevice();
    std::printf("launch-check: window shown=%d content=%dx%d web view=%d ui connected=%d\n", windowShown ? 1 : 0,
                editor_ != nullptr ? editor_->getWidth() : 0, editor_ != nullptr ? editor_->getHeight() : 0,
                ed != nullptr && ed->hasWebView() ? 1 : 0, processor_->bridge().connected() ? 1 : 0);
    std::printf("launch-check: audio device=\"%s\" type=\"%s\" rate=%.0f block=%d outputs=%d blocks processed=%llu\n",
                dev != nullptr ? dev->getName().toRawUTF8() : "",
                dev != nullptr ? dev->getTypeName().toRawUTF8() : "", dev != nullptr ? dev->getCurrentSampleRate() : 0.0,
                dev != nullptr ? dev->getCurrentBufferSizeSamples() : 0,
                dev != nullptr ? dev->getActiveOutputChannels().countNumberOfSetBits() : 0,
                static_cast<unsigned long long>(processor_->blocksProcessed()));
    std::printf("launch-check: current slot=%d keyboard play=%d quitting\n", processor_->getCurrentProgram() + 1,
                processor_->coreValue(vtx3::Param::KeyboardPlay));
    std::fflush(stdout);
    systemRequestedQuit();
  }

  std::filesystem::path launchCheckDir_;
#endif

  // The JUCE standalone properties file (device settings, §4.4): the same file JUCE's own standalone app
  // uses; test builds with VTX3_STATE_DIR keep it in that directory so tests never touch the user's.
  void openProperties(const std::filesystem::path& stateDir) {
    juce::PropertiesFile::Options o;
    o.applicationName = "VTX-3";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
#if JUCE_LINUX || JUCE_BSD
    o.folderName = "~/.config";
#endif
    juce::File file = o.getDefaultFile();
#if VTX3_STANDALONE_TEST_BUILD
    if (juce::SystemStats::getEnvironmentVariable("VTX3_STATE_DIR", {}).isNotEmpty())
      file = juce::File(juce::String::fromUTF8(stateDir.u8string().c_str())).getChildFile("VTX-3.settings");
#else
    juce::ignoreUnused(stateDir);
#endif
    properties_ = std::make_unique<juce::PropertiesFile>(file, o);
    properties_->removeValue("filterState");  // JUCE's own standalone state saving is off (§9.4)
  }

  void saveDeviceSetup() {
    if (properties_ == nullptr) return;
    if (auto xml = deviceManager_.createStateXml()) properties_->setValue("audioSetup", xml.get());
    else properties_->removeValue("audioSetup");
    properties_->saveIfNeeded();
  }

  // §4.4: a MIDI input seen for the first time is enabled; the user's choices for known inputs are kept by
  // the device setup. R-M1: an input that disappears (or is switched off) releases the MIDI-held keys.
  void syncMidiInputs() {
    const auto available = juce::MidiInput::getAvailableDevices();
    juce::StringArray known = juce::StringArray::fromLines(properties_->getValue(kKnownMidiInputs));
    known.removeEmptyStrings();
    bool knownChanged = false;
    for (const auto& d : available) {
      if (known.contains(d.identifier)) continue;
      deviceManager_.setMidiInputDeviceEnabled(d.identifier, true);
      known.add(d.identifier);
      knownChanged = true;
    }
    if (knownChanged) {
      properties_->setValue(kKnownMidiInputs, known.joinIntoString("\n"));
      properties_->saveIfNeeded();
    }
    juce::StringArray active;
    for (const auto& d : available)
      if (deviceManager_.isMidiInputDeviceEnabled(d.identifier)) active.add(d.identifier);
    for (const auto& id : activeMidi_)
      if (!active.contains(id)) {
        processor_->postCommand(vtx3::Command::simple(vtx3::CommandType::ReleaseMidiKeys));
        break;
      }
    activeMidi_ = active;
  }

  void updateAudioStatus() {
    const juce::AudioIODevice* dev = deviceManager_.getCurrentAudioDevice();
    const bool ok = dev != nullptr && dev->getActiveOutputChannels().countNumberOfSetBits() > 0;
    processor_->bridge().setStatus(vtx3::StatusKind::NoAudioOutput, !ok, kNoAudioOutput);
  }

  void changeListenerCallback(juce::ChangeBroadcaster*) override {
    updateAudioStatus();
    syncMidiInputs();
    saveDeviceSetup();
  }

  // §5.5: "Audio/MIDI devices…" opens JUCE's standard device selector in its own window.
  void showDeviceSelector() {
    if (selector_ != nullptr) {
      selector_->toFront(true);
      return;
    }
    auto content = std::make_unique<juce::AudioDeviceSelectorComponent>(deviceManager_, 0, 0, 1, 2, true, false,
                                                                         true, false);
    content->setSize(500, 450);
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(content.release());
    o.dialogTitle = "Audio/MIDI devices";
    o.dialogBackgroundColour = juce::LookAndFeel::getDefaultLookAndFeel().findColour(
        juce::ResizableWindow::backgroundColourId);
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.componentToCentreAround = window_.get();
    selector_ = o.launchAsync();
  }

  std::unique_ptr<juce::PropertiesFile> properties_;
  juce::AudioDeviceManager deviceManager_;
  juce::AudioProcessorPlayer player_;
  juce::MidiDeviceListConnection midiListConnection_;
  juce::StringArray activeMidi_;
  std::unique_ptr<Processor> processor_;
  std::unique_ptr<StateKeeper> keeper_;
  std::unique_ptr<MainWindow> window_;
  std::unique_ptr<juce::AudioProcessorEditor> editor_;
  juce::Component::SafePointer<juce::DialogWindow> selector_;
};

}  // namespace

}  // namespace vtx3plug

juce::JUCEApplicationBase* juce_CreateApplication() { return new vtx3plug::App(); }

#endif  // JucePlugin_Build_Standalone
