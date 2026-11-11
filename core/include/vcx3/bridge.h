// The UI bridge codec (docs/ARCHITECTURE.md "UI bridge protocol"): translates the JSON messages of the
// Svelte UI into Commands and the core's Events into JSON for the UI, identically for the plugin, the
// standalone and the web build. Implemented in core/panel/bridge.cpp (slice S6/S7). Runs on the thread that
// owns Instrument::post() / pollEvent() — never on the audio thread.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "vcx3/event.h"
#include "vcx3/instrument.h"

namespace vcx3 {

enum class Platform { Standalone, Plugin, Web };

// Status messages (§5.3), in priority order: the UI shows the first active one when no notice shows.
enum class StatusKind { NotSavedInBrowser = 0, NoAudioOutput = 1, CouldNotSaveState = 2 };

// Implemented by the platform layer (plugin/standalone glue, web worklet glue).
class BridgeHost {
public:
  virtual ~BridgeHost() = default;
  // One JSON message (UTF-8) to the UI.
  virtual void sendToUi(const std::string& json) = 0;
  // Export: desktop shows the OS save dialog proposing `proposedName` and writes `content` (failure ->
  // Bridge::notice(text::couldNotWrite(path))); web sends {"t":"download",...} to the UI.
  virtual void saveFile(const std::string& proposedName, const std::string& content) = 0;
  // Desktop only: show the OS open dialog for .vcx3 / .vcx3bank, then call Bridge::importFile (Cancel:
  // nothing). The web UI uses its own file picker and sends {"t":"import",...} instead.
  virtual void openFileDialog() {}
  // Standalone only: open JUCE's audio/MIDI device selector window.
  virtual void openDeviceSettings() {}
};

class Bridge {
public:
  Bridge(Instrument& instrument, Platform platform, BridgeHost& host);
  ~Bridge();
  Bridge(const Bridge&) = delete;
  Bridge& operator=(const Bridge&) = delete;

  // UI -> core: one JSON message. Malformed messages are ignored.
  void handleUiMessage(std::string_view json);
  // File bytes from the desktop open dialog or a desktop drop (web imports arrive as {"t":"import"}).
  void importFile(std::string_view fileName, const uint8_t* bytes, std::size_t len);
  // core -> UI: feed every event the platform polled from the Instrument (the platform also forwards
  // ParamChanged events to the host).
  void handleEvent(const Event& e);

  // The UI connected (editor opened / page loaded): the bridge posts RequestSnapshot and sends the snapshot
  // message when SnapshotEnd arrives; a notice raised while no UI was connected is shown then (§5.3).
  void uiConnected();
  void uiDisconnected();

  // Platform-side notices and status messages (§5.3, F-7).
  void notice(std::string_view text);
  void setStatus(StatusKind kind, bool active, std::string_view text);

  struct Impl;

private:
  std::unique_ptr<Impl> impl_;
};

}  // namespace vcx3
